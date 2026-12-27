// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: one plain log line per actor that says whether HCBF works, and if not, why.
// Included by main.cpp inside its private namespace, after hair_detect.inl. Reads the tracked state only.

    // A state must last this long before it is logged, so loading, outfit changes and running jobs do not show up.
    constexpr std::int64_t kStatusStableNs = 5'000'000'000;

    // Empty while HCBF is still busy.
    std::string CurrentStatus(RE::Actor* actor)
    {
        if (!Track().selectedBodyGeometry.load(std::memory_order_acquire))
            return std::string("NOT WORKING: no supported body found. HCBF needs a body shape named \"3BA\" (GT SOFTBODY: \"Softbody\" or \"GTC\")") +
                   (g_runtimeOptions.supportBhunp ? " (or \"BaseShape\" for BHUNP)" : "") +
                   " in the worn outfit or body. See [HCBF][BODY] for the name of the current one; if it is based on one of these bodies, add it to Shapes under [Body] in the INI.";
        if (!Track().initialBodyBaselineConfirmed)
            return {};
        if (Track().rebuildRequestFailed)
            return Track().rebuildRequestFailures < kRebuildFastRetries ? std::string() :
                "NOT WORKING: FSMP's Papyrus function DynamicHDT.ResetPhysics cannot be called. Scripts\\DynamicHDT.pex is missing, or another MOD overwrites it with an old one. Install FSMP with its Scripts folder.";

        if (const auto since = Track().rebuildWaitingSinceNs.load(std::memory_order_acquire); since != 0)
            return SteadyNowNs() - since < kStatusStableNs ? std::string() :
                "WAITING: Papyrus is busy (too many scripts) and has not run the physics rebuild yet. The console command \"smp reset\" applies the change at once.";

        if (Track().rebuildTargets.empty()) {
            if (Track().hairDetectJobActive.load(std::memory_order_acquire))
                return {};
            const auto sources = PlayerHairSources(actor);
            const bool smp = std::any_of(sources.begin(), sources.end(), [](const HairSource& source) { return !source.xmlPaths.empty(); });
            return smp ? "NOT WORKING: the SMP hair or wig has no body collision mesh that HCBF can use. See [HCBF][DETECT] for the shapes that were examined." :
                         "NOTHING TO DO: no SMP hair or SMP wig found.";
        }

        const auto body = Track().bodySnapshot.acquire();
        if (!body || Track().rebuildJobActive.load(std::memory_order_acquire))
            return {};
        std::vector<std::string> followed;
        bool failed = false;
        for (const auto& target : Track().rebuildTargets) {
            if (target.disabled || !target.capture) {
                failed = true;
                continue;
            }
            if (target.appliedRevision != body->revision)
                return {};
            const auto& name = target.capture->bodyName;
            if (!Track().rebuildMappings.contains(name))
                failed = true;
            else if (std::find(followed.begin(), followed.end(), name) == followed.end())
                followed.push_back(name);
        }
        if (followed.empty())
            return failed ? "NOT WORKING: the hair's collision mesh was found but could not be used. See the warnings above." : "";
        std::sort(followed.begin(), followed.end());
        std::string names;
        for (const auto& name : followed)
            names += (names.empty() ? "'" : ", '") + name + "'";
        return "OK: the hair collision follows the body (" + names + ").";
    }

    // Everything on the head and in the hair slots, for a report about hair without a usable collision mesh.
    void LogHairShapes(RE::Actor* actor)
    {
        for (const auto& source : PlayerHairSources(actor)) {
            std::string shapes;
            for (auto* geometry : source.shapes) {
                const auto* skin = SkinWithPartition(geometry);
                shapes += (shapes.empty() ? "'" : ", '") + OriginalShapeName(source, geometry) + "' (" +
                          std::to_string(skin ? skin->skinPartition->vertexCount : 0) + ")";
            }
            SKSE::log::info("[HCBF][DETECT] {}: shapes (vertices) {}; xml '{}'", source.wig ? "worn in a hair slot" : "on the head",
                            shapes.empty() ? "none" : shapes, source.xmlKey);
        }
    }

    // Called at the end of every check of an actor (UI-task thread).
    void UpdateStatus(RE::Actor* actor)
    {
        auto status = CurrentStatus(actor);
        const auto now = SteadyNowNs();
        if (status != Track().statusCandidate) {
            Track().statusCandidate = std::move(status);
            Track().statusSinceNs = now;
            return;
        }
        if (Track().statusCandidate.empty() || Track().statusCandidate == Track().statusLogged || now - Track().statusSinceNs < kStatusStableNs)
            return;
        Track().statusLogged = Track().statusCandidate;
        SKSE::log::info("[HCBF][STATUS] {}{}", IsPlayerTrack() ? "player: " : "", Track().statusLogged);
        if (Track().rebuildTargets.empty())
            LogHairShapes(actor);
        FlushLog();
    }

    // Once, when the game's data is loaded: FSMP has introduced itself by then.
    void LogStartupStatus()
    {
        if (g_fsmpInterface.load(std::memory_order_acquire))
            SKSE::log::info("[HCBF][STATUS] ready. A line for the player and for each follower comes a few seconds after a save is loaded. If none comes, nobody near you wears anything with SMP physics, or SMP is turned off.");
        else
            SKSE::log::error("[HCBF][STATUS] NOT WORKING: no connection to FSMP. Install FSMP - Faster HDT-SMP 4.1.1 or later.");
        FlushLog();
    }
