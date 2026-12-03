// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.

    enum class FsmpEventDiagnosticStage : int {
        observed = 0,
        playerOwnerNotReady = 1,
        ownerFormMismatch = 2,
        nameNotInExactTargetList = 3,
        writebackDisabledForTarget = 4,
        missingPositionCallback = 5,
        passedTargetGate = 6,
        mappedWriteback = 7,
        captureAlreadyAttempted = 8,
        zeroVertices = 9,
        vertexCountOverLimit = 10,
        captureBufferBusy = 11,
        baselineCaptured = 12,
    };

    FsmpEventDiagnosticRecord* RecordFsmpEventDiagnostic(
        const hdt::PreSkinningEvent& event, std::uint32_t playerFormId) noexcept
    {
        // Full inventory mode: record every FSMP pre-skinning event regardless
        // of owner or body name. This is passive fixed-size instrumentation only.
        if (!g_runtimeOptions.diagnosticsEnabled)
            return nullptr;

        std::array<char, 128> name{};
        if (event.bodyName) {
            std::size_t length = 0;
            while (length + 1 < name.size() && event.bodyName[length]) {
                name[length] = event.bodyName[length];
                ++length;
            }
        }

        for (auto& record : g_fsmpEventDiagnostics) {
            const int state = record.state.load(std::memory_order_acquire);
            if (state != 2)
                continue;
            if (record.bodyId == event.bodyId && record.ownerFormId == event.ownerFormId &&
                record.vertexCount == event.vertexCount && record.bodyName == name) {
                record.eventCount.fetch_add(1, std::memory_order_relaxed);
                return &record;
            }
        }

        for (auto& record : g_fsmpEventDiagnostics) {
            int expected = 0;
            if (!record.state.compare_exchange_strong(
                    expected, 1, std::memory_order_acq_rel, std::memory_order_relaxed))
                continue;
            record.bodyId = event.bodyId;
            record.ownerFormId = event.ownerFormId;
            record.playerFormIdAtObservation = playerFormId;
            record.vertexCount = event.vertexCount;
            record.usesBoundingSphere = event.usesBoundingSphere;
            record.exactSupportedTarget = IsSupportedFsmpBody(event.bodyName);
            record.writebackEnabled = IsWritebackTargetFsmpBody(event.bodyName);
            record.hasGetSkinPosition = event.getSkinPosition != nullptr;
            record.hasSetSkinPosition = event.setSkinPosition != nullptr;
            record.bodyName = name;
            record.eventCount.store(1, std::memory_order_relaxed);
            record.stage.store(static_cast<int>(FsmpEventDiagnosticStage::observed),
                               std::memory_order_relaxed);
            record.lastLoggedStage.store(-1, std::memory_order_relaxed);
            record.state.store(2, std::memory_order_release);
            return &record;
        }
        g_fsmpEventDiagnosticOverflow.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }

    void SetFsmpEventDiagnosticStage(FsmpEventDiagnosticRecord* record,
                                     FsmpEventDiagnosticStage stage) noexcept
    {
        if (!record)
            return;
        const int next = static_cast<int>(stage);
        const int previous = record->stage.exchange(next, std::memory_order_acq_rel);
        if (previous != next)
            NotifyFsmpCaptureReady();
    }

    void SetFsmpEventDiagnosticStageIfObserved(FsmpEventDiagnosticRecord* record,
                                               FsmpEventDiagnosticStage stage) noexcept
    {
        if (!record)
            return;
        int expected = static_cast<int>(FsmpEventDiagnosticStage::observed);
        if (record->stage.compare_exchange_strong(
                expected, static_cast<int>(stage), std::memory_order_acq_rel,
                std::memory_order_relaxed))
            NotifyFsmpCaptureReady();
    }

    const char* FsmpEventDiagnosticStageName(int stage) noexcept
    {
        switch (static_cast<FsmpEventDiagnosticStage>(stage)) {
        case FsmpEventDiagnosticStage::observed: return "observed";
        case FsmpEventDiagnosticStage::playerOwnerNotReady: return "player-owner-not-ready";
        case FsmpEventDiagnosticStage::ownerFormMismatch: return "owner-form-mismatch";
        case FsmpEventDiagnosticStage::nameNotInExactTargetList: return "name-not-in-exact-target-list";
        case FsmpEventDiagnosticStage::writebackDisabledForTarget: return "writeback-disabled-for-target";
        case FsmpEventDiagnosticStage::missingPositionCallback: return "missing-position-callback";
        case FsmpEventDiagnosticStage::passedTargetGate: return "passed-target-gate";
        case FsmpEventDiagnosticStage::mappedWriteback: return "mapped-writeback";
        case FsmpEventDiagnosticStage::captureAlreadyAttempted: return "capture-already-attempted";
        case FsmpEventDiagnosticStage::zeroVertices: return "zero-vertices";
        case FsmpEventDiagnosticStage::vertexCountOverLimit: return "vertex-count-over-limit";
        case FsmpEventDiagnosticStage::captureBufferBusy: return "capture-buffer-busy";
        case FsmpEventDiagnosticStage::baselineCaptured: return "baseline-captured";
        }
        return "unknown";
    }

    void ProcessFsmpEventDiagnostics()
    {
        if (!g_runtimeOptions.diagnosticsEnabled)
            return;
        std::size_t logged = 0;
        for (auto& record : g_fsmpEventDiagnostics) {
            if (record.state.load(std::memory_order_acquire) != 2)
                continue;
            const int stage = record.stage.load(std::memory_order_acquire);
            if (stage < 0)
                continue;
            const int previous = record.lastLoggedStage.exchange(stage, std::memory_order_acq_rel);
            if (previous == stage)
                continue;
            SKSE::log::info(
                "[HCBF][FSMP-EVENT] bodyId={} name='{}' ownerFormId={:08X} playerFormIdAtFirstObservation={:08X} vertices={} usesBoundingSphere={} exactTarget={} writebackEnabled={} get={} set={} events={} stage={}",
                record.bodyId, record.bodyName.data(), record.ownerFormId,
                record.playerFormIdAtObservation, record.vertexCount,
                record.usesBoundingSphere, record.exactSupportedTarget, record.writebackEnabled,
                record.hasGetSkinPosition, record.hasSetSkinPosition,
                record.eventCount.load(std::memory_order_relaxed), FsmpEventDiagnosticStageName(stage));
            ++logged;
        }
        for (auto& record : g_fsmpEventDiagnostics) {
            int expectedCheckState = 2;
            if (!record.unmappedBaselineCheckState.compare_exchange_strong(
                    expectedCheckState, 3, std::memory_order_acq_rel, std::memory_order_relaxed))
                continue;
            const char* gapReason = record.unmappedReason == 1 ? "body-snapshot-missing" :
                (record.unmappedReason == 2 ? "tracking-epoch-mismatch" :
                 (record.unmappedReason == 3 ? "owner-mismatch" : "body-generation-mismatch"));
            SKSE::log::info(
                "[HCBF][FSMP-GAP] reason={} raw pre-skinning positions vs previous captured baseline: bodyId={} name='{}' mappingGeneration={} currentGeneration={} compared={} finite={} meanDelta={:.6f} maxDelta={:.6f} over0.1={} over1={} over5={} (non-zero delta indicates possible retained prior writeback)",
                gapReason, record.bodyId, record.bodyName.data(), record.unmappedMappingGeneration,
                record.unmappedCurrentGeneration, record.unmappedCompareCount,
                record.unmappedFiniteCount, record.unmappedMeanError, record.unmappedMaxError,
                record.unmappedOver01, record.unmappedOver1, record.unmappedOver5);
            ++logged;
        }
        const auto overflow = g_fsmpEventDiagnosticOverflow.exchange(0, std::memory_order_acq_rel);
        if (overflow) {
            SKSE::log::warn("[HCBF][FSMP-EVENT] diagnostic record capacity exceeded; droppedEvents={}", overflow);
            ++logged;
        }
        if (logged)
            FlushLog();
    }

