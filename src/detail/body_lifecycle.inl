// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.

    void ConfirmInitialBodyBaselineIfRequested();
    bool RefreshSelectedBodyIfNeeded();

    // Fallback of ConfirmWithoutNotify when no validated rest baseline exists (UI-task thread only):
    // the live Body must stay unchanged this long before it is accepted as the baseline.
    constexpr std::int64_t kFallbackStableNs = 3'000'000'000;

    // [BodyChange] ConfirmWithoutNotify=1 (default): the unmorphed rest baseline does not
    // depend on when the morph owner finished, so the initial Body can be confirmed without
    // waiting for HCBFNative.NotifyBodyUpdated. With a validated rest shape this happens at once.
    // Without one (the baseline would be the live surface), the Body is confirmed only after its
    // vertices stayed unchanged for kFallbackStableNs, so a transient early mesh is not adopted.
    void MaybeAutoConfirmInitialBody()
    {
        if ((!g_runtimeOptions.confirmWithoutNotify && IsPlayerTrack()) || Track().initialBodyBaselineConfirmed ||
            Track().initialBodyConfirmationPending.load(std::memory_order_acquire) || !Track().snapshotBodyGeometry)
            return;
        const auto it = Track().shapes.find(Track().snapshotBodyGeometry);
        if (it == Track().shapes.end())
            return;
        if (!it->second.baselineIsRest) {
            if (it->second.vertices.empty())
                return;
            const auto hash = HashPositions(it->second.vertices);
            const auto nowNs = SteadyNowNs();
            if (Track().fallbackStableSinceNs == 0 || hash != Track().fallbackConfirmHash) {
                Track().fallbackConfirmHash = hash;
                Track().fallbackStableSinceNs = nowNs;
                return;
            }
            if (nowNs - Track().fallbackStableSinceNs < kFallbackStableNs)
                return;
            SKSE::log::warn("[HCBF] ConfirmWithoutNotify: no validated rest baseline; confirming the live Body after it stayed unchanged for {} s (its current surface becomes the baseline)",
                            kFallbackStableNs / 1000000000LL);
            Track().initialBodyConfirmationPending.store(true, std::memory_order_release);
            return;
        }
        SKSE::log::info("[HCBF] ConfirmWithoutNotify: confirming the initial Body from its validated rest baseline (no NotifyBodyUpdated required)");
        Track().initialBodyConfirmationPending.store(true, std::memory_order_release);
    }

    void UpdateFollowers();  // followers.inl

    // One check of the current actor: notices Body and hair changes and starts the work they need.
    void UpdateTrackedActor()
    {
        auto* player = CurrentActor();
        if (player && player->Get3D()) {
            // After initial confirmation, avoid copying every skinned mesh
            // on each throttled FSMP event. A cheap selected-Geometry
            // attachment/identity check handles the common case; a full
            // tree scan is reserved for detach/replacement recovery.
            if (Track().initialPlayerScanComplete.load(std::memory_order_acquire) &&
                RefreshSelectedBodyIfNeeded()) {
                UpdateRebuildTargets();
                ProbeSelectedBodyChange();  // diagnostic, log-only
                UpdateStatus(player);
                return;
            }

            ScanPlayerMeshes(true, false);
            if (Track().selectedBodyGeometry.load(std::memory_order_acquire)) {
                Track().initialPlayerScanComplete.store(Track().initialBodyBaselineConfirmed, std::memory_order_release);
                if (!Track().initialBodyCandidateLogged) {
                    Track().initialBodyCandidateLogged = true;
                    SKSE::log::info("[HCBF] initial player Body candidate discovered from FSMP event; ownerFormId={:08X} provisional={}",
                                    player->GetFormID(), !Track().initialBodyBaselineConfirmed);
                }
                MaybeAutoConfirmInitialBody();
                ConfirmInitialBodyBaselineIfRequested();
                if (!Track().initialBodyBaselineConfirmed) {
                    const auto nowNs = SteadyNowNs();
                    if (Track().initialBodyCandidateFirstSeenNs == 0) {
                        Track().initialBodyCandidateFirstSeenNs = nowNs;
                    } else if (!Track().notifyBodyUpdatedTimeoutWarned &&
                               nowNs - Track().initialBodyCandidateFirstSeenNs > kNotifyBodyUpdatedTimeoutNs) {
                        Track().notifyBodyUpdatedTimeoutWarned = true;
                        SKSE::log::warn(
                            "[HCBF] the initial Body is still unconfirmed {} s after the first Body candidate (confirmWithoutNotify={}); Body tracking stays provisional and no hair collision writeback happens yet. {}",
                            (nowNs - Track().initialBodyCandidateFirstSeenNs) / 1000000000LL,
                            g_runtimeOptions.confirmWithoutNotify,
                            g_runtimeOptions.confirmWithoutNotify
                                ? "No validated rest baseline was found and the live Body keeps changing; it is confirmed automatically once it stays unchanged for 3 s."
                                : "[BodyChange] ConfirmWithoutNotify=0 waits for HCBFNative.NotifyBodyUpdated; call it from the body MOD or set ConfirmWithoutNotify=1.");
                        FlushLog();
                    }
                }
                UpdateRebuildTargets();
            } else {
                Track().initialPlayerScanComplete.store(false, std::memory_order_release);
            }
            UpdateStatus(player);
        }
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
            UpdateTrackedActor();
            UpdateFollowers();
            LogRebuildFrameTime();
            g_initialPlayerScanTaskQueued.store(false, std::memory_order_release);
        });
    }

    void QueueBodyUpdate();

    // Promote the first discovered Body candidate to the formal baseline only
    // after the morph owner has reported that its update is complete. Called
    // exclusively from UI tasks, after the selected Geometry has been sampled.
    void ConfirmInitialBodyBaselineIfRequested()
    {
        if (Track().initialBodyBaselineConfirmed) {
            Track().initialBodyConfirmationPending.store(false, std::memory_order_release);
            return;
        }
        if (!Track().initialBodyConfirmationPending.load(std::memory_order_acquire) ||
            !Track().snapshotBodyGeometry) {
            return;
        }

        auto it = Track().shapes.find(Track().snapshotBodyGeometry);
        if (it == Track().shapes.end() || it->second.baselineVertices.empty() ||
            it->second.vertices.empty() || it->second.triangles.empty() ||
            it->second.baselineVertices.size() != it->second.vertices.size()) {
            SKSE::log::warn("[HCBF] initial Body confirmation deferred: selected live Body candidate is not ready");
            return;
        }

        auto& state = it->second;
        // Confirm availability only. Do not rebase to the current morphed shape:
        // the first-seen or transferred rest surface must remain the reference so
        // the initial morph displacement is not discarded.
        Track().initialBodyBaselineConfirmed = true;
        Track().initialBodyCandidateLogged = true;
        Track().initialBodyConfirmationPending.store(false, std::memory_order_release);
        Track().initialPlayerScanComplete.store(true, std::memory_order_release);
        Track().bodySnapshot.publish(nullptr);
        PublishBodySnapshot(state);

        SKSE::log::info(
            "[HCBF] initial Body tracking confirmed shape='{}' generation={} vertices={} triangles={} baselinePreserved=true",
            state.shapeName, state.bodyGeneration, state.baselineVertices.size(), state.triangles.size());
        FlushLog();
    }


    // Forgets the current actor and puts its original meshes back, so the next update performs a fresh discovery.
    void ResetCurrentTrack()
    {
        Track().bodySnapshot.publish(nullptr);
        Track().bodySnapshotPublishedAtNs.store(0, std::memory_order_release);
        SetSelectedBodyGeometry(nullptr);
        Track().shapes.clear();
        Track().snapshotBodySkin = nullptr;
        Track().snapshotBodyGeometry = nullptr;
        Track().snapshotBodyIsPreferred = false;
        Track().initialPlayerScanComplete.store(false, std::memory_order_release);
        Track().initialBodyBaselineConfirmed = false;
        Track().initialBodyCandidateLogged = false;
        Track().initialBodyCandidateFirstSeenNs = 0;
        Track().notifyBodyUpdatedTimeoutWarned = false;
        Track().initialBodyConfirmationPending.store(false, std::memory_order_release);
        Track().fallbackConfirmHash = 0;
        Track().fallbackStableSinceNs = 0;
        ResetBodyChangeProbe();
        ResetRebuildTargets();
        Track().lastScanNs = 0;
        Track().emptyScans = 0;
        Track().rebuildWaitingSinceNs.store(0, std::memory_order_release);
        {
            std::lock_guard lock(Track().rebuildCheckMutex);
            Track().objectsBeforeRebuild.clear();
            Track().rebuildRanNs = 0;
        }
        Track().fullResetPending = false;
        Track().hairDetections.clear();  // a running distance test drops its result, see DetectHairCollisions
        Track().statusCandidate.clear();
        Track().statusLogged.clear();
        Track().statusSinceNs = 0;
    }

    // Drops every piece of tracked state of every actor. UI-task thread only.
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
        }
        g_lastInitialScanRequestTick.store(0, std::memory_order_relaxed);

        ResetCurrentTrack();
        for (const auto& track : g_followerTracks) {
            TrackScope scope(track);
            ResetCurrentTrack();
        }
        g_followerTracks.clear();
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
                for (std::size_t i = 0; i < ChildSlots(children); ++i)
                    stack.push_back(children[i].get());
            }
        }
        return false;
    }

    // True while the selected geometry is still part of the player's current 3D
    // (same Get3D() the initial scan uses).
    bool IsSelectedBodyStillAttached()
    {
        auto* player = CurrentActor();
        auto* root = player ? player->Get3D() : nullptr;
        auto* geometry = Track().selectedBodyGeometryRef.get();
        if (!root || !geometry)
            return false;
        return TreeContains(root, geometry);
    }

    // Returns true when the selected Body was still attached and its Skin /
    // partition identity was unchanged or was refreshed in place. False asks
    // the caller to perform the full tree scan (initial discovery or detach).
    bool RefreshSelectedBodyIfNeeded()
    {
        auto* player = CurrentActor();
        auto* root = player ? player->Get3D() : nullptr;
        auto* geometry = Track().selectedBodyGeometryRef.get();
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

        const auto state = Track().shapes.find(selectedGeometry);
        if (state == Track().shapes.end())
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
        auto* selected = Track().selectedBodyGeometry.load(std::memory_order_acquire);
        if (selected && !IsSelectedBodyStillAttached()) {
            SKSE::log::info("[HCBF] selected Body detached; rediscovering current live Body mesh and preserving FSMP anchors for remap");
            ScanPlayerMeshes(true, false);
            selected = Track().selectedBodyGeometry.load(std::memory_order_acquire);
        }
        SKSE::log::info(
            "[HCBF] Body update task begin request={} selectedGeometry={} selectedSkin={}",
            requestCount, static_cast<const void*>(selected), static_cast<const void*>(Track().snapshotBodySkin));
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
        if (Track().selectedBodyGeometry.load(std::memory_order_acquire))
            Track().initialPlayerScanComplete.store(Track().initialBodyBaselineConfirmed, std::memory_order_release);
        ConfirmInitialBodyBaselineIfRequested();
        {
            auto bodyGuard = Track().bodySnapshot.acquire();
            const auto* body = bodyGuard.get();
            SKSE::log::info(
                "[HCBF] Body update task state request={} selectedGeometry={} selectedSkin={} bodySnapshot={} bodyGeneration={} bodyVertices={}",
                requestCount,
                static_cast<const void*>(Track().selectedBodyGeometry.load(std::memory_order_acquire)),
                static_cast<const void*>(Track().snapshotBodySkin),
                body != nullptr, body ? body->generation : 0, body ? body->positions.size() : 0);
            FlushLog();
        }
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
        Track().initialBodyConfirmationPending.store(true, std::memory_order_release);
        g_bodyUpdatePending.store(true, std::memory_order_release);
        SKSE::log::info(
            "[HCBF] Papyrus NotifyBodyUpdated received request={} selectedGeometry={} taskQueued={}",
            request,
            static_cast<const void*>(Track().selectedBodyGeometry.load(std::memory_order_acquire)),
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

