// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.
// DIAGNOSTIC ONLY. Periodically samples the selected Body's live vertex data and logs when it
// differs from the previous sample, to learn whether RaceMenu / OBody style morph edits are
// visible there and whether HCBFNative.NotifyBodyUpdated accompanies them. It never updates the
// tracked state, never publishes snapshots and never touches FSMP: tracking behavior is unchanged.
// Runs on the UI task thread only (called from the throttled initial-scan task).

    void QueueBodyUpdate();  // defined in body_lifecycle.inl

    struct BodyChangeProbeState {
        std::int64_t lastProbeNs{0};
        std::int64_t lastChangeNs{0};
        std::uint64_t lastHash{0};
        std::uint64_t probes{0};
        std::uint64_t probesSinceChange{0};
        std::uint64_t changes{0};
        double costSumUs{0.0};
        double costMaxUs{0.0};
        std::vector<Vec3> lastPositions;
    };
    BodyChangeProbeState g_bodyChangeProbe;

    void ResetBodyChangeProbe()
    {
        g_bodyChangeProbe = BodyChangeProbeState{};
    }

    std::uint64_t HashPositions(const std::vector<Vec3>& positions) noexcept
    {
        std::uint64_t hash = 14695981039346656037ULL;
        for (const auto& p : positions) {
            std::uint32_t bits[3];
            std::memcpy(bits, &p, sizeof(bits));
            for (const auto word : bits) {
                hash ^= word;
                hash *= 1099511628211ULL;
            }
        }
        return hash;
    }

    void ProbeSelectedBodyChange()
    {
        const auto intervalMs = g_runtimeOptions.bodyChangeProbeIntervalMs;
        if (!g_runtimeOptions.diagnosticsEnabled || intervalMs == 0 || !g_initialBodyBaselineConfirmed)
            return;
        auto* geometry = g_selectedBodyGeometryRef.get();
        if (!geometry)
            return;
        auto& probe = g_bodyChangeProbe;
        const auto startNs = SteadyNowNs();
        if (probe.lastProbeNs != 0 && startNs - probe.lastProbeNs < static_cast<std::int64_t>(intervalMs) * 1000000LL)
            return;
        probe.lastProbeNs = startNs;

        const auto state = g_shapes.find(geometry);
        if (state == g_shapes.end())
            return;
        auto skin = geometry->GetGeometryRuntimeData().skinInstance;
        if (!skin)
            return;

        std::vector<Vec3> positions;
        RE::NiPointer<RE::NiSkinPartition> partition;
        bool copied = false;
        {
            SkinLockGuard lock(*skin);
            partition = skin->skinPartition;
            copied = CopyPositions(partition.get(), positions, state->second.shapeName);
        }
        if (!copied)
            return;

        const auto hash = HashPositions(positions);
        const auto costUs = (SteadyNowNs() - startNs) / 1000.0;
        ++probe.probes;
        probe.costSumUs += costUs;
        probe.costMaxUs = std::max(probe.costMaxUs, costUs);

        if (probe.probes == 1) {
            probe.lastHash = hash;
            probe.lastPositions = std::move(positions);
            probe.lastChangeNs = startNs;
            SKSE::log::info(
                "[HCBF][BODYCHANGE] probe started intervalMs={} vertices={} firstProbeCostUs={:.1f}",
                intervalMs, probe.lastPositions.size(), costUs);
            return;
        }
        ++probe.probesSinceChange;
        if (hash == probe.lastHash)
            return;
        if (positions.size() != probe.lastPositions.size()) {
            // A different Body mesh (e.g. armor swap): not a morph change. Restart the comparison.
            SKSE::log::info(
                "[HCBF][BODYCHANGE] live Body mesh replaced (vertices {} -> {}); probe comparison restarted",
                probe.lastPositions.size(), positions.size());
            probe.lastHash = hash;
            probe.lastPositions = std::move(positions);
            probe.lastChangeNs = startNs;
            probe.probesSinceChange = 0;
            return;
        }

        // Changed since the previous probe: describe it.
        std::size_t changedVsPrevious = 0;
        double sumPrevious = 0.0;
        float maxPrevious = 0.0f;
        const bool sameSize = positions.size() == probe.lastPositions.size();
        if (sameSize) {
            for (std::size_t i = 0; i < positions.size(); ++i) {
                const auto d = Subtract(positions[i], probe.lastPositions[i]);
                const float length = std::sqrt(LengthSquared(d));
                if (!std::isfinite(length))
                    continue;
                sumPrevious += length;
                maxPrevious = std::max(maxPrevious, length);
                changedVsPrevious += length > 1.0e-5f;
            }
        }
        std::size_t changedVsTracked = 0;
        float maxTracked = 0.0f;
        const auto& tracked = state->second.vertices;
        if (tracked.size() == positions.size()) {
            for (std::size_t i = 0; i < positions.size(); ++i) {
                const float length = std::sqrt(LengthSquared(Subtract(positions[i], tracked[i])));
                if (!std::isfinite(length))
                    continue;
                maxTracked = std::max(maxTracked, length);
                changedVsTracked += length > 1.0e-5f;
            }
        }
        const auto notifyNs = g_lastBodyNotifyNs.load(std::memory_order_acquire);
        ++probe.changes;
        SKSE::log::info(
            "[HCBF][BODYCHANGE] live Body vertices changed #{} vertices={} sameCount={} changedVsPrevProbe={} meanVsPrev={:.4f} maxVsPrev={:.4f} changedVsTracked={} maxVsTracked={:.4f} partitionPtrChanged={} probesSinceLastChange={} msSinceLastChange={:.0f} msSinceLastNotifyBodyUpdated={:.0f} probeCostUs={:.1f} avgCostUs={:.1f} maxCostUs={:.1f}",
            probe.changes, positions.size(), sameSize, changedVsPrevious,
            sameSize && !positions.empty() ? sumPrevious / positions.size() : 0.0, maxPrevious,
            changedVsTracked, maxTracked, state->second.partition.get() != partition.get(),
            probe.probesSinceChange, (startNs - probe.lastChangeNs) / 1.0e6,
            notifyNs > 0 ? (startNs - notifyNs) / 1.0e6 : -1.0,
            costUs, probe.costSumUs / probe.probes, probe.costMaxUs);
        probe.probesSinceChange = 0;
        probe.lastChangeNs = startNs;
        probe.lastHash = hash;
        probe.lastPositions = std::move(positions);
        FlushLog();
    }