#ifdef HCBF_ANALYSIS_ONLY
    void RecordFsmpAnalysisBody(const hdt::PreSkinningEvent& event) noexcept
    {
        if (event.bodyId == 0 || event.ownerFormId == 0)
            return;
        for (auto& record : g_fsmpAnalysisRecords) {
            const int state = record.state.load(std::memory_order_acquire);
            if ((state == 2 || state == 3) && record.bodyId == event.bodyId)
                return;
        }
        for (auto& record : g_fsmpAnalysisRecords) {
            int expected = 0;
            if (!record.state.compare_exchange_strong(
                    expected, 1, std::memory_order_acq_rel, std::memory_order_relaxed))
                continue;
            record.bodyId = event.bodyId;
            record.ownerFormId = event.ownerFormId;
            record.vertexCount = event.vertexCount;
            record.usesBoundingSphere = event.usesBoundingSphere;
            record.bodyName.fill('\0');
            if (event.bodyName) {
                std::size_t length = 0;
                while (length + 1 < record.bodyName.size() && event.bodyName[length]) {
                    record.bodyName[length] = event.bodyName[length];
                    ++length;
                }
            }
            record.state.store(2, std::memory_order_release);
            NotifyFsmpCaptureReady();
            return;
        }
        if (!g_fsmpAnalysisOverflowLogged.exchange(true, std::memory_order_relaxed))
            OutputDebugStringA("[HCBF] FSMP analysis record capacity exceeded (64 player bodies)\n");
    }

    void ProcessFsmpAnalysisRecords()
    {
        std::size_t logged = 0;
        for (auto& record : g_fsmpAnalysisRecords) {
            int expected = 2;
            if (!record.state.compare_exchange_strong(
                    expected, 3, std::memory_order_acq_rel, std::memory_order_relaxed))
                continue;
            SKSE::log::info(
                "[HCBF][ANALYSIS] player FSMP body: bodyId={} name='{}' ownerFormId={:08X} vertices={} usesBoundingSphere={}",
                record.bodyId, record.bodyName.data(), record.ownerFormId,
                record.vertexCount, record.usesBoundingSphere);
            ++logged;
        }
        if (logged)
            FlushLog();
    }
