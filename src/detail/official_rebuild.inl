// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: rebuild mode, for FSMP builds without the pre-skinning API (official FSMP).
// Included by main.cpp inside its private namespace, after body_tracking.inl.
//
// With the HCBF fork of FSMP, collision vertices are rewritten inside FSMP (fsmp_runtime.inl). Official
// FSMP offers no such entry point, but it reads the collision mesh from the game's own geometry whenever
// it builds an actor's physics. Rebuild mode uses only that:
//   1. compute the deformed collision positions with the same Body mapping as the fork path,
//   2. write them into a private copy of the player's hair collision mesh (the shared NIF data stays
//      untouched, so NPCs wearing the same hair are not affected), and
//   3. ask FSMP to rebuild the player's physics through its public Papyrus function
//      DynamicHDT.ResetPhysics(player, false), which keeps the current bone poses.
// FSMP's internal data is never written. PreStepEvent is used only as a heartbeat.
//
// Threads: targets are owned by the UI-task thread. Only the mapping build runs on a worker.

    constexpr std::int64_t kRebuildMaxWaitNs = 2'000'000'000;  // apply even if the Body keeps changing
    constexpr float kRebuildMinDelta = 0.02f;                  // smaller changes do not justify a rebuild

    struct RebuildTarget {
        std::uint64_t id{};
        RE::NiPointer<RE::BSGeometry> geometry;
        RE::NiPointer<RE::NiSkinInstance> skin;
        RE::NiPointer<RE::NiSkinPartition> authored;  // as loaded; possibly shared with other actors
        RE::NiPointer<RE::NiSkinPartition> deformed;  // private copy, created on the first write
        std::shared_ptr<const FsmpBaselineCapture> capture;  // authored positions
        std::vector<Vec3> written;                           // positions the mesh holds now
        std::uint64_t appliedRevision{0};
        bool disabled{false};
    };

    struct RebuildJob {
        std::uint64_t targetId{};
        std::shared_ptr<const FsmpBaselineCapture> capture;
        std::shared_ptr<const FsmpMappingSnapshot> previous;
    };

    struct RebuildResult {
        std::uint64_t targetId{};
        std::shared_ptr<const FsmpMappingSnapshot> mapping;
        std::vector<Vec3> positions;
    };

    // UI-task thread only.
    std::vector<RebuildTarget> g_rebuildTargets;
    // Last mapping per collision mesh name: keeps the anatomical anchors across armor swaps and re-equips.
    std::unordered_map<std::string, std::shared_ptr<const FsmpMappingSnapshot>> g_rebuildMappings;
    std::uint64_t g_rebuildNextTargetId = 1;
    std::uint64_t g_rebuildSeenRevision = 0;
    std::int64_t g_rebuildRevisionChangedNs = 0;
    std::int64_t g_rebuildPendingSinceNs = 0;
    std::atomic_bool g_rebuildJobActive{false};

    class RebuildHeartbeatListener final : public hdt::IPreStepListener
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const hdt::PreStepEvent*, RE::BSTEventSource<hdt::PreStepEvent>*) override
        {
            NotifyInitialPlayerScanNeeded();  // throttled, non-blocking
            return RE::BSEventNotifyControl::kContinue;
        }
    };
    RebuildHeartbeatListener g_rebuildHeartbeatListener;

    void StartRebuildMode(hdt::PluginInterface* api)
    {
        g_rebuildMode.store(true, std::memory_order_release);
        api->addListener(static_cast<hdt::IPreStepListener*>(&g_rebuildHeartbeatListener));
    }

    // FSMP reads vertexCount shape-wide vertices from the first partition's buffer, position at offset 0.
    // Accept exactly that layout.
    std::uint8_t* RebuildVertexBuffer(RE::NiSkinPartition* partition, std::uint32_t& stride)
    {
        if (!partition || partition->numPartitions == 0 || partition->vertexCount == 0)
            return nullptr;
        auto& part = partition->partitions[0];
        if (!part.buffData || !part.buffData->rawVertexData)
            return nullptr;
        stride = static_cast<std::uint32_t>(part.vertexDesc.GetSize());
        if (stride < sizeof(float) * 3 ||
            !part.vertexDesc.HasFlag(RE::BSGraphics::Vertex::VF_VERTEX) ||
            part.vertexDesc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_POSITION) != 0)
            return nullptr;
        return part.buffData->rawVertexData;
    }

    bool ReadRebuildPositions(RE::NiSkinPartition* partition, std::vector<Vec3>& out)
    {
        std::uint32_t stride = 0;
        const auto* raw = RebuildVertexBuffer(partition, stride);
        if (!raw)
            return false;
        out.resize(partition->vertexCount);
        for (std::size_t i = 0; i < out.size(); ++i) {
            std::memcpy(&out[i], raw + i * stride, sizeof(float) * 3);
            if (!IsFiniteVec3(out[i]))
                return false;
        }
        return true;
    }

    // Puts the authored mesh back unless somebody else has replaced it meanwhile.
    void RestoreRebuildTarget(RebuildTarget& target)
    {
        if (!target.skin || !target.deformed)
            return;
        SkinLockGuard lock(*target.skin);
        if (target.skin->skinPartition.get() == target.deformed.get())
            target.skin->skinPartition = target.authored;
    }

    void ResetRebuildTargets()
    {
        for (auto& target : g_rebuildTargets)
            RestoreRebuildTarget(target);
        g_rebuildTargets.clear();
        g_rebuildMappings.clear();
        g_rebuildSeenRevision = 0;
        g_rebuildRevisionChangedNs = 0;
        g_rebuildPendingSinceNs = 0;
    }

    void CollectRebuildGeometries(RE::NiAVObject* root, std::vector<RE::BSGeometry*>& out)
    {
        std::vector<RE::NiAVObject*> stack{root};
        std::size_t visited = 0;
        while (!stack.empty() && visited++ < 100000) {
            auto* object = stack.back();
            stack.pop_back();
            if (!object)
                continue;
            if (auto* geometry = object->AsGeometry()) {
                const char* name = geometry->name.c_str();
                if (IsWritebackTargetFsmpBody(name) &&
                    std::find(out.begin(), out.end(), geometry) == out.end())
                    out.push_back(geometry);
            } else if (auto* node = object->AsNode()) {
                const auto& children = node->GetChildren();
                for (std::size_t i = 0; i < children.size(); ++i)
                    stack.push_back(children[i].get());
            }
        }
    }

    void AddRebuildTarget(RE::BSGeometry* geometry, std::uint32_t ownerFormId)
    {
        auto skin = geometry->GetGeometryRuntimeData().skinInstance;
        if (!skin)
            return;
        RebuildTarget target;
        target.id = g_rebuildNextTargetId++;
        target.geometry.reset(geometry);
        target.skin = skin;
        std::vector<Vec3> positions;
        bool readable = false;
        {
            SkinLockGuard lock(*skin);
            target.authored = skin->skinPartition;
            readable = ReadRebuildPositions(target.authored.get(), positions);
        }
        const std::string name = geometry->name.c_str();
        // FSMP reads BSDynamicTriShape (face-gen head parts) from a different buffer.
        const bool dynamicShape = geometry->AsDynamicTriShape() != nullptr;
        if (!readable || dynamicShape) {
            target.disabled = true;
            if (ShouldLogWarningOnce("rebuild-unsupported:" + name + (dynamicShape ? ":dynamic" : ":layout")))
                SKSE::log::warn("[HCBF][REBUILD] collision mesh '{}' cannot be deformed in rebuild mode (dynamicShape={} readable={}); it keeps its authored shape",
                                name, dynamicShape, readable);
        } else {
            auto capture = std::make_shared<FsmpBaselineCapture>();
            capture->bodyId = target.id;
            capture->captureKey = target.id;
            capture->trackingEpoch = g_bodyTrackingEpoch.load(std::memory_order_acquire);
            capture->ownerFormId = ownerFormId;
            capture->bodyName = name;
            capture->positions = positions;
            target.written = std::move(positions);
            target.capture = std::move(capture);
            SKSE::log::info("[HCBF][REBUILD] collision mesh found name='{}' target={} vertices={}",
                            name, target.id, target.written.size());
        }
        g_rebuildTargets.push_back(std::move(target));
    }

    // Same rule as the fork writeback: current Body surface point + authored offset. Also moves the stored
    // anchors to the current surface, so the next Body mesh can take them over.
    std::vector<Vec3> ComputeRebuildPositions(const BodyDeformationSnapshot& body, FsmpMappingSnapshot& mapping,
                                              std::size_t& invalid)
    {
        invalid = 0;
        std::vector<Vec3> out(mapping.vertices.size());
        for (std::size_t i = 0; i < out.size(); ++i) {
            auto& vertex = mapping.vertices[i];
            out[i] = mapping.baselinePositions[i];
            if (vertex.triangle >= body.triangles.size() || !IsValidBarycentric(vertex.barycentric)) {
                ++invalid;
                continue;
            }
            const auto& tri = body.triangles[vertex.triangle];
            if (tri.a >= body.positions.size() || tri.b >= body.positions.size() || tri.c >= body.positions.size()) {
                ++invalid;
                continue;
            }
            const Vec3 point = Add(Add(Multiply(body.positions[tri.a], vertex.barycentric.x),
                                       Multiply(body.positions[tri.b], vertex.barycentric.y)),
                                   Multiply(body.positions[tri.c], vertex.barycentric.z));
            const Vec3 result = Add(point, vertex.offset);
            if (!IsFiniteVec3(point) || !IsFiniteVec3(result)) {
                ++invalid;
                continue;
            }
            vertex.closestBodyPoint = point;
            out[i] = result;
        }
        mapping.anchorsRefreshedForRemap = invalid == 0;
        return out;
    }

    bool WriteRebuildPositions(RebuildTarget& target, const std::vector<Vec3>& positions)
    {
        if (!target.deformed) {
            // Same engine function RaceMenu uses before it morphs a body mesh.
            RE::NiPointer<RE::NiObject> copy;
            target.authored->CreateDeepCopy(copy);
            if (!copy || copy->GetRTTI() != target.authored->GetRTTI())
                return false;
            RE::NiPointer<RE::NiSkinPartition> partition(static_cast<RE::NiSkinPartition*>(copy.get()));
            std::uint32_t copyStride = 0, authoredStride = 0;
            const auto* copyRaw = RebuildVertexBuffer(partition.get(), copyStride);
            const auto* authoredRaw = RebuildVertexBuffer(target.authored.get(), authoredStride);
            // The copy must really own its vertices, or NPCs with the same hair would change too.
            if (!copyRaw || copyRaw == authoredRaw || copyStride != authoredStride ||
                partition->vertexCount != target.authored->vertexCount ||
                partition->numPartitions != target.authored->numPartitions)
                return false;
            target.deformed = partition;
        }
        std::uint32_t stride = 0;
        SkinLockGuard lock(*target.skin);
        const auto* current = target.skin->skinPartition.get();
        if (current != target.authored.get() && current != target.deformed.get())
            return false;  // replaced by somebody else; the next check captures it again
        auto* raw = RebuildVertexBuffer(target.deformed.get(), stride);
        if (!raw || positions.size() != target.deformed->vertexCount)
            return false;
        for (std::size_t i = 0; i < positions.size(); ++i)
            std::memcpy(raw + i * stride, &positions[i], sizeof(float) * 3);
        target.skin->skinPartition = target.deformed;
        return true;
    }

    bool RequestPhysicsRebuild()
    {
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        RE::Actor* actor = RE::PlayerCharacter::GetSingleton();
        if (!vm || !actor)
            return false;
        auto* args = RE::MakeFunctionArguments(std::move(actor), false);
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        return vm->DispatchStaticCall("DynamicHDT", "ResetPhysics", args, callback);
    }

    void ApplyRebuildResults(std::uint64_t epoch, std::uint64_t revision, std::vector<RebuildResult>& results)
    {
        if (epoch != g_bodyTrackingEpoch.load(std::memory_order_acquire))
            return;
        bool changed = false;
        for (auto& result : results) {
            const auto it = std::find_if(g_rebuildTargets.begin(), g_rebuildTargets.end(),
                [&](const RebuildTarget& target) { return target.id == result.targetId; });
            if (it == g_rebuildTargets.end())
                continue;
            it->appliedRevision = revision;
            if (!result.mapping || result.positions.size() != it->written.size())
                continue;  // mapping failed (already logged); retried with the next Body revision
            g_rebuildMappings[result.mapping->bodyName] = result.mapping;

            float maxSquared = 0.0f;
            for (std::size_t i = 0; i < result.positions.size(); ++i)
                maxSquared = std::max(maxSquared, LengthSquared(Subtract(result.positions[i], it->written[i])));
            const float maxDelta = std::sqrt(maxSquared);
            if (maxDelta < kRebuildMinDelta) {
                SKSE::log::info("[HCBF][REBUILD] name='{}' target={} bodyRevision={} maxDelta={:.4f}: no rebuild needed",
                                result.mapping->bodyName, it->id, revision, maxDelta);
                continue;
            }
            const auto writeStartNs = SteadyNowNs();
            if (!WriteRebuildPositions(*it, result.positions)) {
                it->disabled = true;
                SKSE::log::error("[HCBF][REBUILD] unable to write the private collision mesh name='{}' target={}; it keeps its current shape",
                                 result.mapping->bodyName, it->id);
                continue;
            }
            it->written = std::move(result.positions);
            changed = true;
            SKSE::log::info("[HCBF][REBUILD] collision mesh updated name='{}' target={} bodyRevision={} maxDelta={:.4f} writeMs={:.3f}",
                            result.mapping->bodyName, it->id, revision, maxDelta,
                            (SteadyNowNs() - writeStartNs) / 1.0e6);
        }
        if (!changed)
            return;
        if (RequestPhysicsRebuild())
            SKSE::log::info("[HCBF][REBUILD] physics rebuild requested (DynamicHDT.ResetPhysics) bodyRevision={}", revision);
        else
            SKSE::log::error("[HCBF][REBUILD] DynamicHDT.ResetPhysics could not be called; is Scripts\\DynamicHDT.pex of FSMP installed?");
    }

    void StartRebuildJob(SnapshotStore<BodyDeformationSnapshot>::ReadGuard bodyGuard)
    {
        std::vector<RebuildJob> jobs;
        for (const auto& target : g_rebuildTargets) {
            if (target.disabled || target.appliedRevision == bodyGuard->revision)
                continue;
            RebuildJob job{target.id, target.capture, nullptr};
            if (const auto it = g_rebuildMappings.find(target.capture->bodyName); it != g_rebuildMappings.end())
                job.previous = it->second;
            jobs.push_back(std::move(job));
        }
        if (jobs.empty())
            return;
        g_rebuildJobActive.store(true, std::memory_order_release);
        try {
            std::thread([jobs = std::move(jobs), bodyGuard = std::move(bodyGuard)]() mutable {
                bool queued = false;
                try {
                    const auto startNs = SteadyNowNs();
                    auto results = std::make_shared<std::vector<RebuildResult>>();
                    for (const auto& job : jobs) {
                        RebuildResult result;
                        result.targetId = job.targetId;
                        auto mapping = std::make_shared<FsmpMappingSnapshot>();
                        if (BuildFsmpMapping(*job.capture, *bodyGuard.get(), job.previous.get(), *mapping)) {
                            std::size_t invalid = 0;
                            result.positions = ComputeRebuildPositions(*bodyGuard.get(), *mapping, invalid);
                            result.mapping = std::move(mapping);
                            if (invalid != 0)
                                SKSE::log::warn("[HCBF][REBUILD] name='{}': {} vertices without valid Body data keep their authored position",
                                                job.capture->bodyName, invalid);
                        } else {
                            SKSE::log::warn("[HCBF][REBUILD] unable to build the Body mapping name='{}'", job.capture->bodyName);
                        }
                        results->push_back(std::move(result));
                    }
                    const auto epoch = bodyGuard->trackingEpoch;
                    const auto revision = bodyGuard->revision;
                    if (g_runtimeOptions.diagnosticsEnabled)
                        SKSE::log::info("[HCBF][TIMING] rebuild worker meshes={} elapsedMs={:.3f}",
                                        jobs.size(), (SteadyNowNs() - startNs) / 1.0e6);
                    if (const auto* tasks = SKSE::GetTaskInterface()) {
                        tasks->AddUITask([epoch, revision, results] {
                            ApplyRebuildResults(epoch, revision, *results);
                            g_rebuildJobActive.store(false, std::memory_order_release);
                        });
                        queued = true;
                    }
                } catch (const std::exception& e) {
                    SKSE::log::error("[HCBF][REBUILD] worker failed: {}", e.what());
                } catch (...) {
                    SKSE::log::error("[HCBF][REBUILD] worker failed with an unknown exception");
                }
                if (!queued)
                    g_rebuildJobActive.store(false, std::memory_order_release);
            }).detach();
        } catch (const std::exception& e) {
            g_rebuildJobActive.store(false, std::memory_order_release);
            SKSE::log::error("[HCBF][REBUILD] unable to start the worker: {}", e.what());
        }
    }

    // Called from the throttled lifecycle UI task (at most every 250 ms).
    void UpdateRebuildTargets()
    {
        if (!g_rebuildMode.load(std::memory_order_acquire))
            return;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* root = player ? player->Get3D() : nullptr;
        if (!root)
            return;

        std::vector<RE::BSGeometry*> found;
        CollectRebuildGeometries(root, found);
        for (auto it = g_rebuildTargets.begin(); it != g_rebuildTargets.end();) {
            const auto position = std::find(found.begin(), found.end(), it->geometry.get());
            bool keep = position != found.end() &&
                it->geometry->GetGeometryRuntimeData().skinInstance.get() == it->skin.get();
            if (keep) {
                SkinLockGuard lock(*it->skin);
                const auto* current = it->skin->skinPartition.get();
                keep = current == it->authored.get() || (it->deformed && current == it->deformed.get());
            }
            if (keep) {
                found.erase(position);
                ++it;
            } else {
                RestoreRebuildTarget(*it);  // no-op when the mesh was replaced
                it = g_rebuildTargets.erase(it);
            }
        }
        for (auto* geometry : found)
            AddRebuildTarget(geometry, player->GetFormID());

        auto bodyGuard = g_bodySnapshot.acquire();
        if (!bodyGuard || bodyGuard->trackingEpoch != g_bodyTrackingEpoch.load(std::memory_order_acquire))
            return;
        const auto revision = bodyGuard->revision;
        const auto now = SteadyNowNs();
        if (revision != g_rebuildSeenRevision) {
            g_rebuildSeenRevision = revision;
            g_rebuildRevisionChangedNs = now;
        }
        const bool pending = std::any_of(g_rebuildTargets.begin(), g_rebuildTargets.end(),
            [&](const RebuildTarget& target) { return !target.disabled && target.appliedRevision != revision; });
        if (!pending) {
            g_rebuildPendingSinceNs = 0;
            return;
        }
        if (g_rebuildPendingSinceNs == 0)
            g_rebuildPendingSinceNs = now;
        if (g_rebuildJobActive.load(std::memory_order_acquire))
            return;
        // One body change often arrives in several steps (weight, OBody, RaceMenu). Wait until it settles,
        // because every rebuild costs a short main-thread stall inside FSMP.
        const auto delayNs = static_cast<std::int64_t>(g_runtimeOptions.rebuildDelayMs) * 1'000'000;
        if (now - g_rebuildRevisionChangedNs < delayNs && now - g_rebuildPendingSinceNs < kRebuildMaxWaitNs)
            return;
        g_rebuildPendingSinceNs = 0;
        StartRebuildJob(std::move(bodyGuard));
    }
