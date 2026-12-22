// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.

    void ConfirmInitialBodyBaselineIfRequested();
    bool RefreshSelectedBodyIfNeeded();

    // Fallback of ConfirmWithoutNotify when no validated rest baseline exists (UI-task thread only):
    // the live Body must stay unchanged this long before it is accepted as the baseline.
    constexpr std::int64_t kFallbackStableNs = 3'000'000'000;
    std::uint64_t g_fallbackConfirmHash = 0;
    std::int64_t g_fallbackStableSinceNs = 0;

    // [BodyChange] ConfirmWithoutNotify=1 (default): the unmorphed rest baseline does not
    // depend on when the morph owner finished, so the initial Body can be confirmed without
    // waiting for HCBFNative.NotifyBodyUpdated. With a validated rest shape this happens at once.
    // Without one (the baseline would be the live surface), the Body is confirmed only after its
    // vertices stayed unchanged for kFallbackStableNs, so a transient early mesh is not adopted.
    void MaybeAutoConfirmInitialBody()
    {
        if (!g_runtimeOptions.confirmWithoutNotify || g_initialBodyBaselineConfirmed ||
            g_initialBodyConfirmationPending.load(std::memory_order_acquire) || !g_snapshotBodyGeometry)
            return;
        const auto it = g_shapes.find(g_snapshotBodyGeometry);
        if (it == g_shapes.end())
            return;
        if (!it->second.baselineIsRest) {
            if (it->second.vertices.empty())
                return;
            const auto hash = HashPositions(it->second.vertices);
            const auto nowNs = SteadyNowNs();
            if (g_fallbackStableSinceNs == 0 || hash != g_fallbackConfirmHash) {
                g_fallbackConfirmHash = hash;
                g_fallbackStableSinceNs = nowNs;
                return;
            }
            if (nowNs - g_fallbackStableSinceNs < kFallbackStableNs)
                return;
            SKSE::log::warn("[HCBF] ConfirmWithoutNotify: no validated rest baseline; confirming the live Body after it stayed unchanged for {} s (its current surface becomes the baseline)",
                            kFallbackStableNs / 1000000000LL);
            g_initialBodyConfirmationPending.store(true, std::memory_order_release);
            return;
        }
        SKSE::log::info("[HCBF] ConfirmWithoutNotify: confirming the initial Body from its validated rest baseline (no NotifyBodyUpdated required)");
        g_initialBodyConfirmationPending.store(true, std::memory_order_release);
    }

    void QueueInitialPlayerScanTask()
    {
        const auto* tasks = SKSE::GetTaskInterface();
        const auto taskEpoch = g_bodyTrackingEpoch.load(std::memory_order_acquire);
        if (!tasks || g_initialPlayerScanTaskQueued.exchange(true, std::memory_order_acq_rel))
            return;
        tasks->AddUITask([taskEpoch] {
            if (taskEpoch != g_bodyTrackingEpoch.load(std::memory_order_acquire)) {
                g_initialPlayerScanTaskQueued.store(false, std::memory_order_release);
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (player && player->Get3D()) {
                // After initial confirmation, avoid copying every skinned mesh
                // on each throttled FSMP event. A cheap selected-Geometry
                // attachment/identity check handles the common case; a full
                // tree scan is reserved for detach/replacement recovery.
                if (g_initialPlayerScanComplete.load(std::memory_order_acquire) &&
                    RefreshSelectedBodyIfNeeded()) {
                    UpdateRebuildTargets();     // rebuild mode only
                    ProbeSelectedBodyChange();  // diagnostic, log-only
                    LogWritebackStatsIfDue();   // diagnostic, log-only
                    g_initialPlayerScanTaskQueued.store(false, std::memory_order_release);
                    return;
                }

                ScanPlayerMeshes(true, false);
                if (g_selectedBodyGeometry.load(std::memory_order_acquire)) {
                    g_initialPlayerScanComplete.store(g_initialBodyBaselineConfirmed, std::memory_order_release);
                    if (!g_initialBodyCandidateLogged) {
                        g_initialBodyCandidateLogged = true;
                        SKSE::log::info("[HCBF] initial player Body candidate discovered from FSMP event; ownerFormId={:08X} provisional={}",
                                        player->GetFormID(), !g_initialBodyBaselineConfirmed);
                    }
                    MaybeAutoConfirmInitialBody();
                    ConfirmInitialBodyBaselineIfRequested();
                    if (!g_initialBodyBaselineConfirmed) {
                        const auto nowNs = SteadyNowNs();
                        if (g_initialBodyCandidateFirstSeenNs == 0) {
                            g_initialBodyCandidateFirstSeenNs = nowNs;
                        } else if (!g_notifyBodyUpdatedTimeoutWarned &&
                                   nowNs - g_initialBodyCandidateFirstSeenNs > kNotifyBodyUpdatedTimeoutNs) {
                            g_notifyBodyUpdatedTimeoutWarned = true;
                            SKSE::log::warn(
                                "[HCBF] the initial Body is still unconfirmed {} s after the first Body candidate (confirmWithoutNotify={}); Body tracking stays provisional and no hair collision writeback happens yet. {}",
                                (nowNs - g_initialBodyCandidateFirstSeenNs) / 1000000000LL,
                                g_runtimeOptions.confirmWithoutNotify,
                                g_runtimeOptions.confirmWithoutNotify
                                    ? "No validated rest baseline was found and the live Body keeps changing; it is confirmed automatically once it stays unchanged for 3 s."
                                    : "[BodyChange] ConfirmWithoutNotify=0 waits for HCBFNative.NotifyBodyUpdated; call it from the body MOD or set ConfirmWithoutNotify=1.");
                            FlushLog();
                        }
                    }
                    UpdateRebuildTargets();  // rebuild mode only
                    QueueFsmpIntegrationWork();
                } else {
                    g_initialPlayerScanComplete.store(false, std::memory_order_release);
                }
            }
            g_initialPlayerScanTaskQueued.store(false, std::memory_order_release);
        });
    }

    void QueueBodyUpdate();

    // Promote the first discovered Body candidate to the formal baseline only
    // after the morph owner has reported that its update is complete. Called
    // exclusively from UI tasks, after the selected Geometry has been sampled.
    void ConfirmInitialBodyBaselineIfRequested()
    {
        if (g_initialBodyBaselineConfirmed) {
            g_initialBodyConfirmationPending.store(false, std::memory_order_release);
            return;
        }
        if (!g_initialBodyConfirmationPending.load(std::memory_order_acquire) ||
            !g_snapshotBodyGeometry) {
            return;
        }

        auto it = g_shapes.find(g_snapshotBodyGeometry);
        if (it == g_shapes.end() || it->second.baselineVertices.empty() ||
            it->second.vertices.empty() || it->second.triangles.empty() ||
            it->second.baselineVertices.size() != it->second.vertices.size()) {
            SKSE::log::warn("[HCBF] initial Body confirmation deferred: selected live Body candidate is not ready");
            return;
        }

        auto& state = it->second;
        // Confirm availability only. Do not rebase to the current morphed shape:
        // the first-seen or transferred rest surface must remain the reference so
        // the initial morph displacement is not discarded.
        g_initialBodyBaselineConfirmed = true;
        g_initialBodyCandidateLogged = true;
        g_initialBodyConfirmationPending.store(false, std::memory_order_release);
        g_initialPlayerScanComplete.store(true, std::memory_order_release);
        g_bodySnapshot.publish(nullptr);
        g_fsmpMapping.publish(nullptr);
        g_mappingFirstWritebackPending.store(false, std::memory_order_release);
        g_mappingPublishedAtNs.store(0, std::memory_order_release);
        PublishBodySnapshot(state);

        SKSE::log::info(
            "[HCBF] initial Body tracking confirmed shape='{}' generation={} vertices={} triangles={} baselinePreserved=true",
            state.shapeName, state.bodyGeneration, state.baselineVertices.size(), state.triangles.size());
        FlushLog();
    }


    // Before a Body Geometry generation is replaced, advance the retained FSMP
    // anchors on the old live Body surface. The next mapping build can then
    // reproject those current anatomical points onto the replacement Geometry.
    void RefreshFsmpAnchorsFromCurrentBody(const char* reason)
    {
        std::lock_guard lifecycleLock(g_trackingLifecycleMutex);
        auto bodyGuard = g_bodySnapshot.acquire();
        auto mappingGuard = g_fsmpMapping.acquire();
        const auto* body = bodyGuard.get();
        const auto* current = mappingGuard.get();
        if (!body || !current || current->trackingEpoch != body->trackingEpoch ||
            current->ownerFormId != body->ownerFormId) {
            return;
        }
        if (current->bodyGeneration != body->generation) {
            // A previous remap did not finish before another Body generation
            // change. Its prepared anchors describe an older surface and must
            // not be treated as current for this transition.
            if (current->anchorsRefreshedForRemap) {
                auto invalidated = std::make_unique<FsmpMappingSnapshot>(*current);
                invalidated->anchorsRefreshedForRemap = false;
                g_fsmpMapping.publish(std::move(invalidated));
                SKSE::log::warn(
                    "[HCBF] discarded stale prepared FSMP anchors before another Body remap mappingGeneration={} currentBodyGeneration={}",
                    current->bodyGeneration, body->generation);
            }
            return;
        }
        if (body->positions.empty() || body->triangles.empty())
            return;

        auto updated = std::make_unique<FsmpMappingSnapshot>(*current);
        std::size_t refreshed = 0;
        std::size_t invalid = 0;
        for (auto& vertex : updated->vertices) {
            if (vertex.triangle >= body->triangles.size() || !IsValidBarycentric(vertex.barycentric)) {
                ++invalid;
                continue;
            }
            const auto& triangle = body->triangles[vertex.triangle];
            if (triangle.a >= body->positions.size() || triangle.b >= body->positions.size() ||
                triangle.c >= body->positions.size()) {
                ++invalid;
                continue;
            }
            const auto& a = body->positions[triangle.a];
            const auto& b = body->positions[triangle.b];
            const auto& c = body->positions[triangle.c];
            const auto point = Add(Add(Multiply(a, vertex.barycentric.x),
                                       Multiply(b, vertex.barycentric.y)),
                                   Multiply(c, vertex.barycentric.z));
            if (!IsFiniteVec3(point)) {
                ++invalid;
                continue;
            }
            vertex.closestBodyPoint = point;
            ++refreshed;
        }

        if (refreshed == 0 || invalid != 0 || refreshed != updated->vertices.size()) {
            SKSE::log::warn(
                "[HCBF] could not fully refresh FSMP anchors before Body remap reason='{}' refreshed={} invalid={} total={}; previous anchors will not be marked reusable",
                reason ? reason : "unspecified", refreshed, invalid, updated->vertices.size());
            return;
        }
        updated->anchorsRefreshedForRemap = true;
        g_fsmpMapping.publish(std::move(updated));
        SKSE::log::info(
            "[HCBF] refreshed FSMP anchors from latest old Body positions reason='{}' refreshed={} invalid={} bodyGeneration={} revision={}",
            reason ? reason : "unspecified", refreshed, invalid, body->generation, body->revision);
        FlushLog();
    }

    // Drops every piece of tracked Body state so the next update performs a
    // fresh discovery. UI-task thread only.
    void ResetBodyTracking(const char* reason)
    {
        SKSE::log::info("[HCBF] resetting Body tracking: {}", reason);
        FlushLog();

        // Invalidate any FSMP capture or mapping worker that belongs to the
        // previous player-3D / save-game lifetime. The mutex makes reset and a
        // worker's final mapping publication mutually exclusive.
        {
            std::lock_guard lifecycleLock(g_trackingLifecycleMutex);
            g_bodyTrackingEpoch.fetch_add(1, std::memory_order_acq_rel);
            g_bodySnapshot.publish(nullptr);
            g_fsmpMapping.publish(nullptr);
            g_mappingFirstWritebackPending.store(false, std::memory_order_release);
            g_mappingPublishedAtNs.store(0, std::memory_order_release);
            g_bodySnapshotPublishedAtNs.store(0, std::memory_order_release);
        }
        {
            std::lock_guard baselineLock(g_fsmpBaselineMutex);
            g_fsmpBaseline.reset();
        }

        g_lastCaptureAttemptKey.store(0, std::memory_order_release);
        g_lastFinalCollisionBodyId.store(0, std::memory_order_release);
        g_lastFinalCollisionGeneration.store(0, std::memory_order_release);
        g_lastFinalCollisionRevision.store(0, std::memory_order_release);
        int readyFinalCollision = 2;
        g_finalCollisionCapture.state.compare_exchange_strong(
            readyFinalCollision, 0, std::memory_order_acq_rel, std::memory_order_acquire);
        g_lastInitialScanRequestTick.store(0, std::memory_order_relaxed);
        g_mappingBuildPending.store(false, std::memory_order_release);
        int readyCapture = 2;
        g_fsmpCaptureState.compare_exchange_strong(
            readyCapture, 0, std::memory_order_acq_rel, std::memory_order_acquire);

        SetSelectedBodyGeometry(nullptr);
        g_shapes.clear();
        g_snapshotBodySkin = nullptr;
        g_snapshotBodyGeometry = nullptr;
        g_snapshotBodyIsPreferred = false;
        g_initialPlayerScanComplete.store(false, std::memory_order_release);
        g_initialBodyBaselineConfirmed = false;
        g_initialBodyCandidateLogged = false;
        g_initialBodyCandidateFirstSeenNs = 0;
        g_notifyBodyUpdatedTimeoutWarned = false;
        g_initialBodyConfirmationPending.store(false, std::memory_order_release);
        g_fallbackConfirmHash = 0;
        g_fallbackStableSinceNs = 0;
        ResetBodyChangeProbe();
        ResetRebuildTargets();
    }

    // Searches the live tree under `root` for `target`. Walks downward only, so
    // it never dereferences a stale parent pointer of a detached node.
    bool TreeContains(RE::NiAVObject* root, const RE::NiAVObject* target)
    {
        std::vector<RE::NiAVObject*> stack{root};
        std::size_t visited = 0;
        while (!stack.empty() && visited++ < 100000) {
            auto* object = stack.back();
            stack.pop_back();
            if (!object)
                continue;
            if (object == target)
                return true;
            if (auto* node = object->AsNode()) {
                const auto& children = node->GetChildren();
                for (std::size_t i = 0; i < children.size(); ++i)
                    stack.push_back(children[i].get());
            }
        }
        return false;
    }

    // True while the selected geometry is still part of the player's current 3D
    // (same Get3D() the initial scan uses).
    bool IsSelectedBodyStillAttached()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* root = player ? player->Get3D() : nullptr;
        auto* geometry = g_selectedBodyGeometryRef.get();
        if (!root || !geometry)
            return false;
        return TreeContains(root, geometry);
    }

    // Returns true when the selected Body was still attached and its Skin /
    // partition identity was unchanged or was refreshed in place. False asks
    // the caller to perform the full tree scan (initial discovery or detach).
    bool RefreshSelectedBodyIfNeeded()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* root = player ? player->Get3D() : nullptr;
        auto* geometry = g_selectedBodyGeometryRef.get();
        if (!root || !geometry || !TreeContains(root, geometry))
            return false;

        auto* selectedGeometry = reinterpret_cast<RE::BSGeometry*>(geometry);
        auto skin = selectedGeometry->GetGeometryRuntimeData().skinInstance;
        if (!skin)
            return false;

        RE::NiPointer<RE::NiSkinPartition> currentPartition;
        {
            SkinLockGuard lock(*skin);
            currentPartition = skin->skinPartition;
        }
        if (!currentPartition)
            return false;

        const auto state = g_shapes.find(selectedGeometry);
        if (state == g_shapes.end())
            return false;

        const bool skinChanged = state->second.skin.get() != skin.get();
        const bool partitionChanged = state->second.partition.get() != currentPartition.get();
        if (!skinChanged && !partitionChanged)
            return true;

        std::unordered_set<RE::BSGeometry*> seen;
        InspectGeometry(selectedGeometry, seen, true, false);
        SKSE::log::info(
            "[HCBF] selected Body identity changed; refreshed without full player-tree scan skinChanged={} partitionChanged={} geometry={} skin={} partition={}",
            skinChanged, partitionChanged, static_cast<const void*>(selectedGeometry),
            static_cast<const void*>(skin.get()), static_cast<const void*>(currentPartition.get()));
        QueueFsmpIntegrationWork();
        return true;
    }

    void RunBodyUpdateTask(std::uint64_t taskEpoch)
    {
        if (taskEpoch != g_bodyTrackingEpoch.load(std::memory_order_acquire)) {
            g_bodyUpdateTaskQueued.store(false, std::memory_order_release);
            if (g_bodyUpdatePending.load(std::memory_order_acquire))
                QueueBodyUpdate();
            return;
        }
        g_bodyUpdatePending.store(false, std::memory_order_release);
        const auto requestCount = g_papyrusBodyUpdateRequests.load(std::memory_order_acquire);
        auto* selected = g_selectedBodyGeometry.load(std::memory_order_acquire);
        if (selected && !IsSelectedBodyStillAttached()) {
            SKSE::log::info("[HCBF] selected Body detached; rediscovering current live Body mesh and preserving FSMP anchors for remap");
            ScanPlayerMeshes(true, false);
            selected = g_selectedBodyGeometry.load(std::memory_order_acquire);
        }
        SKSE::log::info(
            "[HCBF] Body update task begin request={} selectedGeometry={} selectedSkin={}",
            requestCount, static_cast<const void*>(selected), static_cast<const void*>(g_snapshotBodySkin));
        FlushLog();
        if (selected) {
            // Once the initial Body has been located, subsequent notifications
            // refresh that Geometry directly; no full player-tree traversal.
            std::unordered_set<RE::BSGeometry*> seen;
            InspectGeometry(reinterpret_cast<RE::BSGeometry*>(selected), seen, true, false);
        } else {
            // One initial lookup is required to discover the target Body Geometry.
            ScanPlayerMeshes(true, false);
        }
        if (g_selectedBodyGeometry.load(std::memory_order_acquire))
            g_initialPlayerScanComplete.store(g_initialBodyBaselineConfirmed, std::memory_order_release);
        ConfirmInitialBodyBaselineIfRequested();
        {
            auto bodyGuard = g_bodySnapshot.acquire();
            auto mappingGuard = g_fsmpMapping.acquire();
            const auto* body = bodyGuard.get();
            const auto* mapping = mappingGuard.get();
            const bool mappingMatchesBody = body && mapping &&
                mapping->trackingEpoch == body->trackingEpoch &&
                mapping->bodyGeneration == body->generation &&
                mapping->ownerFormId == body->ownerFormId;
            SKSE::log::info(
                "[HCBF] Body update task state request={} selectedGeometry={} selectedSkin={} bodySnapshot={} bodyGeneration={} bodyVertices={} mapping={} mappingBodyId={} mappingBodyGeneration={} mappingVertices={} mappingMatchesBody={}",
                requestCount,
                static_cast<const void*>(g_selectedBodyGeometry.load(std::memory_order_acquire)),
                static_cast<const void*>(g_snapshotBodySkin),
                body != nullptr, body ? body->generation : 0,
                body ? body->positions.size() : 0,
                mapping != nullptr, mapping ? mapping->bodyId : 0,
                mapping ? mapping->bodyGeneration : 0,
                mapping ? mapping->vertices.size() : 0, mappingMatchesBody);
            FlushLog();
        }
        QueueFsmpIntegrationWork();
        g_bodyUpdateTaskQueued.store(false, std::memory_order_release);
        if (g_bodyUpdatePending.load(std::memory_order_acquire))
            QueueBodyUpdate();
    }

    void QueueBodyUpdate()
    {
        const auto* tasks = SKSE::GetTaskInterface();
        const auto taskEpoch = g_bodyTrackingEpoch.load(std::memory_order_acquire);
        if (!tasks || g_bodyUpdateTaskQueued.exchange(true, std::memory_order_acq_rel))
            return;
        tasks->AddUITask([taskEpoch] { RunBodyUpdateTask(taskEpoch); });
    }

    // Optional Papyrus native (kept for compatibility; HCBF detects Body changes by itself and
    // does not need it). Notification only: the UI task owns all game-object access.
    void NotifyBodyUpdated(RE::StaticFunctionTag*)
    {
        const auto request = g_papyrusBodyUpdateRequests.fetch_add(1, std::memory_order_relaxed) + 1;
        g_lastBodyNotifyNs.store(SteadyNowNs(), std::memory_order_release);
        g_initialBodyConfirmationPending.store(true, std::memory_order_release);
        g_bodyUpdatePending.store(true, std::memory_order_release);
        SKSE::log::info(
            "[HCBF] Papyrus NotifyBodyUpdated received request={} selectedGeometry={} taskQueued={}",
            request,
            static_cast<const void*>(g_selectedBodyGeometry.load(std::memory_order_acquire)),
            g_bodyUpdateTaskQueued.load(std::memory_order_acquire));
        FlushLog();
        QueueBodyUpdate();
    }

    bool RegisterPapyrusFunctions(RE::BSScript::IVirtualMachine* vm)
    {
        if (!vm)
            return false;
        vm->RegisterFunction("NotifyBodyUpdated", "HCBFNative", NotifyBodyUpdated);
        SKSE::log::info("[HCBF] Papyrus native registered: HCBFNative.NotifyBodyUpdated");
        return true;
    }