#endif

    class FsmpPreSkinningListener final : public hdt::IPreSkinningListener
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const hdt::PreSkinningEvent* event,
            RE::BSTEventSource<hdt::PreSkinningEvent>*) override
        {
            if (!event)
                return RE::BSEventNotifyControl::kContinue;

            // Snapshot the lifetime at callback entry. If a load/reset overlaps
            // the rest of this callback, the consumer will reject the capture.
            const auto eventTrackingEpoch = g_bodyTrackingEpoch.load(std::memory_order_acquire);

            // Do not assume Papyrus has already delivered a body-update
            // notification. An FSMP event can trigger deferred discovery of
            // the player FormID and Body snapshot through an SKSE UI task.
            // FSMP callbacks are an event-driven opportunity to notice Body
            // Geometry/Skin replacement caused by equipment changes. The request
            // is throttled; after initial confirmation the UI task performs only
            // a selected-Geometry attachment and Skin/partition identity check.
            NotifyInitialPlayerScanNeeded();

            const auto playerFormId = g_playerFormId.load(std::memory_order_acquire);
            auto* eventDiagnostic = RecordFsmpEventDiagnostic(*event, playerFormId);
            if (!playerFormId) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::playerOwnerNotReady);
                return RE::BSEventNotifyControl::kContinue;
            }
            if (event->ownerFormId != playerFormId) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::ownerFormMismatch);
                return RE::BSEventNotifyControl::kContinue;
            }
#ifdef HCBF_ANALYSIS_ONLY
            // Inventory all player-owned FSMP bodies. Only supported hair bodies
            // are captured for mapping; no collision positions are ever written.
            RecordFsmpAnalysisBody(*event);
            if (!IsSupportedFsmpBody(event->bodyName) || !event->getSkinPosition)
                return RE::BSEventNotifyControl::kContinue;
#else
            if (!IsSupportedFsmpBody(event->bodyName)) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::nameNotInExactTargetList);
                return RE::BSEventNotifyControl::kContinue;
            }
            if (!IsWritebackTargetFsmpBody(event->bodyName)) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::writebackDisabledForTarget);
                return RE::BSEventNotifyControl::kContinue;
            }
            if (!event->getSkinPosition || !event->setSkinPosition) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::missingPositionCallback);
                return RE::BSEventNotifyControl::kContinue;
            }
#endif
            SetFsmpEventDiagnosticStageIfObserved(eventDiagnostic, FsmpEventDiagnosticStage::passedTargetGate);
            const auto captureAttemptKey = MakeFsmpCaptureAttemptKey(*event);

