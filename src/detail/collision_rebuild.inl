// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: makes the hair collision follow the Body.
// Included by main.cpp inside its private namespace, after body_tracking.inl.
//
// FSMP reads a collision mesh from the game's own geometry whenever it builds an actor's physics. HCBF uses only that:
//   1. compute the deformed collision positions from the Body mapping,
//   2. write them into the hair collision mesh of the player's own head (hair chosen in RaceMenu is a face-gen
//      head part) or of a worn wig. BSDynamicTriShape owns its positions; for a plain BSTriShape the vertex data can be
//      shared with NPCs using the same hair, so a private copy is made first, and
//   3. ask FSMP to rebuild the player's physics through its public Papyrus function
//      DynamicHDT.ResetPhysics(player, false), which keeps the current bone poses.
// FSMP's internal data is never written. PreStepEvent is used only as a heartbeat.
//
// Threads: targets are owned by the UI-task thread. Only the mapping build runs on a worker.

    constexpr std::int64_t kRebuildMaxWaitNs = 2'000'000'000;  // apply even if the Body keeps changing
    constexpr float kRebuildMinDelta = 0.02f;                  // smaller changes do not justify a rebuild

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

    std::uint64_t g_rebuildNextTargetId = 1;
    constexpr std::uint32_t kRebuildFastRetries = 20;
    constexpr std::int64_t kRebuildSlowRetryNs = 10'000'000'000;

    // Every actor's rebuild stalls the game for a moment, so a follower waits until the previous one is over.
    constexpr std::int64_t kFollowerRebuildSpacingNs = 1'000'000'000;
    std::int64_t g_lastPhysicsRebuildNs = 0;  // any actor; UI-task thread only

    // Longest time between two FSMP steps around a rebuild, i.e. the hitch a player sees. Written on FSMP's thread.
    std::atomic<std::int64_t> g_lastStepNs{0};
    std::atomic<std::int64_t> g_normalStepNs{0};  // moving average outside of rebuilds
    std::atomic<std::int64_t> g_stepWindowEndNs{0};
    std::atomic<std::int64_t> g_longestStepNs{0};

    void MeasureStep() noexcept
    {
        const auto now = SteadyNowNs();
        const auto step = now - g_lastStepNs.exchange(now, std::memory_order_relaxed);
        if (step <= 0 || step > 2'000'000'000)
            return;  // first step, menu or loading screen
        const auto end = g_stepWindowEndNs.load(std::memory_order_acquire);
        if (end == 0) {
            const auto normal = g_normalStepNs.load(std::memory_order_relaxed);
            g_normalStepNs.store(normal == 0 ? step : normal + (step - normal) / 32, std::memory_order_relaxed);
        } else if (now - step < end && step > g_longestStepNs.load(std::memory_order_relaxed)) {
            g_longestStepNs.store(step, std::memory_order_relaxed);
        }
    }

    void LogRebuildFrameTime()
    {
        const auto end = g_stepWindowEndNs.load(std::memory_order_acquire);
        if (end == 0 || SteadyNowNs() < end)
            return;
        SKSE::log::info("[HCBF][TIMING] longest frame within 0.5 s after the last rebuild: {:.1f} ms (usual: {:.1f} ms)",
                        g_longestStepNs.load(std::memory_order_relaxed) / 1.0e6, g_normalStepNs.load(std::memory_order_relaxed) / 1.0e6);
        g_longestStepNs.store(0, std::memory_order_relaxed);
        g_stepWindowEndNs.store(0, std::memory_order_release);
    }

    // Addresses of everything FSMP simulates, copied before each step. Only compared, never dereferenced.
    std::mutex g_fsmpObjectsMutex;
    std::vector<const void*> g_fsmpObjects;

    void CopyFsmpObjects(const hdt::PreStepEvent& event)
    {
        // Layout of Bullet 3.24's btAlignedObjectArray, which FSMP's Plugin API 2.x hands out.
        struct ArrayLayout {
            std::uint8_t allocator;
            std::int32_t size;
            std::int32_t capacity;
            const void* const* data;
        };
        static_assert(offsetof(ArrayLayout, size) == 4 && offsetof(ArrayLayout, data) == 16);
        const auto& array = reinterpret_cast<const ArrayLayout&>(event.objects);
        std::lock_guard lock(g_fsmpObjectsMutex);
        if (array.size > 0 && array.size <= array.capacity && array.data)
            g_fsmpObjects.assign(array.data, array.data + array.size);
        else
            g_fsmpObjects.clear();
    }

    std::vector<const void*> CurrentFsmpObjects()
    {
        std::lock_guard lock(g_fsmpObjectsMutex);
        return g_fsmpObjects;
    }

    class RebuildHeartbeatListener final : public hdt::IPreStepListener
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const hdt::PreStepEvent* event, RE::BSTEventSource<hdt::PreStepEvent>*) override
        {
            MeasureStep();
            if (event && g_checkPlayerRebuild.load(std::memory_order_acquire))
                CopyFsmpObjects(*event);
            NotifyInitialPlayerScanNeeded();  // throttled, non-blocking
            return RE::BSEventNotifyControl::kContinue;
        }
    };
    RebuildHeartbeatListener g_rebuildHeartbeatListener;

    void ConnectRebuildHeartbeat(hdt::PluginInterface* api)
    {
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

    void TransformPositions(const RE::NiTransform& transform, std::vector<Vec3>& positions)
    {
        for (auto& p : positions) {
            const auto q = transform * RE::NiPoint3{p.x, p.y, p.z};
            p = {q.x, q.y, q.z};
        }
    }

    // A mesh baked into an NPC's face can be authored relative to the head. Both skins say where their mesh lies in the
    // space of a bone, so a bone they share gives the way from one to the other. Empty when they already agree, which is
    // the case for all hair and wigs known so far.
    std::optional<RE::NiTransform> MeshToBodyTransform(RE::NiSkinInstance& skin)
    {
        const auto& bodyGeometry = Track().selectedBodyGeometryRef;
        const auto bodySkin = bodyGeometry ? bodyGeometry->GetGeometryRuntimeData().skinInstance : nullptr;
        if (!bodySkin || !bodySkin->skinData || !bodySkin->bones || !skin.skinData || !skin.bones)
            return std::nullopt;
        const auto count = skin.skinData->GetBoneCount();
        const auto bodyCount = bodySkin->skinData->GetBoneCount();
        for (std::uint32_t i = 0; i < count; ++i) {
            if (!skin.bones[i])
                continue;
            for (std::uint32_t j = 0; j < bodyCount; ++j) {
                if (!bodySkin->bones[j] || bodySkin->bones[j]->name != skin.bones[i]->name)
                    continue;
                const auto transform = bodySkin->skinData->GetBoneDataSkinToBone(j).Invert() * skin.skinData->GetBoneDataSkinToBone(i);
                const auto& t = transform.translate;
                const auto& r = transform.rotate.entry;
                const float turned = 3.0f - (r[0][0] + r[1][1] + r[2][2]);
                if (!std::isfinite(t.x + t.y + t.z + turned + transform.scale))
                    return std::nullopt;
                if (t.x * t.x + t.y * t.y + t.z * t.z < 1.0f && turned < 0.001f && std::abs(transform.scale - 1.0f) < 0.01f)
                    return std::nullopt;
                return transform;
            }
        }
        return std::nullopt;
    }

    // Puts the authored mesh back unless somebody else has replaced it meanwhile.
    void RestoreRebuildTarget(RebuildTarget& target)
    {
        if (target.dynamicData) {
            std::uint32_t stride = 0;
            RebuildMeshLock lock(target.geometry.get(), *target.skin);
            if (target.capture && RebuildDynamicData(target.geometry.get()) == target.dynamicData) {
                auto* raw = RebuildPositionBuffer(target.geometry.get(), target.authored.get(), stride);
                auto positions = target.capture->positions;
                if (target.meshToBody)
                    TransformPositions(target.meshToBody->Invert(), positions);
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
        for (auto& target : Track().rebuildTargets)
            RestoreRebuildTarget(target);
        Track().rebuildTargets.clear();
        Track().rebuildMappings.clear();
        Track().rebuildRequestFailed = false;
        Track().rebuildRequestFailures = 0;
        Track().rebuildSeenRevision = 0;
        Track().rebuildRevisionChangedNs = 0;
        Track().rebuildPendingSinceNs = 0;
        Track().rebuildsOfRevision = 0;
    }

    // hair_detect.inl
    bool IsExcludedHairShape(std::string_view name);
    enum class WigRest { kNotAWig, kFound, kMissing };
    WigRest ReadWigRestPositions(RE::BSGeometry* geometry, std::size_t vertexCount, const std::vector<Triangle>& triangles,
                                 std::vector<Vec3>& out, std::string& source);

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
                if (IsListedHairCollisionShape(name) && !IsExcludedHairShape(name) &&
                    std::find(out.begin(), out.end(), geometry) == out.end())
                    out.push_back(geometry);
            } else if (auto* node = object->AsNode()) {
                const auto& children = node->GetChildren();
                for (std::size_t i = 0; i < ChildSlots(children); ++i)
                    stack.push_back(children[i].get());
            }
        }
    }

    std::vector<Triangle> ReadRebuildTriangles(const RE::NiSkinPartition& skinPartition)
    {
        std::vector<Triangle> out;
        for (std::uint32_t p = 0; p < skinPartition.numPartitions; ++p) {
            const auto& part = skinPartition.partitions[p];
            for (std::uint32_t t = 0; part.triList && t < part.triangles; ++t) {
                const Triangle triangle{part.triList[t * 3], part.triList[t * 3 + 1], part.triList[t * 3 + 2]};
                if (triangle.a < skinPartition.vertexCount && triangle.b < skinPartition.vertexCount &&
                    triangle.c < skinPartition.vertexCount)
                    out.push_back(triangle);
            }
        }
        return out;
    }

    // Kept for the whole session: a mesh can outlive a load. UI-task thread only.
    DeformedMeshMemory g_deformedMeshes;

    std::string DeformedMeshKey(std::uint32_t ownerFormId, const std::string& name)
    {
        return std::to_string(ownerFormId) + "|" + name;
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
        std::vector<Triangle> triangles;
        bool readable = false;
        {
            {
                SkinLockGuard skinLock(*skin);
                target.authored = skin->skinPartition;
            }
            RebuildMeshLock lock(geometry, *skin);
            readable = ReadRebuildPositions(geometry, target.authored.get(), positions);
            if (readable)
                triangles = ReadRebuildTriangles(*target.authored);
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
            // A wig is equipment: RaceMenu may already have morphed it like the Body, and following the Body from there
            // would apply the change twice. Its file has the unmorphed positions.
            std::vector<Vec3> rest;
            std::string restSource;
            const auto* known = g_deformedMeshes.Authored(DeformedMeshKey(ownerFormId, name), positions);
            const auto wig = target.dynamicData ? WigRest::kNotAWig :
                ReadWigRestPositions(geometry, positions.size(), triangles, rest, restSource);
            if (known) {
                // Our own result in a new mesh object. FSMP builds from what the mesh holds, so nothing has to be rebuilt.
                SKSE::log::info("[HCBF][REBUILD] name='{}' already has HCBF's shape (the mesh was replaced by a copy)", name);
                capture->positions = *known;
            } else if (wig == WigRest::kFound) {
                float maxSquared = 0.0f;
                for (std::size_t i = 0; i < rest.size(); ++i)
                    maxSquared = std::max(maxSquared, LengthSquared(Subtract(positions[i], rest[i])));
                target.forceRebuild = maxSquared >= kRebuildMinDelta * kRebuildMinDelta;
                SKSE::log::info("[HCBF][WIG] name='{}' unmorphed positions from '{}' (worn mesh differs by {:.4f})",
                                name, restSource, std::sqrt(maxSquared));
                capture->positions = std::move(rest);
            } else {
                if (wig == WigRest::kMissing)
                    SKSE::log::warn("[HCBF][WIG] name='{}': its file has no matching mesh; using the worn mesh as it is", name);
                capture->positions = positions;
            }
            target.meshToBody = MeshToBodyTransform(*skin);
            if (target.meshToBody) {
                const auto& t = target.meshToBody->translate;
                if (!known)  // remembered in the Body's coordinates
                    TransformPositions(*target.meshToBody, capture->positions);
                SKSE::log::info("[HCBF][REBUILD] name='{}' uses its own coordinates; offset to the Body ({:.2f}, {:.2f}, {:.2f})", name, t.x, t.y, t.z);
            }
            capture->triangles = std::move(triangles);
            target.written = std::move(positions);
            target.capture = std::move(capture);
            SKSE::log::info("[HCBF][REBUILD] collision mesh found name='{}' target={} vertices={} positions={}",
                            name, target.id, target.written.size(),
                            target.dynamicData ? "dynamic (BSDynamicTriShape)" : "skin partition (BSTriShape)");
        }
        Track().rebuildTargets.push_back(std::move(target));
    }

    // Current Body surface point + authored offset. Also moves the stored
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

    // Papyrus runs the request when it gets to it, which can take long in a script-heavy game. Called on a VM thread after
    // DynamicHDT.ResetPhysics has returned; FSMP does the rebuild on the next frame. Only measures and logs.
    constexpr std::int64_t kSlowPapyrusNs = 2'000'000'000;

    class RebuildRequestDone final : public RE::BSScript::IStackCallbackFunctor
    {
    public:
        RebuildRequestDone(std::shared_ptr<ActorTrack> track, std::int64_t requestedNs) :
            track_(std::move(track)), requestedNs_(requestedNs)
        {}

        void operator()(RE::BSScript::Variable) override
        {
            try {
                TrackScope scope(track_, TrackScope::Use::kNameOnly);
                auto expected = requestedNs_;
                const bool newest = track_->rebuildWaitingSinceNs.compare_exchange_strong(expected, 0, std::memory_order_acq_rel);
                if (newest && IsPlayerTrack() && g_checkPlayerRebuild.load(std::memory_order_acquire)) {
                    // FSMP's own task may already have run by now, so the objects to compare with were copied before the request.
                    std::lock_guard lock(track_->rebuildCheckMutex);
                    track_->rebuildRanNs = SteadyNowNs();
                }
                const auto waitedNs = SteadyNowNs() - requestedNs_;
                if (waitedNs >= kSlowPapyrusNs)
                    SKSE::log::warn("[HCBF][TIMING] Papyrus was busy: it ran the rebuild request only after {:.1f} s (time in menus included)", waitedNs / 1.0e9);
                else
                    SKSE::log::info("[HCBF][TIMING] Papyrus ran the rebuild request after {:.0f} ms", waitedNs / 1.0e6);
            } catch (...) {
                // Logging only.
            }
        }

        void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

    private:
        std::shared_ptr<ActorTrack> track_;
        std::int64_t requestedNs_;
    };

    // The game crashes when a plugin calls a global function that its script does not have, e.g. when an old DynamicHDT.pex
    // overwrites FSMP's. This is the lookup DispatchStaticCall does first anyway, so it costs nothing extra.
    bool HasResetPhysics(RE::BSScript::Internal::VirtualMachine& vm)
    {
        RE::BSTSmartPointer<RE::BSScript::ObjectTypeInfo> type;
        if (!vm.GetScriptObjectType1("DynamicHDT", type) || !type || !type->IsLinkedValid())
            return false;
        const auto* functions = type->GetGlobalFuncIter();
        for (std::uint32_t i = 0; i < type->GetNumGlobalFuncs(); ++i) {
            if (functions[i].func && functions[i].func->GetName() == "ResetPhysics")
                return true;
        }
        return false;
    }

    bool RequestPhysicsRebuild()
    {
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        RE::Actor* actor = CurrentActor();
        if (!vm || !actor || !HasResetPhysics(*vm))
            return false;
        auto* args = RE::MakeFunctionArguments(std::move(actor), false);
        const auto now = SteadyNowNs();
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback(new RebuildRequestDone(CurrentTrackRef(), now));
        if (IsPlayerTrack() && g_checkPlayerRebuild.load(std::memory_order_acquire)) {
            auto objects = CurrentFsmpObjects();
            std::lock_guard lock(Track().rebuildCheckMutex);
            Track().objectsBeforeRebuild = std::move(objects);
            Track().rebuildRanNs = 0;
        }
        Track().rebuildWaitingSinceNs.store(now, std::memory_order_release);
        if (vm->DispatchStaticCall("DynamicHDT", "ResetPhysics", args, callback))
            return true;
        Track().rebuildWaitingSinceNs.store(0, std::memory_order_release);
        return false;
    }

    bool TryPhysicsRebuild()
    {
        Track().rebuildLastRequestNs = SteadyNowNs();
        Track().rebuildRequestFailed = !RequestPhysicsRebuild();
        g_lastPhysicsRebuildNs = Track().rebuildLastRequestNs;
        g_stepWindowEndNs.store(g_lastPhysicsRebuildNs + 500'000'000, std::memory_order_release);
        Track().rebuildRequestFailures = Track().rebuildRequestFailed ? Track().rebuildRequestFailures + 1 : 0;
        return !Track().rebuildRequestFailed;
    }

    constexpr std::int64_t kRebuildCheckDelayNs = 200'000'000;
    constexpr std::int64_t kFullResetSpacingNs = 10'000'000'000;  // it rebuilds everybody, so not too often
    std::int64_t g_lastFullResetNs = 0;

    bool RunConsoleCommand(std::string_view command)
    {
        auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::Script>();
        auto* script = factory ? factory->Create() : nullptr;
        if (!script)
            return false;
        script->SetCommand(command);
        script->CompileAndRun(nullptr);
        delete script;
        return true;
    }

    // A rebuild replaces the actor's objects in FSMP's world. If all of them are still there, FSMP has rebuilt the wrong
    // skeleton. FSMP's own console command "smp reset" reads every mesh again.
    void CheckRebuildHappened()
    {
        if (!IsPlayerTrack())
            return;
        const auto now = SteadyNowNs();
        std::vector<const void*> before;
        {
            std::lock_guard lock(Track().rebuildCheckMutex);
            if (Track().rebuildRanNs != 0 && g_lastStepNs.load(std::memory_order_relaxed) - Track().rebuildRanNs >= kRebuildCheckDelayNs) {
                before = std::move(Track().objectsBeforeRebuild);
                Track().objectsBeforeRebuild.clear();
                Track().rebuildRanNs = 0;
            }
        }
        if (!before.empty()) {
            const auto objects = CurrentFsmpObjects();
            const std::unordered_set<const void*> after(objects.begin(), objects.end());
            const std::unordered_set<const void*> old(before.begin(), before.end());
            const auto removed = std::count_if(before.begin(), before.end(), [&](const void* object) { return !after.contains(object); });
            const auto added = std::count_if(objects.begin(), objects.end(), [&](const void* object) { return !old.contains(object); });
            // Only removed or only added: an NPC came or went.
            if (removed == 0 || added == 0) {
                Track().fullResetPending = true;
                SKSE::log::warn("[HCBF][REBUILD] FSMP did not rebuild the player's physics (objects: {} before, {} removed, {} added); it probably took the first-person skeleton", before.size(), removed, added);
            } else {
                Track().fullResetPending = false;
                SKSE::log::info("[HCBF][REBUILD] FSMP rebuilt the physics (objects: {} before, {} removed, {} added)", before.size(), removed, added);
            }
        }
        if (Track().fullResetPending && (g_lastFullResetNs == 0 || now - g_lastFullResetNs >= kFullResetSpacingNs)) {
            Track().fullResetPending = false;
            g_lastFullResetNs = now;
            if (RunConsoleCommand("smp reset"))
                SKSE::log::info("[HCBF][REBUILD] ran \"smp reset\" instead, which rebuilds everybody");
            else
                SKSE::log::error("[HCBF][REBUILD] \"smp reset\" could not be run");
        }
    }

    void ApplyRebuildResults(std::uint64_t epoch, std::uint64_t revision, std::vector<RebuildResult>& results)
    {
        if (epoch != g_bodyTrackingEpoch.load(std::memory_order_acquire))
            return;
        bool changed = false;
        for (auto& result : results) {
            const auto it = std::find_if(Track().rebuildTargets.begin(), Track().rebuildTargets.end(),
                [&](const RebuildTarget& target) { return target.id == result.targetId; });
            if (it == Track().rebuildTargets.end())
                continue;
            it->appliedRevision = revision;
            if (!result.mapping || result.positions.size() != it->written.size())
                continue;  // mapping failed (already logged); retried with the next Body revision
            Track().rebuildMappings[result.mapping->bodyName] = result.mapping;
            if (it->meshToBody)
                TransformPositions(it->meshToBody->Invert(), result.positions);

            float maxSquared = 0.0f;
            for (std::size_t i = 0; i < result.positions.size(); ++i)
                maxSquared = std::max(maxSquared, LengthSquared(Subtract(result.positions[i], it->written[i])));
            const float maxDelta = std::sqrt(maxSquared);
            if (maxDelta < kRebuildMinDelta && !it->forceRebuild) {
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
            g_deformedMeshes.Remember(DeformedMeshKey(it->capture->ownerFormId, it->capture->bodyName), it->capture->positions, it->written);
            it->forceRebuild = false;
            it->verifyPending = true;
            it->reverts = 0;
            changed = true;
            SKSE::log::info("[HCBF][REBUILD] collision mesh updated name='{}' target={} bodyRevision={} maxDelta={:.4f} writeMs={:.3f}",
                            result.mapping->bodyName, it->id, revision, maxDelta,
                            (SteadyNowNs() - writeStartNs) / 1.0e6);
        }
        if (!changed)
            return;
        ++Track().rebuildsOfRevision;
        if (TryPhysicsRebuild())
            SKSE::log::info("[HCBF][REBUILD] physics rebuild requested (DynamicHDT.ResetPhysics) bodyRevision={}", revision);
        else
            SKSE::log::warn("[HCBF][REBUILD] DynamicHDT.ResetPhysics could not be called; retrying");
    }

    // The game may rewrite head-part vertices (face morphs). FSMP keeps what it has read, so the data only has to be
    // right when FSMP reads it: put it back, and rebuild once more if it was lost right after our own write.
    void RetryPhysicsRebuild()
    {
        if (!Track().rebuildRequestFailed ||
            (Track().rebuildRequestFailures >= kRebuildFastRetries &&
             SteadyNowNs() - Track().rebuildLastRequestNs < kRebuildSlowRetryNs))
            return;
        if (TryPhysicsRebuild())
            SKSE::log::info("[HCBF][REBUILD] physics rebuild requested after a retry");
        else if (Track().rebuildRequestFailures == kRebuildFastRetries)
            SKSE::log::error("[HCBF][REBUILD] DynamicHDT.ResetPhysics cannot be called (retrying every 10 s); the hair collision keeps its old shape until then. Scripts\\DynamicHDT.pex is missing, or an old one overwrites the one of FSMP 4.1.1 or later.");
    }

    void VerifyRebuildTargets()
    {
        RetryPhysicsRebuild();
        CheckRebuildHappened();
        bool rebuild = false;
        std::vector<Vec3> current;
        for (auto& target : Track().rebuildTargets) {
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
        for (const auto& target : Track().rebuildTargets) {
            if (target.disabled || target.appliedRevision == bodyGuard->revision)
                continue;
            RebuildJob job{target.id, target.capture, nullptr};
            if (const auto it = Track().rebuildMappings.find(target.capture->bodyName); it != Track().rebuildMappings.end())
                job.previous = it->second;
            jobs.push_back(std::move(job));
        }
        if (jobs.empty())
            return;
        Track().rebuildJobActive.store(true, std::memory_order_release);
        try {
            std::thread([track = CurrentTrackRef(), jobs = std::move(jobs), guard = std::move(bodyGuard)]() mutable {
                TrackScope scope(track, TrackScope::Use::kNameOnly);  // also keeps the snapshot store of the guard alive
                auto bodyGuard = std::move(guard);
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
                        tasks->AddUITask([track, epoch, revision, results] {
                            TrackScope taskScope(track);
                            ApplyRebuildResults(epoch, revision, *results);
                            Track().rebuildJobActive.store(false, std::memory_order_release);
                        });
                        queued = true;
                    }
                } catch (const std::exception& e) {
                    SKSE::log::error("[HCBF][REBUILD] worker failed: {}", e.what());
                } catch (...) {
                    SKSE::log::error("[HCBF][REBUILD] worker failed with an unknown exception");
                }
                if (!queued)
                    Track().rebuildJobActive.store(false, std::memory_order_release);
            }).detach();
        } catch (const std::exception& e) {
            Track().rebuildJobActive.store(false, std::memory_order_release);
            SKSE::log::error("[HCBF][REBUILD] unable to start the worker: {}", e.what());
        }
    }

    // hair_detect.inl
    void DetectHairCollisions(RE::Actor* player);
    void CollectDetectedHairShapes(RE::Actor* player, std::vector<RE::BSGeometry*>& out);

    constexpr std::uint32_t kMaxRebuildsOfRevision = 12;
    constexpr std::int64_t kRebuildPauseNs = 30'000'000'000;

    // Called from the throttled lifecycle UI task (at most every 250 ms).
    void UpdateRebuildTargets()
    {
        auto* player = CurrentActor();
        auto* root = player ? player->Get3D() : nullptr;
        if (!root)
            return;

        DetectHairCollisions(player);

        std::vector<RE::BSGeometry*> found;
        CollectRebuildGeometries(root, found);
        CollectDetectedHairShapes(player, found);
        for (auto it = Track().rebuildTargets.begin(); it != Track().rebuildTargets.end();) {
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
                it = Track().rebuildTargets.erase(it);
            }
        }
        for (auto* geometry : found) {
            AddRebuildTarget(geometry, player->GetFormID());
            Track().rebuildTargetAddedNs = SteadyNowNs();
        }

        auto bodyGuard = Track().bodySnapshot.acquire();
        if (!bodyGuard || bodyGuard->trackingEpoch != g_bodyTrackingEpoch.load(std::memory_order_acquire))
            return;
        const auto revision = bodyGuard->revision;
        const auto now = SteadyNowNs();
        if (revision != Track().rebuildSeenRevision) {
            Track().rebuildSeenRevision = revision;
            Track().rebuildRevisionChangedNs = now;
            Track().rebuildsOfRevision = 0;
        }
        const bool pending = std::any_of(Track().rebuildTargets.begin(), Track().rebuildTargets.end(),
            [&](const RebuildTarget& target) { return !target.disabled && target.appliedRevision != revision; });
        if (!pending) {
            Track().rebuildPendingSinceNs = 0;
            VerifyRebuildTargets();
            return;
        }
        // Every rebuild resets the hair. If meshes keep being replaced without a change of the Body, do not follow each time.
        if (Track().rebuildsOfRevision >= kMaxRebuildsOfRevision) {
            if (now - Track().rebuildLastRequestNs < kRebuildPauseNs) {
                if (ShouldLogWarningOnce("rebuild-pause:" + Track().logName))
                    SKSE::log::warn("[HCBF][CHECK] the hair's mesh is replaced again and again; waiting {} s before the next physics rebuild. Please report this log.",
                                    kRebuildPauseNs / 1'000'000'000);
                return;
            }
        }
        if (Track().rebuildPendingSinceNs == 0)
            Track().rebuildPendingSinceNs = now;
        if (Track().rebuildJobActive.load(std::memory_order_acquire))
            return;
        // One body change often arrives in several steps (weight, OBody, RaceMenu). Wait until it settles,
        // because every rebuild costs a short main-thread stall inside FSMP. The same applies to the hair: the game
        // rebuilds the head several times in the first seconds after a load.
        const auto delayNs = static_cast<std::int64_t>(g_runtimeOptions.rebuildDelayMs) * 1'000'000;
        if (now - std::max(Track().rebuildRevisionChangedNs, Track().rebuildTargetAddedNs) < delayNs && now - Track().rebuildPendingSinceNs < kRebuildMaxWaitNs)
            return;
        if (!IsPlayerTrack() && (g_playerTrack->rebuildJobActive.load(std::memory_order_acquire) ||
                                 now - g_lastPhysicsRebuildNs < kFollowerRebuildSpacingNs ||
                                 std::any_of(g_followerTracks.begin(), g_followerTracks.end(),
                                     [](const auto& track) { return track->rebuildJobActive.load(std::memory_order_acquire); })))
            return;  // one actor at a time, the player first
        Track().rebuildPendingSinceNs = 0;
        StartRebuildJob(std::move(bodyGuard));
    }
