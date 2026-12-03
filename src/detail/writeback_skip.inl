// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: optional skipping of unchanged FSMP writebacks plus
// writeback timing statistics. Included by main.cpp inside its private namespace.
//
// The collision vertex written back for a given Body revision is constant, so while
// FSMP keeps the written value, rewriting every vertex on every physics step is
// redundant. [Mapping] SkipUnchangedWriteback=1 skips the full write when
//   - the mapping/Body identity (pointers, tracking epoch, generation, revision) is unchanged,
//   - the last full write is younger than kSkipMaxAgeNs,
//   - events for the body have not been absent for longer than kSkipMaxEventGapNs
//     (pause/resume, load, no collision pairs), and
//   - a few spread-out sample vertices still hold the values written last time.
// Any failed check rewrites everything. Repeated sample mismatches (FSMP does not
// retain the written positions) disable the skipping for the rest of the session.
//
// The PreSkinning callback runs on FSMP's physics threads and must not log, so the
// statistics are accumulated in atomics and printed from the lifecycle UI task.

    constexpr std::int64_t kSkipMaxAgeNs = 1'000'000'000;       // full rewrite at least once per second
    constexpr std::int64_t kSkipMaxEventGapNs = 250'000'000;    // events paused: rewrite on resume
    constexpr std::size_t kSkipSampleCount = 12;
    constexpr float kSkipSampleTolerance = 1.0e-5f;
    constexpr std::uint32_t kSkipAutoDisableRestores = 8;
    constexpr std::size_t kWritebackSkipSlots = 8;
    // FSMP gives every rebuilt physics body a new id, so slots of bodies that no longer
    // receive events are recycled after this much silence.
    constexpr std::int64_t kSkipSlotStaleNs = 5'000'000'000;

    struct WritebackSkipKey {
        const void* mapping{};
        const void* body{};
        std::uint64_t epoch{};
        std::uint64_t generation{};
        std::uint64_t revision{};
        std::size_t vertexCount{};
        bool operator==(const WritebackSkipKey&) const = default;
    };

    struct WritebackSkipSlot {
        std::atomic<std::uint64_t> owner{0};   // FSMP body id; 0 = free
        bool valid{};
        WritebackSkipKey key{};
        std::int64_t lastFullWriteNs{};
        std::atomic<std::int64_t> lastEventNs{0};   // read by other threads when looking for a stale slot
        std::size_t sampleCount{};
        std::array<std::size_t, kSkipSampleCount> sampleIndex{};
        std::array<Vec3, kSkipSampleCount> sampleValue{};
    };

    struct WritebackStats {
        std::atomic<std::uint64_t> fullCount{0}, fullNs{0}, fullMaxNs{0};
        std::atomic<std::uint64_t> skipCount{0}, skipNs{0}, skipMaxNs{0};
        std::atomic<std::uint64_t> restoreCount{0};          // window
        std::atomic<std::uint32_t> restoreTotal{0};          // session
        std::atomic_bool autoDisabled{false};
        std::atomic_bool autoDisabledLogged{false};
    };

    std::array<WritebackSkipSlot, kWritebackSkipSlots> g_writebackSkipSlots;
    WritebackStats g_writebackStats;
    std::int64_t g_lastWritebackStatsLogNs = 0;

    WritebackSkipSlot* AcquireWritebackSkipSlot(std::uint64_t bodyId, std::int64_t nowNs) noexcept
    {
        if (bodyId == 0)
            return nullptr;
        for (auto& slot : g_writebackSkipSlots) {
            if (slot.owner.load(std::memory_order_acquire) == bodyId)
                return &slot;
        }
        for (auto& slot : g_writebackSkipSlots) {
            std::uint64_t expected = 0;
            if (slot.owner.compare_exchange_strong(expected, bodyId, std::memory_order_acq_rel)) {
                slot.valid = false;
                slot.lastEventNs.store(0, std::memory_order_relaxed);
                return &slot;
            }
        }
        // No free slot: recycle one whose body has been silent for a while.
        for (auto& slot : g_writebackSkipSlots) {
            const auto owner = slot.owner.load(std::memory_order_acquire);
            const auto last = slot.lastEventNs.load(std::memory_order_relaxed);
            if (owner == 0 || owner == bodyId || nowNs - last < kSkipSlotStaleNs)
                continue;
            auto expected = owner;
            if (slot.owner.compare_exchange_strong(expected, bodyId, std::memory_order_acq_rel)) {
                slot.valid = false;
                slot.lastEventNs.store(0, std::memory_order_relaxed);
                return &slot;
            }
        }
        return nullptr;
    }

    void RaiseMax(std::atomic<std::uint64_t>& maximum, std::uint64_t value) noexcept
    {
        auto current = maximum.load(std::memory_order_relaxed);
        while (value > current &&
               !maximum.compare_exchange_weak(current, value, std::memory_order_relaxed)) {
        }
    }

    // Returns true when the full write can be skipped. Always updates the event clock.
    bool TrySkipUnchangedWriteback(WritebackSkipSlot& slot,
                                   const WritebackSkipKey& key,
                                   const hdt::PreSkinningEvent& event,
                                   std::int64_t nowNs) noexcept
    {
        const auto previousEventNs = slot.lastEventNs.load(std::memory_order_relaxed);
        slot.lastEventNs.store(nowNs, std::memory_order_relaxed);
        if (!g_runtimeOptions.skipUnchangedWriteback ||
            g_writebackStats.autoDisabled.load(std::memory_order_relaxed))
            return false;
        if (!slot.valid || !(slot.key == key))
            return false;
        if (nowNs - slot.lastFullWriteNs >= kSkipMaxAgeNs)
            return false;
        if (previousEventNs == 0 || nowNs - previousEventNs > kSkipMaxEventGapNs)
            return false;
        for (std::size_t i = 0; i < slot.sampleCount; ++i) {
            float xyz[3]{};
            event.getSkinPosition(event.context, slot.sampleIndex[i], xyz);
            const auto& expected = slot.sampleValue[i];
            if (!(std::fabs(xyz[0] - expected.x) <= kSkipSampleTolerance &&
                  std::fabs(xyz[1] - expected.y) <= kSkipSampleTolerance &&
                  std::fabs(xyz[2] - expected.z) <= kSkipSampleTolerance)) {
                slot.valid = false;
                g_writebackStats.restoreCount.fetch_add(1, std::memory_order_relaxed);
                if (g_writebackStats.restoreTotal.fetch_add(1, std::memory_order_relaxed) + 1 >=
                    kSkipAutoDisableRestores)
                    g_writebackStats.autoDisabled.store(true, std::memory_order_relaxed);
                return false;
            }
        }
        return true;
    }

    // Called after a full write: remembers what FSMP holds for the sample vertices.
    void RecordWritebackSamples(WritebackSkipSlot& slot,
                                const WritebackSkipKey& key,
                                const hdt::PreSkinningEvent& event,
                                std::int64_t nowNs) noexcept
    {
        if (!g_runtimeOptions.skipUnchangedWriteback ||
            g_writebackStats.autoDisabled.load(std::memory_order_relaxed) || event.vertexCount == 0)
            return;
        const std::size_t count = std::min<std::size_t>(kSkipSampleCount, event.vertexCount);
        slot.sampleCount = count;
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t index = count == 1 ? 0 : i * (event.vertexCount - 1) / (count - 1);
            float xyz[3]{};
            event.getSkinPosition(event.context, index, xyz);
            slot.sampleIndex[i] = index;
            slot.sampleValue[i] = {xyz[0], xyz[1], xyz[2]};
        }
        slot.key = key;
        slot.lastFullWriteNs = nowNs;
        slot.valid = true;
    }

    // UI-task side: prints the window statistics at most every 10 s, diagnostics only.
    void LogWritebackStatsIfDue()
    {
        if (!g_runtimeOptions.diagnosticsEnabled)
            return;
        const auto now = SteadyNowNs();
        if (g_lastWritebackStatsLogNs == 0) {
            g_lastWritebackStatsLogNs = now;
            return;
        }
        if (g_writebackStats.autoDisabled.load(std::memory_order_relaxed) &&
            !g_writebackStats.autoDisabledLogged.exchange(true, std::memory_order_relaxed)) {
            SKSE::log::warn("[HCBF][WRITEBACK] SkipUnchangedWriteback auto-disabled: FSMP did not retain the written positions {} times; writing every vertex every step again",
                            kSkipAutoDisableRestores);
        }
        if (now - g_lastWritebackStatsLogNs < 10'000'000'000)
            return;
        const double windowSeconds = (now - g_lastWritebackStatsLogNs) / 1.0e9;
        g_lastWritebackStatsLogNs = now;

        const auto fullCount = g_writebackStats.fullCount.exchange(0, std::memory_order_relaxed);
        const auto fullNs = g_writebackStats.fullNs.exchange(0, std::memory_order_relaxed);
        const auto fullMax = g_writebackStats.fullMaxNs.exchange(0, std::memory_order_relaxed);
        const auto skipCount = g_writebackStats.skipCount.exchange(0, std::memory_order_relaxed);
        const auto skipNs = g_writebackStats.skipNs.exchange(0, std::memory_order_relaxed);
        const auto skipMax = g_writebackStats.skipMaxNs.exchange(0, std::memory_order_relaxed);
        const auto restores = g_writebackStats.restoreCount.exchange(0, std::memory_order_relaxed);
        if (fullCount + skipCount == 0)
            return;
        const double totalMsPerSecond = (fullNs + skipNs) / 1.0e6 / windowSeconds;
        SKSE::log::info(
            "[HCBF][WRITEBACK] window={:.1f}s skipUnchanged={} full={} ({:.1f}/s avg={:.1f}us max={:.1f}us) skipped={} ({:.1f}/s avg={:.1f}us max={:.1f}us) restores={} totalCost={:.3f}ms/s",
            windowSeconds, g_runtimeOptions.skipUnchangedWriteback, fullCount, fullCount / windowSeconds,
            fullCount ? fullNs / 1.0e3 / fullCount : 0.0, fullMax / 1.0e3, skipCount, skipCount / windowSeconds,
            skipCount ? skipNs / 1.0e3 / skipCount : 0.0, skipMax / 1.0e3, restores, totalMsPerSecond);
    }

