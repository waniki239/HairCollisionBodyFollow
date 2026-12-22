// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: rebuild mode, for FSMP builds without the pre-skinning API (official FSMP).
// Included by main.cpp inside its private namespace, after body_tracking.inl.
//
// With the HCBF fork of FSMP, collision vertices are rewritten inside FSMP (fsmp_runtime.inl). Official
// FSMP offers no such entry point, but it reads the collision mesh from the game's own geometry whenever
// it builds an actor's physics. Rebuild mode uses only that:
//   1. compute the deformed collision positions with the same Body mapping as the fork path,
//   2. write them into the hair collision mesh of the player's own head (hair chosen in RaceMenu is a face-gen
//      head part). BSDynamicTriShape owns its positions; for a plain BSTriShape the vertex data can be
//      shared with NPCs using the same hair, so a private copy is made first, and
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
        const void* dynamicData{};  // BSDynamicTriShape position buffer; null for a plain BSTriShape
        bool verifyPending{false};  // set after a write, until one later check has seen the data unchanged
        std::uint32_t reverts{0};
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
    std::int64_t g_rebuildTargetAddedNs = 0;
    // The mesh is already deformed but FSMP could not be asked to read it: retried by the next checks, first at
    // their own pace (about 250 ms), then every 10 s until it works.
    bool g_rebuildRequestFailed = false;
    std::uint32_t g_rebuildRequestFailures = 0;
    std::int64_t g_rebuildLastRequestNs = 0;
    constexpr std::uint32_t kRebuildFastRetries = 20;
    constexpr std::int64_t kRebuildSlowRetryNs = 10'000'000'000;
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

    // Diagnostic only, and only possible with the HCBF fork of FSMP (ForceRebuildMode=1 + Diagnostics Enabled=1):
    // after a rebuild, read back once what FSMP holds and compare it with what was written. Read-only.
    struct RebuildReadback {
        std::atomic<int> state{0};  // 0=idle, 1=armed, 2=physics thread writing, 3=ready
        std::array<std::atomic<std::uint64_t>, kFsmpHairTargets.size()> lastBodyId{};
        std::uint64_t bodyId{};
        std::size_t nameIndex{};
        std::size_t count{};
        std::array<Vec3, kMaxFsmpVertices> positions{};
    };
    RebuildReadback g_rebuildReadback;

    class RebuildReadbackListener final : public hdt::IPreSkinningListener
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const hdt::PreSkinningEvent* event, RE::BSTEventSource<hdt::PreSkinningEvent>*) override
        {
            if (!event || !event->bodyName || !event->getSkinPosition ||
                event->ownerFormId != g_playerFormId.load(std::memory_order_acquire))
                return RE::BSEventNotifyControl::kContinue;
            const auto* definition = FindFsmpHairTarget(event->bodyName);
            if (!definition)
                return RE::BSEventNotifyControl::kContinue;
            auto& readback = g_rebuildReadback;
            const auto index = static_cast<std::size_t>(definition - kFsmpHairTargets.data());
            // A rebuilt body has a new id; events of the old one must not be sampled.
            if (readback.lastBodyId[index].exchange(event->bodyId, std::memory_order_acq_rel) == event->bodyId)
                return RE::BSEventNotifyControl::kContinue;
            int expected = 1;
            if (event->vertexCount == 0 || event->vertexCount > readback.positions.size() ||
                !readback.state.compare_exchange_strong(expected, 2, std::memory_order_acq_rel))
                return RE::BSEventNotifyControl::kContinue;
            for (std::size_t i = 0; i < event->vertexCount; ++i) {
                float xyz[3]{};
                event->getSkinPosition(event->context, i, xyz);
                readback.positions[i] = {xyz[0], xyz[1], xyz[2]};
            }
            readback.bodyId = event->bodyId;
            readback.nameIndex = index;
            readback.count = event->vertexCount;
            readback.state.store(3, std::memory_order_release);
            return RE::BSEventNotifyControl::kContinue;
        }
    };
    RebuildReadbackListener g_rebuildReadbackListener;
    bool g_rebuildReadbackEnabled = false;
    std::int64_t g_rebuildReadbackArmedNs = 0;                        // UI-task thread only
    constexpr std::int64_t kRebuildReadbackTimeoutNs = 3'000'000'000;

    void LogRebuildReadback()
    {
        auto& readback = g_rebuildReadback;
        // FSMP 4.1.1 stops ResetPhysics at the first skeleton that belongs to the actor. If that is the player's
        // first-person skeleton, the hair is not rebuilt although the call succeeded (fixed in FSMP 4.2).
        int armed = 1;
        if (g_rebuildReadbackArmedNs != 0 && SteadyNowNs() - g_rebuildReadbackArmedNs > kRebuildReadbackTimeoutNs &&
            readback.state.compare_exchange_strong(armed, 0, std::memory_order_acq_rel)) {
            SKSE::log::warn("[HCBF][REBUILD][VERIFY] NOT REBUILT: FSMP created no new hair collision body within {} s after ResetPhysics",
                            kRebuildReadbackTimeoutNs / 1'000'000'000);
            return;
        }
        if (readback.state.load(std::memory_order_acquire) != 3)
            return;
        const auto name = kFsmpHairTargets[readback.nameIndex].name;
        for (const auto& target : g_rebuildTargets) {
            if (target.disabled || target.appliedRevision == 0 || target.capture->bodyName != name)
                continue;
            // FSMP drops unused vertices, so indices differ: compare each FSMP vertex with the nearest one.
            const auto nearest = [](const std::vector<Vec3>& mesh, const Vec3& point) {
                float best = std::numeric_limits<float>::max();
                for (const auto& vertex : mesh)
                    best = std::min(best, LengthSquared(Subtract(vertex, point)));
                return std::sqrt(best);
            };
            std::size_t exact = 0;
            double sum = 0.0, authoredSum = 0.0;
            float maximum = 0.0f, authoredMaximum = 0.0f;
            for (std::size_t i = 0; i < readback.count; ++i) {
                const float error = nearest(target.written, readback.positions[i]);
                const float authored = nearest(target.capture->positions, readback.positions[i]);
                exact += error < 1.0e-3f;
                sum += error;
                authoredSum += authored;
                maximum = std::max(maximum, error);
                authoredMaximum = std::max(authoredMaximum, authored);
            }
            SKSE::log::info(
                "[HCBF][REBUILD][VERIFY] FSMP holds name='{}' bodyId={} bodyRevision={} vertices={} matching={} errorMean={:.6f} errorMax={:.6f} (distance to the undeformed mesh: mean={:.4f} max={:.4f})",
                name, readback.bodyId, target.appliedRevision, readback.count, exact, sum / readback.count, maximum,
                authoredSum / readback.count, authoredMaximum);
            break;
        }
        readback.state.store(0, std::memory_order_release);
    }

    void StartRebuildMode(hdt::PluginInterface* api, bool preSkinningApi)
    {
        if (preSkinningApi && g_runtimeOptions.diagnosticsEnabled) {
            g_rebuildReadbackEnabled = true;
            api->addPreSkinningListener(&g_rebuildReadbackListener);
            SKSE::log::info("[HCBF][REBUILD][VERIFY] read-back check enabled");
        }
        g_rebuildMode.store(true, std::memory_order_release);
        api->addListener(static_cast<hdt::IPreStepListener*>(&g_rebuildHeartbeatListener));
    }

    // Every access to the vertex data (read, write, restore) goes through this lock: the dynamic shape's own lock
    // when it owns the positions, otherwise the skin lock RaceMenu and the renderer use.
    class RebuildMeshLock {
    public:
        RebuildMeshLock(RE::BSGeometry* geometry, RE::NiSkinInstance& skin)
        {
            auto* dynamicShape = geometry->AsDynamicTriShape();
            if (dynamicShape && dynamicShape->GetDynamicTrishapeRuntimeData().dynamicData)
                dynamic_.emplace(dynamicShape->GetDynamicTrishapeRuntimeData().lock);
            else
                skin_.emplace(skin);
        }

    private:
        std::optional<RE::BSSpinLockGuard> dynamic_;
        std::optional<SkinLockGuard> skin_;
    };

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

    // Position buffer FSMP reads for this geometry: dynamicData (16-byte stride) when present, otherwise the
    // skin partition.
    std::uint8_t* RebuildPositionBuffer(RE::BSGeometry* geometry, RE::NiSkinPartition* partition, std::uint32_t& stride)
    {
        if (auto* dynamicShape = geometry->AsDynamicTriShape()) {
            auto& data = dynamicShape->GetDynamicTrishapeRuntimeData();
            if (data.dynamicData) {
                stride = 16;
                if (!partition || partition->vertexCount == 0 ||
                    data.dataSize < static_cast<std::size_t>(partition->vertexCount) * stride)
                    return nullptr;
                return static_cast<std::uint8_t*>(data.dynamicData);
            }
        }
        return RebuildVertexBuffer(partition, stride);
    }

    const void* RebuildDynamicData(RE::BSGeometry* geometry)
    {
        auto* dynamicShape = geometry->AsDynamicTriShape();
        return dynamicShape ? dynamicShape->GetDynamicTrishapeRuntimeData().dynamicData : nullptr;
    }

    // Caller holds a RebuildMeshLock.
    bool ReadRebuildPositions(RE::BSGeometry* geometry, RE::NiSkinPartition* partition, std::vector<Vec3>& out)
    {
        std::uint32_t stride = 0;
        const auto* raw = RebuildPositionBuffer(geometry, partition, stride);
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
        if (target.dynamicData) {
            std::uint32_t stride = 0;
            RebuildMeshLock lock(target.geometry.get(), *target.skin);
            if (target.capture && RebuildDynamicData(target.geometry.get()) == target.dynamicData) {
                auto* raw = RebuildPositionBuffer(target.geometry.get(), target.authored.get(), stride);
                const auto& positions = target.capture->positions;
                if (raw && target.appliedRevision != 0 && positions.size() == target.authored->vertexCount) {
                    for (std::size_t i = 0; i < positions.size(); ++i)
                        std::memcpy(raw + i * stride, &positions[i], sizeof(float) * 3);
                }
            }
            return;
        }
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
        g_rebuildRequestFailed = false;
        g_rebuildRequestFailures = 0;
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
            {
                SkinLockGuard skinLock(*skin);
                target.authored = skin->skinPartition;
            }
            RebuildMeshLock lock(geometry, *skin);
            readable = ReadRebuildPositions(geometry, target.authored.get(), positions);
        }
        const std::string name = geometry->name.c_str();
        target.dynamicData = RebuildDynamicData(geometry);
        if (!readable) {
            target.disabled = true;
            if (ShouldLogWarningOnce("rebuild-unsupported:" + name)) {
                const auto* partition = target.authored.get();
                auto* dynamicShape = geometry->AsDynamicTriShape();
                SKSE::log::warn("[HCBF][REBUILD] collision mesh '{}' has an unexpected vertex layout and keeps its authored shape (vertices={} partitions={} dynamicShape={} dynamicBytes={})",
                                name, partition ? partition->vertexCount : 0, partition ? partition->numPartitions : 0,
                                dynamicShape != nullptr,
                                dynamicShape ? dynamicShape->GetDynamicTrishapeRuntimeData().dataSize : 0);
            }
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
            SKSE::log::info("[HCBF][REBUILD] collision mesh found name='{}' target={} vertices={} positions={}",
                            name, target.id, target.written.size(),
                            target.dynamicData ? "dynamic (BSDynamicTriShape)" : "skin partition (BSTriShape)");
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
        if (target.dynamicData) {
            std::uint32_t stride = 0;
            auto* dynamicShape = target.geometry->AsDynamicTriShape();
            if (!dynamicShape || RebuildDynamicData(dynamicShape) != target.dynamicData)
                return false;
            RebuildMeshLock lock(dynamicShape, *target.skin);
            auto* raw = RebuildPositionBuffer(dynamicShape, target.authored.get(), stride);
            if (!raw || positions.size() != target.authored->vertexCount)
                return false;
            for (std::size_t i = 0; i < positions.size(); ++i)
                std::memcpy(raw + i * stride, &positions[i], sizeof(float) * 3);  // w is kept
            return true;
        }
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
        if (g_rebuildReadbackEnabled) {
            int idle = 0;
            g_rebuildReadback.state.compare_exchange_strong(idle, 1, std::memory_order_acq_rel);
            g_rebuildReadbackArmedNs = SteadyNowNs();
        }
        return vm->DispatchStaticCall("DynamicHDT", "ResetPhysics", args, callback);
    }

    bool TryPhysicsRebuild()
    {
        g_rebuildLastRequestNs = SteadyNowNs();
        g_rebuildRequestFailed = !RequestPhysicsRebuild();
        g_rebuildRequestFailures = g_rebuildRequestFailed ? g_rebuildRequestFailures + 1 : 0;
        return !g_rebuildRequestFailed;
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
            it->verifyPending = true;
            it->reverts = 0;
            changed = true;
            SKSE::log::info("[HCBF][REBUILD] collision mesh updated name='{}' target={} bodyRevision={} maxDelta={:.4f} writeMs={:.3f}",
                            result.mapping->bodyName, it->id, revision, maxDelta,
                            (SteadyNowNs() - writeStartNs) / 1.0e6);
        }
        if (!changed)
            return;
        if (TryPhysicsRebuild())
            SKSE::log::info("[HCBF][REBUILD] physics rebuild requested (DynamicHDT.ResetPhysics) bodyRevision={}", revision);
        else
            SKSE::log::warn("[HCBF][REBUILD] DynamicHDT.ResetPhysics could not be called; retrying");
    }
    }

    // The game may rewrite head-part vertices (face morphs). FSMP keeps what it has read, so the data only has to be
    // right when FSMP reads it: put it back, and rebuild once more if it was lost right after our own write.
    void RetryPhysicsRebuild()
    {
        if (!g_rebuildRequestFailed ||
            (g_rebuildRequestFailures >= kRebuildFastRetries &&
             SteadyNowNs() - g_rebuildLastRequestNs < kRebuildSlowRetryNs))
            return;
        if (TryPhysicsRebuild())
            SKSE::log::info("[HCBF][REBUILD] physics rebuild requested after a retry");
        else if (g_rebuildRequestFailures == kRebuildFastRetries)
            SKSE::log::error("[HCBF][REBUILD] DynamicHDT.ResetPhysics cannot be called (retrying every 10 s); the hair collision keeps its old shape until then. Is Scripts\\DynamicHDT.pex of FSMP installed?");
    }

    void VerifyRebuildTargets()
    {
        RetryPhysicsRebuild();
        LogRebuildReadback();
        bool rebuild = false;
        std::vector<Vec3> current;
        for (auto& target : g_rebuildTargets) {
            if (target.disabled || target.appliedRevision == 0)
                continue;
            auto* partition = target.deformed ? target.deformed.get() : target.authored.get();
            {
                RebuildMeshLock lock(target.geometry.get(), *target.skin);
                if (!ReadRebuildPositions(target.geometry.get(), partition, current))
                    continue;
            }
            if (current.size() != target.written.size())
                continue;
            float maxSquared = 0.0f;
            for (std::size_t i = 0; i < current.size(); ++i)
                maxSquared = std::max(maxSquared, LengthSquared(Subtract(current[i], target.written[i])));
            if (maxSquared < kRebuildMinDelta * kRebuildMinDelta) {
                target.verifyPending = false;
                continue;
            }
            if (++target.reverts > 5) {
                if (target.reverts == 6)
                    SKSE::log::warn("[HCBF][REBUILD] name='{}' target={}: the game keeps rewriting this mesh; not restoring it again until the Body changes",
                                    target.capture->bodyName, target.id);
                continue;
            }
            SKSE::log::info("[HCBF][REBUILD] name='{}' target={}: mesh was rewritten by the game (maxDelta={:.4f}); restoring it (rebuild={})",
                            target.capture->bodyName, target.id, std::sqrt(maxSquared), target.verifyPending);
            if (WriteRebuildPositions(target, target.written))
                rebuild = rebuild || target.verifyPending;
        }
        if (rebuild)
            TryPhysicsRebuild();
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
                it->geometry->GetGeometryRuntimeData().skinInstance.get() == it->skin.get() &&
                RebuildDynamicData(it->geometry.get()) == it->dynamicData;
            if (keep && !it->dynamicData) {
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
        for (auto* geometry : found) {
            AddRebuildTarget(geometry, player->GetFormID());
            g_rebuildTargetAddedNs = SteadyNowNs();
        }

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
            VerifyRebuildTargets();
            return;
        }
        if (g_rebuildPendingSinceNs == 0)
            g_rebuildPendingSinceNs = now;
        if (g_rebuildJobActive.load(std::memory_order_acquire))
            return;
        // One body change often arrives in several steps (weight, OBody, RaceMenu). Wait until it settles,
        // because every rebuild costs a short main-thread stall inside FSMP. The same applies to the hair: the game
        // rebuilds the head several times in the first seconds after a load.
        const auto delayNs = static_cast<std::int64_t>(g_runtimeOptions.rebuildDelayMs) * 1'000'000;
        if (now - std::max(g_rebuildRevisionChangedNs, g_rebuildTargetAddedNs) < delayNs && now - g_rebuildPendingSinceNs < kRebuildMaxWaitNs)
            return;
        g_rebuildPendingSinceNs = 0;
        StartRebuildJob(std::move(bodyGuard));
    }
