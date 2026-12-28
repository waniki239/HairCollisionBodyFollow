// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: decides which followers are tracked and runs their checks after the player's.
// Included by main.cpp inside its private namespace, after body_lifecycle.inl. UI-task thread only.
//
// A follower is a living female teammate near the player. Every check works on the actor's own meshes, exactly as for the
// player; other NPCs are never touched.

    constexpr std::int64_t kFollowerListIntervalNs = 1'000'000'000;
    constexpr std::int64_t kFollowerScanIntervalNs = 1'000'000'000;   // until a supported body is found
    constexpr std::int64_t kFollowerIdleScanIntervalNs = 10'000'000'000;  // after kFollowerFastScans without one
    constexpr std::uint32_t kFollowerFastScans = 5;
    constexpr float kFollowerNewDistance = 4096.0f;
    constexpr float kFollowerKeepDistance = 5120.0f;
    std::int64_t g_followerListNs = 0;
    // Followers without a supported body give their place to others. Tried again after this time: outfits change.
    constexpr std::int64_t kFollowerNoBodyNs = 120'000'000'000;
    std::unordered_map<RE::FormID, std::int64_t> g_followersWithoutBody;  // since when

    void DropFollower(const std::shared_ptr<ActorTrack>& track, const char* reason)
    {
        TrackScope scope(track);
        SKSE::log::info("[HCBF][FOLLOWER] no longer followed: {}", reason);
        ResetCurrentTrack();
    }

    void RefreshFollowerList()
    {
        struct Candidate {
            RE::NiPointer<RE::Actor> actor;
            RE::ActorHandle handle;
            float distance;
            bool tracked;
            bool withoutBody;
        };
        const auto now = SteadyNowNs();
        std::erase_if(g_followersWithoutBody, [now](const auto& entry) { return now - entry.second >= kFollowerNoBodyNs; });
        std::vector<Candidate> candidates;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* lists = RE::ProcessLists::GetSingleton();
        if (g_runtimeOptions.followFollowers && g_runtimeOptions.maxFollowers != 0 && player && lists) {
            const auto origin = player->GetPosition();
            for (const auto& handle : lists->highActorHandles) {
                auto actor = handle.get();
                if (!actor || actor.get() == player || !actor->IsPlayerTeammate() || actor->IsDead() || !actor->Get3D())
                    continue;
                const auto* base = actor->GetActorBase();
                if (!base || base->GetSex() != RE::SEX::kFemale)
                    continue;
                const bool tracked = std::any_of(g_followerTracks.begin(), g_followerTracks.end(),
                    [&](const auto& track) { return track->formId.load() == actor->GetFormID(); });
                const float distance = origin.GetDistance(actor->GetPosition());
                if (distance <= (tracked ? kFollowerKeepDistance : kFollowerNewDistance))
                    candidates.push_back({actor, handle, distance, tracked, g_followersWithoutBody.contains(actor->GetFormID())});
            }
        }
        // Those already followed stay, so that the limit does not make two followers take turns.
        std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
            if (a.withoutBody != b.withoutBody)
                return b.withoutBody;
            return a.tracked != b.tracked ? a.tracked : a.distance < b.distance;
        });
        std::unordered_set<RE::FormID> nearby;
        for (const auto& candidate : candidates)
            nearby.insert(candidate.actor->GetFormID());
        if (candidates.size() > g_runtimeOptions.maxFollowers)
            candidates.resize(g_runtimeOptions.maxFollowers);

        std::erase_if(g_followerTracks, [&](const std::shared_ptr<ActorTrack>& track) {
            if (std::any_of(candidates.begin(), candidates.end(),
                    [&](const Candidate& c) { return c.actor->GetFormID() == track->formId.load(); }))
                return false;
            DropFollower(track, !nearby.contains(track->formId.load()) ? "dismissed, dead, unloaded or too far away" :
                                "no supported body found, another follower takes this place");
            return true;
        });
        for (const auto& candidate : candidates) {
            if (candidate.tracked)
                continue;
            auto track = std::make_shared<ActorTrack>();
            track->formId.store(candidate.actor->GetFormID());
            track->handle = candidate.handle;
            const char* name = candidate.actor->GetDisplayFullName();
            track->logName = "<" + (name && *name ? std::string(name) : std::string("follower")) + "> ";
            g_followerTracks.push_back(track);
            TrackScope scope(track);
            SKSE::log::info("[HCBF][FOLLOWER] found formId={:08X} distance={:.0f}", candidate.actor->GetFormID(), candidate.distance);
        }
    }

    void UpdateFollowers()
    {
        const auto now = SteadyNowNs();
        if (now - g_followerListNs >= kFollowerListIntervalNs) {
            g_followerListNs = now;
            RefreshFollowerList();
        }
        bool scanned = false;  // the full search of an actor copies its meshes: one actor per check
        const auto tracks = g_followerTracks;
        for (const auto& track : tracks) {
            TrackScope scope(track);
            if (!CurrentActor())
                continue;
            if (!track->initialPlayerScanComplete.load(std::memory_order_acquire)) {
                const auto interval = track->emptyScans < kFollowerFastScans ? kFollowerScanIntervalNs : kFollowerIdleScanIntervalNs;
                if (scanned || (track->lastScanNs != 0 && now - track->lastScanNs < interval))
                    continue;
                scanned = true;
                track->lastScanNs = now;
                if (++track->emptyScans >= kFollowerFastScans)
                    g_followersWithoutBody.try_emplace(track->formId.load(), now);
            } else {
                track->emptyScans = 0;
                g_followersWithoutBody.erase(track->formId.load());
            }
            UpdateTrackedActor();
        }
    }
