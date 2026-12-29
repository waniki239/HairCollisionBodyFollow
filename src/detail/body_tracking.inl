// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.

    void SetSelectedBodyGeometry(RE::BSGeometry* geometry)
    {
        // Avoid releasing and reacquiring the same NiObject reference on every
        // Body notification; a transient refcount drop could otherwise destroy it.
        if (Track().selectedBodyGeometryRef.get() != geometry)
            Track().selectedBodyGeometryRef.reset(geometry);
        Track().selectedBodyGeometry.store(reinterpret_cast<RE::BSTriShape*>(geometry), std::memory_order_release);
    }



    // RAII wrapper so an exception inside the locked region can never leave
    // NiSkinInstance::lock held (RaceMenu/renderer share this lock).
    class SkinLockGuard {
    public:
        explicit SkinLockGuard(RE::NiSkinInstance& skin) :
            cs_(reinterpret_cast<LPCRITICAL_SECTION>(&skin.lock))
        {
            EnterCriticalSection(cs_);
        }
        ~SkinLockGuard() { LeaveCriticalSection(cs_); }
        SkinLockGuard(const SkinLockGuard&) = delete;
        SkinLockGuard& operator=(const SkinLockGuard&) = delete;

    private:
        LPCRITICAL_SECTION cs_;
    };

    // True for a mesh that covers the torso. "BaseShape" is a common name, so gloves, boots and props are told apart by bones.
    bool HasTorsoBones(const RE::NiSkinInstance& skin)
    {
        if (!skin.skinData || !skin.bones)
            return false;
        bool spine = false, lower = false;
        const auto count = skin.skinData->GetBoneCount();
        for (std::uint32_t i = 0; i < count; ++i) {
            const char* text = !skin.bones[i] ? nullptr : skin.bones[i]->name.c_str();
            const std::string_view name = text ? text : "";
            spine |= name.starts_with("NPC Spine2");
            lower |= name.starts_with("NPC Pelvis") || name.find("Breast") != std::string_view::npos;
        }
        return spine && lower;
    }

    const NifWornInfo& WornModelInfo(const std::string& path);  // hair_detect.inl

    // The name of a shape in its file. Without this, a body that is the only shape of its model (the naked body of UBE) is
    // not recognised.
    std::string ShapeNameInFile(RE::BSGeometry* geometry)
    {
        std::string name = geometry->name.c_str();
        auto* actor = IsAttachedModelName(name) ? CurrentActor() : nullptr;
        auto* biped = actor ? actor->GetActorRuntimeData().biped.get() : nullptr;
        if (!biped)
            return name;
        const auto* base = actor->GetActorBase();
        const auto sex = base && base->GetSex() == RE::SEX::kMale ? RE::SEX::kMale : RE::SEX::kFemale;
        for (std::uint32_t index = 0; index < RE::BIPED_OBJECTS::kEditorTotal; ++index) {
            const auto& object = biped->objects[index];
            if (!WalkTree(object.partClone.get(), [&](RE::NiAVObject* child) { return child->AsGeometry() == geometry; }))
                continue;
            for (const char* model : {object.part ? object.part->GetModel() : nullptr,
                                      object.addon ? object.addon->bipedModels[static_cast<std::size_t>(sex)].GetModel() : nullptr}) {
                if (!model || !*model)
                    continue;
                for (const auto& path : BuildWeightVariantPaths(NormalizeMeshPath(model))) {
                    if (const auto& shapes = WornModelInfo(path).shapes; shapes.size() == 1 && !shapes.front().empty())
                        return shapes.front();
                }
            }
        }
        return name;
    }

    void InspectGeometry(RE::BSGeometry* geometry,
                         std::unordered_set<RE::BSGeometry*>& seen,
                         bool sampleBody,
                         bool sampleAll)
    {
        if (!geometry) {
            return;
        }

        auto skin = geometry->GetGeometryRuntimeData().skinInstance;
        if (!skin) {
            return;
        }
        seen.insert(geometry);

        RE::NiPointer<RE::NiSkinPartition> currentPartition;
        {
            SkinLockGuard lock(*skin);
            currentPartition = skin->skinPartition;
        }
        if (!currentPartition) {
            return;
        }

        const std::string shapeName = ShapeNameInFile(geometry);
        if (shapeName.rfind("Body [", 0) == 0 && !IsBodyShape(shapeName) &&
            g_runtimeOptions.diagnosticsEnabled) {
            SKSE::log::info(
                "[HCBF] ignored unsupported Body geometry shape='{}' geometry={} skin={}",
                shapeName, static_cast<const void*>(geometry), static_cast<const void*>(skin.get()));
        }
        auto it = Track().shapes.find(geometry);
        if (it == Track().shapes.end() && IsWatchedShape(shapeName) && g_runtimeOptions.diagnosticsEnabled) {
            LogTransformChain(geometry, shapeName);
        }
        const bool isNewShape = it == Track().shapes.end();
        if (isNewShape && IsBodyShape(shapeName) && !IsPrimaryBodyShape(shapeName) && !HasTorsoBones(*skin))
            return;
        if (!isNewShape) {
            it->second.geometry = geometry;
            if (it->first == Track().snapshotBodyGeometry)
                SetSelectedBodyGeometry(geometry);
        }
        const bool partitionChanged = !isNewShape &&
                                      it->second.partition.get() != currentPartition.get();
        const bool periodicSample = sampleAll || (sampleBody && IsBodyShape(shapeName));
        if (!isNewShape && !partitionChanged && !periodicSample) {
            return;
        }

        // Read the actual currently-published partition and its CPU vertex buffer
        // under the same lock RaceMenu uses when replacing skinPartition.
        std::vector<Vec3> currentVertices;
        std::vector<Triangle> currentTriangles;
        bool copied = false;
        {
            SkinLockGuard lock(*skin);
            currentPartition = skin->skinPartition;
            copied = CopyPositions(currentPartition.get(), currentVertices, shapeName);
            if (copied && IsBodyShape(shapeName))
                CopyTriangles(currentPartition.get(), currentTriangles);
        }
        if (!currentPartition || !copied) {
            return;
        }

        // A Geometry may keep its address while RaceMenu replaces its Skin.
        // Because states are keyed by Geometry (not Skin), detect that replacement
        // explicitly instead of treating a shared-Skin alias as the same shape.
        if (!isNewShape && it->second.skin.get() != skin.get()) {
            auto& replaced = it->second;
            const auto* oldSkin = replaced.skin.get();
            const bool isSelectedGeometry = geometry == Track().snapshotBodyGeometry;
            const bool wasSharedSelectedSkin = oldSkin && oldSkin == Track().snapshotBodySkin &&
                !isSelectedGeometry && IsBodyShape(shapeName) && IsPrimaryBodyShape(shapeName);
            replaced.skin = skin;
            replaced.partition = currentPartition;
            replaced.geometry = geometry;
            replaced.shapeName = shapeName;
            replaced.vertices = currentVertices;

            if (IsBodyShape(shapeName)) {
                // A replaced Skin is a new live Body surface. The previous FSMP
                // mapping is retained separately and will carry its surface anchors
                // and collision offsets onto this current Geometry.
                replaced.triangles = currentTriangles;
                AssignBodyBaseline(replaced, "skin-replaced");
                replaced.bodyGeneration = AdvanceBodyGeneration();

                if (isSelectedGeometry || wasSharedSelectedSkin) {
                    const auto oldSelectedSkin = Track().snapshotBodySkin;
                    Track().snapshotBodySkin = skin.get();
                    Track().snapshotBodyGeometry = geometry;
                    Track().snapshotBodyIsPreferred = IsPrimaryBodyShape(shapeName);
                    SetSelectedBodyGeometry(geometry);
                    Track().bodySnapshot.publish(nullptr);
                    PublishBodySnapshot(replaced);
                    SKSE::log::info(
                        "[HCBF] Body Skin replacement shape='{}' reason='new-live-mesh-baseline' oldSkin={} newSkin={} geometry={} generation={} vertices={} triangles={}",
                        shapeName,
                        static_cast<const void*>(oldSelectedSkin), static_cast<const void*>(skin.get()),
                        static_cast<const void*>(geometry), replaced.bodyGeneration,
                        replaced.baselineVertices.size(), replaced.triangles.size());
                    FlushLog();
                } else {
                    SKSE::log::info(
                        "[HCBF] non-selected Body Geometry Skin replaced shape='{}' oldSkin={} newSkin={} geometry={} vertices={} triangles={}",
                        shapeName, static_cast<const void*>(oldSkin), static_cast<const void*>(skin.get()),
                        static_cast<const void*>(geometry), replaced.vertices.size(), replaced.triangles.size());
                }
            }
            return;
        }

        if (isNewShape) {
            ShapeState state;
            state.geometry = geometry;
            state.skin = skin;
            state.partition = currentPartition;
            state.shapeName = shapeName;
            state.vertices = std::move(currentVertices);
            if (IsBodyShape(shapeName)) {
                state.triangles = std::move(currentTriangles);
                AssignBodyBaseline(state, "new-shape");
                state.bodyGeneration = AdvanceBodyGeneration();
            }
            auto [insertedIt, inserted] = Track().shapes.emplace(geometry, std::move(state));
            bool selectedBodySnapshot = false;
            if (inserted && IsBodyShape(shapeName)) {
                const bool preferred = IsPrimaryBodyShape(shapeName);
                const auto selectedGeometry = Track().selectedBodyGeometry.load(std::memory_order_acquire);
                const bool sameSelectedGeometry =
                    selectedGeometry == reinterpret_cast<RE::BSTriShape*>(geometry);
                const bool replacingSkinOnSelectedGeometry = Track().snapshotBodySkin && sameSelectedGeometry;

                if (!Track().snapshotBodySkin || (preferred && !Track().snapshotBodyIsPreferred) ||
                    replacingSkinOnSelectedGeometry) {
                    const auto oldSelectedSkin = Track().snapshotBodySkin;
                    if (replacingSkinOnSelectedGeometry) {
                        // A Skin replacement is a new live Body Geometry generation.
                        AssignBodyBaseline(insertedIt->second, "skin-replaced-on-selected-geometry");
                        insertedIt->second.bodyGeneration = AdvanceBodyGeneration();
                        Track().bodySnapshot.publish(nullptr);
                    }

                    Track().snapshotBodySkin = skin.get();
                    Track().snapshotBodyGeometry = geometry;
                    Track().snapshotBodyIsPreferred = preferred;
                    selectedBodySnapshot = true;
                    if (preferred) {
                    }

                    if (replacingSkinOnSelectedGeometry) {
                        SKSE::log::info(
                            "[HCBF] selected Body deformation source shape='{}' reason='skin-replacement-new-baseline' oldSkin={} newSkin={} geometry={} generation={} vertices={} triangles={}",
                            shapeName, static_cast<const void*>(oldSelectedSkin),
                            static_cast<const void*>(skin.get()), static_cast<const void*>(geometry),
                            insertedIt->second.bodyGeneration,
                            insertedIt->second.baselineVertices.size(), insertedIt->second.triangles.size());
                        FlushLog();
                    }
                }
            }
            if (inserted) {
                if (selectedBodySnapshot)
                    SetSelectedBodyGeometry(geometry);
                if (IsBodyShape(shapeName)) {
                    const auto selectedGeometry = Track().selectedBodyGeometry.load(std::memory_order_acquire);
                    const bool sameSelectedGeometry = selectedGeometry == reinterpret_cast<RE::BSTriShape*>(geometry);
                    SKSE::log::info(
                        "[HCBF] new Body Geometry observed shape='{}' skin={} geometry={} selected={} sameSelectedGeometry={} selectedGeometry={} selectedSkin={}",
                        shapeName, static_cast<const void*>(skin.get()), static_cast<const void*>(geometry),
                        selectedBodySnapshot, sameSelectedGeometry,
                        static_cast<const void*>(Track().snapshotBodyGeometry), static_cast<const void*>(Track().snapshotBodySkin));
                }
                const auto& baseline = insertedIt->second;
                const bool watchedShape = IsWatchedShape(baseline.shapeName);
                if (watchedShape) {
                    SKSE::log::info("[HCBF] baseline shape='{}' vertices={}",
                                    baseline.shapeName, baseline.vertices.size());
                    LogPositions("BASELINE", baseline.shapeName, baseline.vertices);
                    if (g_runtimeOptions.diagnosticsEnabled)
                        DumpTopologyCsv(baseline.shapeName, currentPartition.get());
                }
                if (selectedBodySnapshot) {
                    Track().bodySnapshot.publish(nullptr);
                    PublishBodySnapshot(insertedIt->second);
                    SKSE::log::info(
                        "[HCBF] selected Body candidate shape='{}' reason='new-skin' preferred={} provisional={} skin={} geometry={} generation={} vertices={} triangles={}",
                        baseline.shapeName, Track().snapshotBodyIsPreferred, !Track().initialBodyBaselineConfirmed,
                        static_cast<const void*>(skin.get()), static_cast<const void*>(geometry),
                        baseline.bodyGeneration, baseline.baselineVertices.size(), baseline.triangles.size());
                }

                // Preserve the first-seen Body snapshot. CSV output is opt-in because
                // diagnostic exports can be large and are not required for deformation.
                if (g_runtimeOptions.diagnosticsEnabled && IsBodyShape(baseline.shapeName) && !g_bodyInitialDumped) {
                    g_bodyInitialDumped = true;
                    DumpPositionsCsv(baseline.shapeName, "initial_preload", baseline.vertices);
                }
                if (g_runtimeOptions.diagnosticsEnabled && IsListedHairCollisionShape(baseline.shapeName) && !g_targetHairInitialDumped) {
                    g_targetHairInitialDumped = true;
                    DumpPositionsCsv(baseline.shapeName, "initial", baseline.vertices);
                }
            }
            return;
        }

        auto& state = it->second;
        const std::string previousShapeName = state.shapeName;
        const bool incomingBody = IsBodyShape(shapeName);
        const bool incomingPreferred = IsPrimaryBodyShape(shapeName);
        const bool trackedPreferred = IsPrimaryBodyShape(previousShapeName);
        const bool preservePreferredAlias = state.geometry == Track().snapshotBodyGeometry &&
            trackedPreferred && IsBodyShape(previousShapeName) && incomingBody && !incomingPreferred;

        if (incomingBody && g_runtimeOptions.diagnosticsEnabled) {
            SKSE::log::info(
                "[HCBF] Body geometry observed shape='{}' previousShape='{}' skin={} geometry={} selectedSkin={} preferred={}",
                shapeName, previousShapeName, static_cast<const void*>(skin.get()),
                static_cast<const void*>(geometry), static_cast<const void*>(Track().snapshotBodySkin), incomingPreferred);
        }

        if (!preservePreferredAlias) {
            state.shapeName = shapeName;
        } else if (g_runtimeOptions.diagnosticsEnabled) {
            SKSE::log::info(
                "[HCBF] ignored lower-priority Body alias shape='{}' retainedShape='{}' skin={}",
                shapeName, previousShapeName, static_cast<const void*>(skin.get()));
        }
        const bool preferredUpgrade = incomingBody && incomingPreferred &&
            (!Track().snapshotBodySkin || !Track().snapshotBodyIsPreferred);
        if (preferredUpgrade) {
            const auto oldSelectedSkin = Track().snapshotBodySkin;
            Track().snapshotBodySkin = skin.get();
            Track().snapshotBodyGeometry = geometry;
            Track().snapshotBodyIsPreferred = true;
            state.geometry = geometry;
            state.partition = currentPartition;
            state.vertices = currentVertices;
            // Keep this Geometry's own first-seen coordinates. FSMP anchors from
            // the previous selected Geometry are remapped onto its current surface.
            state.triangles = currentTriangles;
            AssignBodyBaseline(state, "preferred-upgrade");
            state.bodyGeneration = AdvanceBodyGeneration();
            SetSelectedBodyGeometry(geometry);
            Track().bodySnapshot.publish(nullptr);
            PublishBodySnapshot(state);
            SKSE::log::info(
                "[HCBF] selected Body candidate shape='{}' reason='{}' provisional={} oldSkin={} newSkin={} geometry={} generation={} vertices={} triangles={}",
                shapeName, "preferred-upgrade-new-baseline", !Track().initialBodyBaselineConfirmed,
                static_cast<const void*>(oldSelectedSkin), static_cast<const void*>(skin.get()),
                static_cast<const void*>(geometry), state.bodyGeneration,
                state.baselineVertices.size(), state.triangles.size());
            return;
        }

        const bool actualPartitionChanged = state.partition.get() != currentPartition.get();
        const bool bodyTopologyChanged = IsBodyShape(state.shapeName) && currentTriangles != state.triangles;
        bool vertexDataChanged = state.vertices.size() != currentVertices.size();
        if (!vertexDataChanged) {
            for (std::size_t i = 0; i < currentVertices.size(); ++i) {
                const auto& a = state.vertices[i];
                const auto& b = currentVertices[i];
                if (std::abs(a.x - b.x) > 1.0e-6f ||
                    std::abs(a.y - b.y) > 1.0e-6f ||
                    std::abs(a.z - b.z) > 1.0e-6f) {
                    vertexDataChanged = true;
                    break;
                }
            }
        }

        // A partition pointer swap alone is not a vertex displacement. Track the
        // new partition, but only emit DIFF/CSV when vertex data actually changed.
        const bool watchedShape = IsWatchedShape(state.shapeName);
        if (watchedShape && actualPartitionChanged && !vertexDataChanged) {
            SKSE::log::info("[HCBF] partition-swap-without-vertex-change shape='{}' vertices={}",
                            state.shapeName, currentVertices.size());
        }

        if (watchedShape && vertexDataChanged) {
            const char* reason = actualPartitionChanged ? "partition-swap+vertex-change" : "in-place-vertex-change";
            ReportDifference(state.shapeName, state.vertices, currentVertices, reason);

            if (g_runtimeOptions.diagnosticsEnabled) {
                std::ostringstream label;
                if (IsBodyShape(state.shapeName)) {
                    const auto sequence = ++g_bodyDumpSequence;
                    label << "update_" << std::setw(3) << std::setfill('0') << sequence;
                    DumpPositionsCsv(state.shapeName, label.str(), currentVertices);
                } else if (IsListedHairCollisionShape(state.shapeName)) {
                    const auto sequence = ++g_targetHairDumpSequence;
                    label << "update_" << std::setw(3) << std::setfill('0') << sequence;
                    DumpPositionsCsv(state.shapeName, label.str(), currentVertices);
                }
            }
        }

        if (actualPartitionChanged || vertexDataChanged || bodyTopologyChanged) {
            if (watchedShape) {
                SKSE::log::info("[HCBF] update shape='{}' partitionChanged={} vertexDataChanged={} topologyChanged={}",
                                state.shapeName, actualPartitionChanged, vertexDataChanged, bodyTopologyChanged);
            }
            state.partition = currentPartition;
            if (IsBodyShape(state.shapeName)) {
                const bool topologyChanged = bodyTopologyChanged;
                const bool vertexCountChanged = currentVertices.size() != state.baselineVertices.size();
                if (currentTriangles.empty()) {
                    // Never keep applying a mapping against a topology we can no longer read.
                    state.triangles.clear();
                    state.vertices = currentVertices;
                    state.partition = currentPartition;
                    if (state.geometry == Track().snapshotBodyGeometry) {
                        Track().bodySnapshot.publish(nullptr);
                        SKSE::log::warn("[HCBF] selected Body topology unavailable; deformation disabled until it can be rebuilt");
                    }
                } else if (topologyChanged || vertexCountChanged) {
                    // Do not project the old Body baseline onto a different topology.
                    // The new live Geometry becomes the current surface. The existing
                    // FSMP mapping's anatomical anchors/offsets are remapped separately.
                    state.vertices = currentVertices;
                    state.triangles = currentTriangles;
                    AssignBodyBaseline(state, "topology-changed");
                    state.bodyGeneration = AdvanceBodyGeneration();
                    SKSE::log::info("[HCBF] Body topology generation changed; current-surface remap required generation={} vertices={} triangles={}",
                                    state.bodyGeneration, state.vertices.size(), state.triangles.size());
                    state.vertices = currentVertices;
                    if (state.geometry == Track().snapshotBodyGeometry) {
                        PublishBodySnapshot(state);
                    }
                } else {
                    state.triangles = currentTriangles;
                    state.vertices = currentVertices;
                    if (vertexDataChanged && state.geometry == Track().snapshotBodyGeometry)
                        PublishBodySnapshot(state);
                }
            } else {
                state.vertices = std::move(currentVertices);
            }
        }


    }

