// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: FSMP startup and deferred integration work.
// Included by main.cpp in the same private namespace as fsmp_runtime.inl.

    bool IsFsmpSender(const char* sender)
    {
        if (!sender) return false;
        std::string value(sender);
        std::transform(value.begin(), value.end(), value.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return value.find("hdtsmp64") != std::string::npos;
    }

    // Searches the loaded image of the DLL that implements `api`.
    bool FsmpImageContains(const hdt::PluginInterface* api, std::string_view needle)
    {
        const auto* vtable = *reinterpret_cast<const void* const*>(api);
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(vtable), &module) || !module)
            return false;
        const auto* base = reinterpret_cast<const char*>(module);
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        const auto* section = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (!(section->Characteristics & IMAGE_SCN_MEM_READ) ||
                (section->Characteristics & (IMAGE_SCN_MEM_DISCARDABLE | IMAGE_SCN_MEM_EXECUTE)))
                continue;
            const std::string_view data(base + section->VirtualAddress, section->Misc.VirtualSize);
            if (data.find(needle) != std::string_view::npos)
                return true;
        }
        return false;
    }

    // The version number alone cannot identify the pre-skinning API: official FSMP 4.2 also reports 2.2, but has
    // other functions in the vtable slots where the HCBF fork has addPreSkinningListener, and calling the wrong
    // one would crash. So the fork must be proven, never assumed: it is built from the hdtSMP64-HCBF repository,
    // whose name is part of the source paths compiled into the DLL. Everything unproven uses rebuild mode, which
    // only needs functions every FSMP 2.x build has, and works with the fork as well.
    bool HasPreSkinningApi(const hdt::PluginInterface* api, const hdt::PluginInterface::Version& version)
    {
        return version.major == 2 && (version.minor == 1 || version.minor == 2) &&
            FsmpImageContains(api, "hdtSMP64-HCBF") &&
            !FsmpImageContains(api, "IMeshClaimContext@hdt@@");  // a fork rebased on 4.2 needs a new version check
    }

    void HandleFsmpStartup(SKSE::MessagingInterface::Message* message)
    {
        if (!message || message->type != hdt::PluginInterface::MSG_STARTUP ||
            !IsFsmpSender(message->sender) || !message->data) {
            return;
        }
        auto* api = static_cast<hdt::PluginInterface*>(message->data);
        const auto& version = api->getVersionInfo().interfaceVersion;
        if (version.major != 2) {
            SKSE::log::warn("[HCBF] FSMP Plugin API {}.{}.{} is incompatible; deformation disabled",
                            version.major, version.minor, version.patch);
            return;
        }
        hdt::PluginInterface* expected = nullptr;
        if (g_fsmpInterface.compare_exchange_strong(expected, api, std::memory_order_acq_rel)) {
#ifndef HCBF_ANALYSIS_ONLY
            const bool preSkinningApi = HasPreSkinningApi(api, version);
            if (!preSkinningApi || g_runtimeOptions.forceRebuildMode) {
                if (!FsmpImageContains(api, "ResetPhysics")) {
                    SKSE::log::error("[HCBF] this FSMP build (Plugin API {}.{}.{}) has neither the pre-skinning API nor DynamicHDT.ResetPhysics; deformation disabled. Update FSMP.",
                                     version.major, version.minor, version.patch);
                    return;
                }
                StartRebuildMode(api, preSkinningApi);
                SKSE::log::info("[HCBF] connected to FSMP Plugin API {}.{}.{}; mode=rebuild ({}) rebuildDelayMs={}",
                                version.major, version.minor, version.patch,
                                preSkinningApi ? "forced by [FSMP] ForceRebuildMode=1" : "not an identified HCBF fork build of FSMP",
                                g_runtimeOptions.rebuildDelayMs);
                return;
            }
#endif
            api->addPreSkinningListener(&g_fsmpListener);
            if (version.minor >= 2) {
                if (g_runtimeOptions.diagnosticsEnabled) {
                    api->addPostSkinningListener(&g_fsmpPostSkinningListener);
                    SKSE::log::info("[HCBF] FSMP post-skinning collision-geometry diagnostics enabled through Plugin API {}.{}.{}",
                                    version.major, version.minor, version.patch);
                } else {
                    SKSE::log::info("[HCBF] diagnostics disabled; FSMP post-skinning listener not registered (zero FSMP diagnostic dispatch overhead)");
                }
            } else {
                SKSE::log::warn("[HCBF] FSMP Plugin API 2.2 is required for final collision geometry diagnostics; deformation remains enabled");
            }
            SKSE::log::info("[HCBF] connected to FSMP Plugin API {}.{}.{}; mode=pre-skinning (HCBF fork of FSMP)",
                            version.major, version.minor, version.patch);
        }
    }

    void ProcessFinalCollisionCapture()
    {
        int expectedState = 2;
        if (!g_finalCollisionCapture.state.compare_exchange_strong(
                expectedState, 3, std::memory_order_acq_rel, std::memory_order_acquire))
            return;

        auto& capture = g_finalCollisionCapture;
        if (capture.trackingEpoch != g_bodyTrackingEpoch.load(std::memory_order_acquire)) {
            capture.state.store(0, std::memory_order_release);
            return;
        }
        try {
            std::vector<float> errors;
            errors.reserve(capture.vertexCount);
            double sum = 0.0;
            float maximum = 0.0f;
            std::uint64_t over001 = 0, over01 = 0, over1 = 0;
            for (std::size_t i = 0; i < capture.vertexCount; ++i) {
                const float error = g_finalCollisionVertices[i].error;
                errors.push_back(error);
                sum += error;
                maximum = std::max(maximum, error);
                over001 += error > 0.01f;
                over01 += error > 0.1f;
                over1 += error > 1.0f;
            }
            std::sort(errors.begin(), errors.end());
            const auto percentile = [&](double q) {
                if (errors.empty()) return 0.0f;
                const auto index = static_cast<std::size_t>(std::ceil(q * errors.size())) - 1;
                return errors[std::min(index, errors.size() - 1)];
            };
            const float mean = errors.empty() ? 0.0f : static_cast<float>(sum / errors.size());
            const float median = percentile(0.50);
            const float p95 = percentile(0.95);

            const auto directory = SKSE::log::log_directory();
            if (directory) {
                const auto captureTick = GetTickCount64();
                const std::string prefix = "HCBF_FSMP_collision_" +
                    std::string(capture.bodyName.data()) + "_id" + std::to_string(capture.bodyId) +
                    "_g" + std::to_string(capture.bodyGeneration) +
                    "_r" + std::to_string(capture.bodyRevision) +
                    "_s" + std::to_string(capture.sequence) + "_t" + std::to_string(captureTick);
                const auto vertexFile = *directory / (prefix + "_vertices.csv");
                const auto pointFile = *directory / (prefix + "_points.csv");
                const auto triangleFile = *directory / (prefix + "_triangles.csv");

                {
                    std::ofstream out(vertexFile, std::ios::out | std::ios::trunc);
                    if (out) {
                        out << "index,expected_skin_x,expected_skin_y,expected_skin_z,expected_collision_x,expected_collision_y,expected_collision_z,actual_collision_x,actual_collision_y,actual_collision_z,error\n";
                        out << std::setprecision(9);
                        for (std::size_t i = 0; i < capture.vertexCount; ++i) {
                            const auto& v = g_finalCollisionVertices[i];
                            out << i << ',' << v.expectedSkin.x << ',' << v.expectedSkin.y << ',' << v.expectedSkin.z << ','
                                << v.expectedCollision.x << ',' << v.expectedCollision.y << ',' << v.expectedCollision.z << ','
                                << v.actualCollision.x << ',' << v.actualCollision.y << ',' << v.actualCollision.z << ','
                                << v.error << '\n';
                        }
                    }
                }
                {
                    std::ofstream out(pointFile, std::ios::out | std::ios::trunc);
                    if (out) {
                        out << "collider_index,vertex_index,flexible,effective_radius,aabb_min_x,aabb_min_y,aabb_min_z,aabb_max_x,aabb_max_y,aabb_max_z\n";
                        out << std::setprecision(9);
                        for (std::size_t i = 0; i < capture.pointColliderCount; ++i) {
                            const auto& v = g_finalPointColliders[i].info;
                            out << i << ',' << v.vertexIndex << ',' << v.flexible << ',' << v.effectiveRadius << ','
                                << v.aabbMin[0] << ',' << v.aabbMin[1] << ',' << v.aabbMin[2] << ','
                                << v.aabbMax[0] << ',' << v.aabbMax[1] << ',' << v.aabbMax[2] << '\n';
                        }
                    }
                }
                {
                    std::ofstream out(triangleFile, std::ios::out | std::ios::trunc);
                    if (out) {
                        out << "collider_index,vertex_a,vertex_b,vertex_c,flexible,effective_margin,effective_penetration,aabb_min_x,aabb_min_y,aabb_min_z,aabb_max_x,aabb_max_y,aabb_max_z\n";
                        out << std::setprecision(9);
                        for (std::size_t i = 0; i < capture.triangleColliderCount; ++i) {
                            const auto& v = g_finalTriangleColliders[i].info;
                            out << i << ',' << v.vertexIndices[0] << ',' << v.vertexIndices[1] << ',' << v.vertexIndices[2] << ','
                                << v.flexible << ',' << v.effectiveMargin << ',' << v.effectivePenetration << ','
                                << v.aabbMin[0] << ',' << v.aabbMin[1] << ',' << v.aabbMin[2] << ','
                                << v.aabbMax[0] << ',' << v.aabbMax[1] << ',' << v.aabbMax[2] << '\n';
                        }
                    }
                }
                SKSE::log::info("[HCBF][FINAL] exported collision geometry bodyId={} ownerFormId={:08X} generation={} revision={} epoch={} sequence={} name='{}' vertices={} pointColliders={} triangleColliders={} vertexError mean={:.7f} median={:.7f} p95={:.7f} max={:.7f} over0.01={} over0.1={} over1={} usesBoneSphereBroadphase={} triangleShape={} captureTick={} files='{}'|'{}'|'{}'",
                    capture.bodyId, capture.ownerFormId, capture.bodyGeneration, capture.bodyRevision,
                    capture.trackingEpoch, capture.sequence, capture.bodyName.data(),
                    capture.vertexCount, capture.pointColliderCount, capture.triangleColliderCount,
                    mean, median, p95, maximum, over001, over01, over1,
                    capture.usesBoneSphereBroadphase, capture.usesTriangleShape, captureTick,
                    vertexFile.string(), pointFile.string(), triangleFile.string());
                FlushLog();
            }
        } catch (const std::exception& e) {
            SKSE::log::error("[HCBF][FINAL] collision geometry export failed: {}", e.what());
        } catch (...) {
            SKSE::log::error("[HCBF][FINAL] collision geometry export failed with unknown exception");
        }
        capture.state.store(0, std::memory_order_release);
    }

    void ProcessFsmpIntegrationWork()
    {
        ProcessFinalCollisionCapture();
        ProcessFsmpEventDiagnostics();
#ifdef HCBF_ANALYSIS_ONLY
        ProcessFsmpAnalysisRecords();
#else
        int expectedVerificationState = 2;
        if (g_writebackVerificationState.compare_exchange_strong(
                expectedVerificationState, 3, std::memory_order_acq_rel)) {
            const auto& stats = g_writebackVerificationStats;
            SKSE::log::info(
                "[HCBF] FSMP position writeback verification (first mapped pass): writes={} finiteReadbacks={} meanError={:.9f} rmsError={:.9f} maxError={:.9f} over1e-5={}",
                stats.writes, stats.finiteReadbacks, stats.meanError, stats.rmsError,
                stats.maxError, stats.mismatches);
            SKSE::log::info(
                "[HCBF] writeback verification scope: compares setSkinPosition input with immediate getSkinPosition readback before FSMP bone skinning; it does not measure final Bullet collision vertices");
        }

        int expectedInvalidLogState = 1;
        if (g_invalidDeformationDataLogState.compare_exchange_strong(
                expectedInvalidLogState, 2, std::memory_order_acq_rel)) {
            SKSE::log::warn(
                "[HCBF] invalid FSMP deformation data encountered; affected vertices were restored to baseline");
        }

#endif

        // Consume the fixed-buffer capture on a normal SKSE task, never in the
        // FSMP physics callback. Analysis-only mode continues through mapping
        // creation/publication but its callback never invokes setSkinPosition.
        int expectedCaptureState = 2;
        if (g_fsmpCaptureState.compare_exchange_strong(
                expectedCaptureState, 3, std::memory_order_acquire)) {
            const auto captureEpoch = g_captureTrackingEpoch;
            const auto currentEpoch = g_bodyTrackingEpoch.load(std::memory_order_acquire);
            if (captureEpoch == currentEpoch) {
                auto capture = std::make_shared<FsmpBaselineCapture>();
                capture->bodyId = g_captureBodyId;
                capture->captureKey = g_captureKey;
                capture->trackingEpoch = captureEpoch;
                capture->ownerFormId = g_captureOwnerFormId;
                capture->usesBoundingSphere = g_captureUsesBoundingSphere;
                capture->bodyName = g_captureBodyName.data();
                capture->positions.assign(g_fsmpCaptureBuffer.begin(),
                                           g_fsmpCaptureBuffer.begin() + g_captureVertexCount);
                {
                    std::lock_guard baselineLock(g_fsmpBaselineMutex);
                    // Recheck while holding the same lock used by reset. This
                    // prevents an old capture from being installed after reset.
                    if (captureEpoch == g_bodyTrackingEpoch.load(std::memory_order_acquire))
                        g_fsmpBaseline = capture;
                }
                if (captureEpoch == g_bodyTrackingEpoch.load(std::memory_order_acquire)) {
                    SKSE::log::info("[HCBF] captured FSMP body baseline bodyId={} name='{}' vertices={} ownerFormId={:08X} usesBoundingSphere={}",
                                    g_captureBodyId, g_captureBodyName.data(), g_captureVertexCount,
                                    g_captureOwnerFormId, g_captureUsesBoundingSphere);
                } else {
                    g_lastCaptureAttemptKey.store(0, std::memory_order_release);
                }
            } else {
                // This capture began before a save/load or Body reset.
                g_lastCaptureAttemptKey.store(0, std::memory_order_release);
            }
            g_fsmpCaptureState.store(0, std::memory_order_release);
        }

        std::shared_ptr<const FsmpBaselineCapture> fsmp;
        {
            std::lock_guard baselineLock(g_fsmpBaselineMutex);
            fsmp = g_fsmpBaseline;
        }
        if (!fsmp || fsmp->trackingEpoch != g_bodyTrackingEpoch.load(std::memory_order_acquire)) {
            g_mappingBuildPending.store(false, std::memory_order_release);
            return;
        }

        auto bodyGuard = g_bodySnapshot.acquire();
        const auto* body = bodyGuard.get();
        if (!body || body->trackingEpoch != fsmp->trackingEpoch ||
            fsmp->ownerFormId != body->ownerFormId) {
            g_mappingBuildPending.store(false, std::memory_order_release);
            return;
        }

        auto currentGuard = g_fsmpMapping.acquire();
        const auto* current = currentGuard.get();
        if (current && current->bodyId == fsmp->bodyId && current->captureKey == fsmp->captureKey &&
            current->trackingEpoch == fsmp->trackingEpoch &&
            current->ownerFormId == fsmp->ownerFormId && current->bodyGeneration == body->generation &&
            current->baselinePositions.size() == fsmp->positions.size()) {
            // Up to date: clear any stale request so the re-queue loop in
            // QueueFsmpIntegrationWork cannot spin forever.
            g_mappingBuildPending.store(false, std::memory_order_release);
            return;
        }

        // The exact closest-triangle search is expensive. Run it on a one-shot
        // background thread instead of keeping a permanently polling worker alive.
        if (g_mappingBuildInProgress.exchange(true, std::memory_order_acq_rel)) {
            g_mappingBuildPending.store(true, std::memory_order_release);
            return;
        }
        g_mappingBuildPending.store(false, std::memory_order_release);
        const auto buildTrackingEpoch = fsmp->trackingEpoch;
        auto previousMappingGuard = g_fsmpMapping.acquire();
        const auto mappingWorkerQueuedAtNs = SteadyNowNs();

        try {
            std::thread([fsmp = std::move(fsmp), bodyGuard = std::move(bodyGuard),
                         previousMappingGuard = std::move(previousMappingGuard),
                         buildTrackingEpoch, mappingWorkerQueuedAtNs]() mutable {
                try {
                    const auto mappingWorkerStartedAtNs = SteadyNowNs();
                    const auto* bodySnapshot = bodyGuard.get();
                    if (bodySnapshot) {
                        auto mapping = std::make_unique<FsmpMappingSnapshot>();
                        const auto* previousMapping = previousMappingGuard.get();
                        if (BuildFsmpMapping(*fsmp, *bodySnapshot, previousMapping, *mapping)) {
                            std::lock_guard lifecycleLock(g_trackingLifecycleMutex);
                            if (buildTrackingEpoch == g_bodyTrackingEpoch.load(std::memory_order_acquire)) {
                                auto latestGuard = g_bodySnapshot.acquire();
                                const auto* latest = latestGuard.get();
                                if (latest && latest->trackingEpoch == buildTrackingEpoch &&
                                    latest->generation == bodySnapshot->generation &&
                                    latest->ownerFormId == bodySnapshot->ownerFormId) {
                                    const auto mappingPublishedAtNs = SteadyNowNs();
                                    g_mappingPublishedAtNs.store(mappingPublishedAtNs, std::memory_order_release);
                                    g_mappingFirstWritebackPending.store(true, std::memory_order_release);
                                    g_fsmpMapping.publish(std::move(mapping));
                                    if (g_runtimeOptions.diagnosticsEnabled) {
                                        // generation-change -> publish time is not logged: the generation
                                        // timestamp is set when the body appears, which can be long before
                                        // FSMP produces its first capture (loading screen / menus), so it
                                        // measured waiting, not processing.
                                        const auto bodySnapshotPublishedAtNs = g_bodySnapshotPublishedAtNs.load(std::memory_order_acquire);
                                        SKSE::log::info(
                                            "[HCBF][TIMING] mapping-published bodyId={} generation={} workerQueueMs={:.3f} workerToPublishMs={:.3f} bodySnapshotToPublishMs={:.3f}",
                                            fsmp->bodyId, bodySnapshot->generation,
                                            (mappingWorkerStartedAtNs - mappingWorkerQueuedAtNs) / 1.0e6,
                                            (mappingPublishedAtNs - mappingWorkerStartedAtNs) / 1.0e6,
                                            bodySnapshotPublishedAtNs > 0 ? (mappingPublishedAtNs - bodySnapshotPublishedAtNs) / 1.0e6 : -1.0);
                                    }
                                } else {
                                    g_mappingBuildPending.store(true, std::memory_order_release);
                                }
                            }
                        } else {
                            SKSE::log::warn("[HCBF] unable to build FSMP-to-Body mapping bodyId={} bodyVertices={} triangles={} fsmpVertices={}",
                                            fsmp->bodyId, bodySnapshot->positions.size(),
                                            bodySnapshot->triangles.size(), fsmp->positions.size());
                        }
                    }
                } catch (const std::exception& e) {
                    SKSE::log::error("[HCBF] FSMP mapping worker failed: {}", e.what());
                } catch (...) {
                    SKSE::log::error("[HCBF] FSMP mapping worker failed with an unknown exception");
                }
                g_mappingBuildInProgress.store(false, std::memory_order_release);
                if (g_mappingBuildPending.load(std::memory_order_acquire))
                    QueueFsmpIntegrationWork();
            }).detach();
        } catch (const std::exception& e) {
            // Thread creation failed: do not leave the build flag stuck.
            g_mappingBuildInProgress.store(false, std::memory_order_release);
            SKSE::log::error("[HCBF] unable to start FSMP mapping worker: {}", e.what());
            if (g_mappingBuildPending.load(std::memory_order_acquire))
                QueueFsmpIntegrationWork();
        }
    }

    void QueueFsmpIntegrationWork()
    {
        const auto* tasks = SKSE::GetTaskInterface();
        if (!tasks || g_fsmpWorkTaskQueued.exchange(true, std::memory_order_acq_rel))
            return;
        tasks->AddTask([] {
            ProcessFsmpIntegrationWork();
            g_fsmpWorkTaskQueued.store(false, std::memory_order_release);
            if (g_fsmpCaptureState.load(std::memory_order_acquire) == 2 ||
                g_finalCollisionCapture.state.load(std::memory_order_acquire) == 2 ||
                (g_mappingBuildPending.load(std::memory_order_acquire) &&
                 !g_mappingBuildInProgress.load(std::memory_order_acquire)))
                QueueFsmpIntegrationWork();
        });
    }

    void CALLBACK FsmpCaptureReadyWorkCallback(PTP_CALLBACK_INSTANCE, void*, PTP_WORK)
    {
        // Release the bridge before queueing the SKSE task. The task may finish
        // very quickly; clearing afterward could suppress a new capture-ready
        // notification that arrives after its post-run ready-state check.
        // QueueFsmpIntegrationWork independently coalesces duplicate SKSE tasks
        // and rechecks the capture state after each run.
        g_fsmpCaptureReadyWorkQueued.store(false, std::memory_order_release);
        QueueFsmpIntegrationWork();
    }

    void NotifyFsmpCaptureReady() noexcept
    {
        auto* work = g_fsmpCaptureReadyWork;
        if (!work || g_fsmpCaptureReadyWorkQueued.exchange(true, std::memory_order_acq_rel))
            return;
        SubmitThreadpoolWork(work);
    }

    void CALLBACK InitialPlayerScanWorkCallback(PTP_CALLBACK_INSTANCE, void*, PTP_WORK)
    {
        QueueInitialPlayerScanTask();
        g_initialPlayerScanWorkQueued.store(false, std::memory_order_release);
    }

    void NotifyInitialPlayerScanNeeded() noexcept
    {
        // FSMP may dispatch events before the player 3D tree is ready. Coalesce
        // notifications while the deferred UI scan is queued; a later event
        // retries if the previous attempt found no loaded player Body.
        auto* work = g_initialPlayerScanWork;
        if (!work)
            return;
        // Rate-limit lifecycle checks: before initial confirmation this avoids
        // repeated discovery walks; afterward it bounds the lightweight selected
        // Geometry attachment/identity check to at most once per 250 ms once confirmed (1 s before).
        const ULONGLONG now = GetTickCount64();
        const ULONGLONG last = g_lastInitialScanRequestTick.load(std::memory_order_relaxed);
        // The diagnostic body-change probe may ask for a shorter spacing (never longer).
        ULONGLONG spacing = g_initialPlayerScanComplete.load(std::memory_order_acquire)
            ? kConfirmedScanIntervalMs : kInitialScanRetryIntervalMs;
        if (g_runtimeOptions.diagnosticsEnabled && g_runtimeOptions.bodyChangeProbeIntervalMs != 0)
            spacing = std::min<ULONGLONG>(spacing, g_runtimeOptions.bodyChangeProbeIntervalMs);
        if (last != 0 && now - last < spacing)
            return;
        if (g_initialPlayerScanWorkQueued.exchange(true, std::memory_order_acq_rel))
            return;
        g_lastInitialScanRequestTick.store(now, std::memory_order_relaxed);
        SubmitThreadpoolWork(work);
    }