#ifndef HCBF_ANALYSIS_ONLY
            auto mappingGuard = g_fsmpMapping.acquire();
            auto bodyGuard = g_bodySnapshot.acquire();
            const auto* mapping = mappingGuard.get();
            const auto* body = bodyGuard.get();
            const bool matchingMappingIdentity = mapping && body &&
                eventTrackingEpoch == g_bodyTrackingEpoch.load(std::memory_order_acquire) &&
                mapping->trackingEpoch == eventTrackingEpoch &&
                body->trackingEpoch == eventTrackingEpoch &&
                mapping->bodyId == event->bodyId && mapping->captureKey == captureAttemptKey &&
                mapping->ownerFormId == event->ownerFormId &&
                mapping->baselinePositions.size() == event->vertexCount &&
                mapping->vertices.size() == event->vertexCount &&
                body->ownerFormId == event->ownerFormId;

            // If a previous mapping for this exact FSMP body is available but
            // cannot be used (missing/stale Body snapshot, epoch/owner mismatch,
            // or generation transition), compare raw pre-skinning positions to
            // that mapping's original FSMP baseline once. This checks the
            // retained-position hypothesis without changing the writeback path.
            const bool sameMappingCapture = mapping &&
                mapping->bodyId == event->bodyId && mapping->captureKey == captureAttemptKey &&
                mapping->ownerFormId == event->ownerFormId &&
                mapping->baselinePositions.size() == event->vertexCount &&
                mapping->vertices.size() == event->vertexCount;
            const bool currentEpochMatches = eventTrackingEpoch ==
                g_bodyTrackingEpoch.load(std::memory_order_acquire);
            const bool mappingEpochMatches = mapping && mapping->trackingEpoch == eventTrackingEpoch;
            const bool bodyIdentityMatches = body && body->trackingEpoch == eventTrackingEpoch &&
                body->ownerFormId == event->ownerFormId;
            const bool gapDetected = sameMappingCapture &&
                (!body || !currentEpochMatches || !mappingEpochMatches || !bodyIdentityMatches ||
                 mapping->bodyGeneration != body->generation);
            if (eventDiagnostic && gapDetected) {
                int expectedCheckState = 0;
                if (eventDiagnostic->unmappedBaselineCheckState.compare_exchange_strong(
                        expectedCheckState, 1, std::memory_order_acq_rel)) {
                    double errorSum = 0.0;
                    float maxError = 0.0f;
                    std::uint64_t finiteCount = 0;
                    std::uint64_t over01 = 0;
                    std::uint64_t over1 = 0;
                    std::uint64_t over5 = 0;
                    for (std::size_t i = 0; i < event->vertexCount; ++i) {
                        float xyz[3]{};
                        event->getSkinPosition(event->context, i, xyz);
                        const Vec3 current{xyz[0], xyz[1], xyz[2]};
                        const auto& baseline = mapping->baselinePositions[i];
                        if (!IsFiniteVec3(current) || !IsFiniteVec3(baseline))
                            continue;
                        const float error = std::sqrt(LengthSquared(Subtract(current, baseline)));
                        if (!std::isfinite(error))
                            continue;
                        ++finiteCount;
                        errorSum += error;
                        maxError = std::max(maxError, error);
                        over01 += error > 0.1f;
                        over1 += error > 1.0f;
                        over5 += error > 5.0f;
                    }
                    eventDiagnostic->unmappedReason = !body ? 1 :
                        ((!currentEpochMatches || !mappingEpochMatches || body->trackingEpoch != eventTrackingEpoch) ? 2 :
                         (!bodyIdentityMatches ? 3 : 4));
                    eventDiagnostic->unmappedCompareCount = event->vertexCount;
                    eventDiagnostic->unmappedFiniteCount = finiteCount;
                    eventDiagnostic->unmappedOver01 = over01;
                    eventDiagnostic->unmappedOver1 = over1;
                    eventDiagnostic->unmappedOver5 = over5;
                    eventDiagnostic->unmappedMeanError = finiteCount ? errorSum / finiteCount : 0.0;
                    eventDiagnostic->unmappedMaxError = maxError;
                    eventDiagnostic->unmappedMappingGeneration = mapping->bodyGeneration;
                    eventDiagnostic->unmappedCurrentGeneration = body ? body->generation : 0;
                    eventDiagnostic->unmappedBaselineCheckState.store(2, std::memory_order_release);
                    NotifyFsmpCaptureReady();
                }
            }

            if (matchingMappingIdentity && mapping->bodyGeneration == body->generation) {
                if (g_mappingFirstWritebackPending.exchange(false, std::memory_order_acq_rel)) {
                    const auto firstWritebackAtNs = SteadyNowNs();
                    const auto mappingPublishedAtNs = g_mappingPublishedAtNs.load(std::memory_order_acquire);
                    if (g_runtimeOptions.diagnosticsEnabled) {
                        SKSE::log::info(
                            "[HCBF][TIMING] first-writeback bodyId={} generation={} publishToWritebackMs={:.3f}",
                            event->bodyId, body->generation,
                            mappingPublishedAtNs > 0 ? (firstWritebackAtNs - mappingPublishedAtNs) / 1.0e6 : -1.0);
                        FlushLog();
                    }
                }
                // Optional skip of an unchanged full write (also measures writeback cost
                // when diagnostics are enabled; see detail/writeback_skip.inl).
                const bool timeWriteback = g_runtimeOptions.diagnosticsEnabled;
                const auto writebackStartNs = SteadyNowNs();
                auto* const skipSlot = AcquireWritebackSkipSlot(event->bodyId, writebackStartNs);
                const WritebackSkipKey skipKey{mapping, body, eventTrackingEpoch, body->generation,
                                               body->revision, event->vertexCount};
                if (skipSlot &&
                    TrySkipUnchangedWriteback(*skipSlot, skipKey, *event, writebackStartNs) &&
                    g_writebackVerificationState.load(std::memory_order_acquire) != 0) {
                    if (timeWriteback) {
                        const auto elapsed = static_cast<std::uint64_t>(SteadyNowNs() - writebackStartNs);
                        g_writebackStats.skipCount.fetch_add(1, std::memory_order_relaxed);
                        g_writebackStats.skipNs.fetch_add(elapsed, std::memory_order_relaxed);
                        RaiseMax(g_writebackStats.skipMaxNs, elapsed);
                    }
                    SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::mappedWriteback);
                    return RE::BSEventNotifyControl::kContinue;
                }
                int expectedVerificationState = 0;
                const bool verifyWriteback = g_writebackVerificationState.compare_exchange_strong(
                    expectedVerificationState, 1, std::memory_order_acq_rel);
                std::uint64_t verifiedWrites = 0;
                std::uint64_t finiteReadbacks = 0;
                std::uint64_t mismatches = 0;
                double errorSum = 0.0;
                double errorSquaredSum = 0.0;
                float maxError = 0.0f;
                const auto setAndVerify = [&](std::size_t index, const Vec3& position) noexcept {
                    const float xyz[3]{position.x, position.y, position.z};
                    event->setSkinPosition(event->context, index, xyz);
                    if (!verifyWriteback)
                        return;
                    float readback[3]{};
                    event->getSkinPosition(event->context, index, readback);
                    ++verifiedWrites;
                    if (!std::isfinite(readback[0]) || !std::isfinite(readback[1]) || !std::isfinite(readback[2]))
                        return;
                    ++finiteReadbacks;
                    const float dx = readback[0] - position.x;
                    const float dy = readback[1] - position.y;
                    const float dz = readback[2] - position.z;
                    const float error = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (!std::isfinite(error))
                        return;
                    errorSum += error;
                    errorSquaredSum += static_cast<double>(error) * error;
                    maxError = std::max(maxError, error);
                    if (error > 1.0e-5f)
                        ++mismatches;
                };
                for (std::size_t i = 0; i < event->vertexCount; ++i) {
                    const auto& map = mapping->vertices[i];
                    const auto& baselinePosition = mapping->baselinePositions[i];
                    if (map.triangle >= body->triangles.size() || !IsValidBarycentric(map.barycentric)) {
                        if (IsFiniteVec3(baselinePosition)) {
                            setAndVerify(i, baselinePosition);
                        }
                        int expectedLogState = 0;
                        g_invalidDeformationDataLogState.compare_exchange_strong(
                            expectedLogState, 1, std::memory_order_relaxed);
                        continue;
                    }
                    const auto& tri = body->triangles[map.triangle];
                    if (tri.a >= body->positions.size() || tri.b >= body->positions.size() ||
                        tri.c >= body->positions.size()) {
                        if (IsFiniteVec3(baselinePosition)) {
                            setAndVerify(i, baselinePosition);
                        }
                        int expectedLogState = 0;
                        g_invalidDeformationDataLogState.compare_exchange_strong(
                            expectedLogState, 1, std::memory_order_relaxed);
                        continue;
                    }
                    const auto& pA = body->positions[tri.a];
                    const auto& pB = body->positions[tri.b];
                    const auto& pC = body->positions[tri.c];
                    if (!IsFiniteVec3(pA) || !IsFiniteVec3(pB) || !IsFiniteVec3(pC) ||
                        !IsFiniteVec3(map.offset) || !IsFiniteVec3(baselinePosition)) {
                        if (IsFiniteVec3(baselinePosition)) {
                            setAndVerify(i, baselinePosition);
                        }
                        int expectedLogState = 0;
                        g_invalidDeformationDataLogState.compare_exchange_strong(
                            expectedLogState, 1, std::memory_order_relaxed);
                        continue;
                    }
                    const Vec3 currentBodyPoint = Add(Add(Multiply(pA, map.barycentric.x),
                                                           Multiply(pB, map.barycentric.y)),
                                                       Multiply(pC, map.barycentric.z));
                    // Drive the FSMP vertex from the absolute current Body surface,
                    // preserving the collision mesh's original offset from that surface.
                    const Vec3 result = Add(currentBodyPoint, map.offset);
                    if (!IsFiniteVec3(result)) {
                        setAndVerify(i, baselinePosition);
                        int expectedLogState = 0;
                        g_invalidDeformationDataLogState.compare_exchange_strong(
                            expectedLogState, 1, std::memory_order_relaxed);
                        continue;
                    }
                    setAndVerify(i, result);
                }
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::mappedWriteback);
                if (skipSlot)
                    RecordWritebackSamples(*skipSlot, skipKey, *event, SteadyNowNs());
                if (timeWriteback) {
                    const auto elapsed = static_cast<std::uint64_t>(SteadyNowNs() - writebackStartNs);
                    g_writebackStats.fullCount.fetch_add(1, std::memory_order_relaxed);
                    g_writebackStats.fullNs.fetch_add(elapsed, std::memory_order_relaxed);
                    RaiseMax(g_writebackStats.fullMaxNs, elapsed);
                }
                if (verifyWriteback) {
                    g_writebackVerificationStats.writes = verifiedWrites;
                    g_writebackVerificationStats.finiteReadbacks = finiteReadbacks;
                    g_writebackVerificationStats.mismatches = mismatches;
                    g_writebackVerificationStats.meanError = finiteReadbacks ? errorSum / finiteReadbacks : 0.0;
                    g_writebackVerificationStats.rmsError = finiteReadbacks ?
                        std::sqrt(errorSquaredSum / finiteReadbacks) : 0.0;
                    g_writebackVerificationStats.maxError = maxError;
                    g_writebackVerificationState.store(2, std::memory_order_release);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
#endif

            // Capture the FSMP's post-compaction, pre-skinning positions once per body.
            // The large mapping work is deferred to a one-shot background task.
            if (g_lastCaptureAttemptKey.load(std::memory_order_relaxed) == captureAttemptKey) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::captureAlreadyAttempted);
                return RE::BSEventNotifyControl::kContinue;
            }
            if (event->vertexCount == 0) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::zeroVertices);
                return RE::BSEventNotifyControl::kContinue;
            }
            if (event->vertexCount > kMaxFsmpVertices) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::vertexCountOverLimit);
                if (!g_captureTooLargeLogged.exchange(true, std::memory_order_relaxed))
                    OutputDebugStringA("[HCBF] supported FSMP hair collision body exceeds the fixed capture buffer; deformation disabled\n");
                g_lastCaptureAttemptKey.store(captureAttemptKey, std::memory_order_relaxed);
                return RE::BSEventNotifyControl::kContinue;
            }
            int expected = 0;
            if (!g_fsmpCaptureState.compare_exchange_strong(expected, 1, std::memory_order_acquire)) {
                SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::captureBufferBusy);
                return RE::BSEventNotifyControl::kContinue;
            }

            // Tag this capture with the lifetime observed at callback entry.
            for (std::size_t i = 0; i < event->vertexCount; ++i) {
                float xyz[3]{};
                event->getSkinPosition(event->context, i, xyz);
                g_fsmpCaptureBuffer[i] = {xyz[0], xyz[1], xyz[2]};
            }
            g_captureBodyId = event->bodyId;
            g_captureKey = captureAttemptKey;
            g_captureTrackingEpoch = eventTrackingEpoch;
            g_captureOwnerFormId = event->ownerFormId;
            g_captureUsesBoundingSphere = event->usesBoundingSphere;
            g_captureVertexCount = event->vertexCount;
            std::size_t nameLength = 0;
            if (event->bodyName) {
                while (nameLength + 1 < g_captureBodyName.size() && event->bodyName[nameLength])
                    ++nameLength;
                std::memcpy(g_captureBodyName.data(), event->bodyName, nameLength);
            }
            g_captureBodyName[nameLength] = '\0';
            g_lastCaptureAttemptKey.store(captureAttemptKey, std::memory_order_relaxed);
            g_fsmpCaptureState.store(2, std::memory_order_release);
            SetFsmpEventDiagnosticStage(eventDiagnostic, FsmpEventDiagnosticStage::baselineCaptured);
            // Wake the deferred integration path immediately. The bridge submits a
            // pre-created Windows threadpool work item; no allocation, logging,
            // blocking, or SKSE task creation occurs under the FSMP dispatcher lock.
            NotifyFsmpCaptureReady();
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    FsmpPreSkinningListener g_fsmpListener;

    class FsmpPostSkinningListener final : public hdt::IPostSkinningListener
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const hdt::PostSkinningEvent* event,
            RE::BSTEventSource<hdt::PostSkinningEvent>*) override
        {
            if (!event || !g_runtimeOptions.diagnosticsEnabled || !event->bodyName ||
                !IsSupportedFsmpBody(event->bodyName) ||
                !event->getCollisionPosition || !event->transformSkinPosition ||
                !event->getPointCollider || !event->getTriangleCollider)
                return RE::BSEventNotifyControl::kContinue;

            const auto playerFormId = g_playerFormId.load(std::memory_order_acquire);
            if (!playerFormId || event->ownerFormId != playerFormId)
                return RE::BSEventNotifyControl::kContinue;

            auto mappingGuard = g_fsmpMapping.acquire();
            auto bodyGuard = g_bodySnapshot.acquire();
            const auto* mapping = mappingGuard.get();
            const auto* body = bodyGuard.get();
            const auto epoch = g_bodyTrackingEpoch.load(std::memory_order_acquire);
            if (!mapping || !body || mapping->trackingEpoch != epoch || body->trackingEpoch != epoch ||
                mapping->bodyId != event->bodyId || mapping->ownerFormId != event->ownerFormId ||
                body->ownerFormId != event->ownerFormId || mapping->bodyGeneration != body->generation ||
                mapping->vertices.size() != event->vertexCount ||
                mapping->baselinePositions.size() != event->vertexCount ||
                body->triangles.empty())
                return RE::BSEventNotifyControl::kContinue;

            if (g_lastFinalCollisionBodyId.load(std::memory_order_acquire) == event->bodyId &&
                g_lastFinalCollisionGeneration.load(std::memory_order_acquire) == body->generation &&
                g_lastFinalCollisionRevision.load(std::memory_order_acquire) == body->revision)
                return RE::BSEventNotifyControl::kContinue;

            if (event->vertexCount > kMaxFinalCollisionVertices ||
                event->pointColliderCount > kMaxFinalPointColliders ||
                event->triangleColliderCount > kMaxFinalTriangleColliders)
                return RE::BSEventNotifyControl::kContinue;

            int expectedState = 0;
            if (!g_finalCollisionCapture.state.compare_exchange_strong(
                    expectedState, 1, std::memory_order_acq_rel, std::memory_order_acquire))
                return RE::BSEventNotifyControl::kContinue;

            auto& capture = g_finalCollisionCapture;
            capture.bodyId = event->bodyId;
            capture.trackingEpoch = epoch;
            capture.bodyGeneration = body->generation;
            capture.bodyRevision = body->revision;
            capture.sequence = g_finalCollisionSequence.fetch_add(1, std::memory_order_relaxed) + 1;
            capture.ownerFormId = event->ownerFormId;
            capture.bodyName.fill('\0');
            for (std::size_t i = 0; i + 1 < capture.bodyName.size() && event->bodyName[i]; ++i)
                capture.bodyName[i] = event->bodyName[i];
            capture.vertexCount = event->vertexCount;
            capture.pointColliderCount = event->pointColliderCount;
            capture.triangleColliderCount = event->triangleColliderCount;
            capture.usesBoneSphereBroadphase = event->usesBoneSphereBroadphase;
            capture.usesTriangleShape = event->usesTriangleShape;

            bool valid = true;
            for (std::size_t i = 0; i < event->vertexCount; ++i) {
                const auto& map = mapping->vertices[i];
                if (map.triangle >= body->triangles.size() || !IsValidBarycentric(map.barycentric) ||
                    !IsFiniteVec3(map.offset)) {
                    valid = false;
                    break;
                }
                const auto& tri = body->triangles[map.triangle];
                if (tri.a >= body->positions.size() || tri.b >= body->positions.size() ||
                    tri.c >= body->positions.size()) {
                    valid = false;
                    break;
                }
                const auto& a = body->positions[tri.a];
                const auto& b = body->positions[tri.b];
                const auto& c = body->positions[tri.c];
                if (!IsFiniteVec3(a) || !IsFiniteVec3(b) || !IsFiniteVec3(c)) {
                    valid = false;
                    break;
                }
                const Vec3 surface = Add(Add(Multiply(a, map.barycentric.x),
                                             Multiply(b, map.barycentric.y)),
                                         Multiply(c, map.barycentric.z));
                const Vec3 expectedSkin = Add(surface, map.offset);
                const float skinXYZ[3]{expectedSkin.x, expectedSkin.y, expectedSkin.z};
                float expectedCollisionXYZ[3]{};
                float actualCollisionXYZ[3]{};
                if (!event->transformSkinPosition(event->context, i, skinXYZ, expectedCollisionXYZ) ||
                    !event->getCollisionPosition(event->context, i, actualCollisionXYZ)) {
                    valid = false;
                    break;
                }
                const Vec3 expectedCollision{expectedCollisionXYZ[0], expectedCollisionXYZ[1], expectedCollisionXYZ[2]};
                const Vec3 actualCollision{actualCollisionXYZ[0], actualCollisionXYZ[1], actualCollisionXYZ[2]};
                if (!IsFiniteVec3(expectedSkin) || !IsFiniteVec3(expectedCollision) ||
                    !IsFiniteVec3(actualCollision)) {
                    valid = false;
                    break;
                }
                const float error = std::sqrt(LengthSquared(Subtract(actualCollision, expectedCollision)));
                if (!std::isfinite(error)) {
                    valid = false;
                    break;
                }
                g_finalCollisionVertices[i] = {expectedSkin, expectedCollision, actualCollision, error};
            }

            for (std::size_t i = 0; valid && i < event->pointColliderCount; ++i) {
                auto& record = g_finalPointColliders[i].info;
                valid = event->getPointCollider(event->context, i, &record);
            }
            for (std::size_t i = 0; valid && i < event->triangleColliderCount; ++i) {
                auto& record = g_finalTriangleColliders[i].info;
                valid = event->getTriangleCollider(event->context, i, &record);
            }

            if (!valid || epoch != g_bodyTrackingEpoch.load(std::memory_order_acquire)) {
                capture.state.store(0, std::memory_order_release);
                return RE::BSEventNotifyControl::kContinue;
            }

            g_lastFinalCollisionBodyId.store(event->bodyId, std::memory_order_release);
            g_lastFinalCollisionGeneration.store(body->generation, std::memory_order_release);
            g_lastFinalCollisionRevision.store(body->revision, std::memory_order_release);
            capture.state.store(2, std::memory_order_release);
            NotifyFsmpCaptureReady();
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    FsmpPostSkinningListener g_fsmpPostSkinningListener;

