// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.

    void LogUnsupportedBody(RE::Actor* actor);  // hair_detect.inl

    void ScanPlayerMeshes(bool sampleBody, bool sampleAll)
    {
        auto* player = CurrentActor();
        auto* root = player ? player->Get3D() : nullptr;
        if (player)
            Track().formId.store(player->GetFormID(), std::memory_order_release);
        if (root) {
            std::unordered_set<RE::BSGeometry*> seen;
            WalkTree(root, [&](RE::NiAVObject* object) {
                if (auto* geometry = object->AsGeometry())
                    InspectGeometry(geometry, seen, sampleBody, sampleAll);
                return false;
            });

            for (auto it = Track().shapes.begin(); it != Track().shapes.end();) {
                if (!seen.contains(it->first)) {
                    const bool wasWatchedShape = IsWatchedShape(it->second.shapeName);
                    if (wasWatchedShape)
                        SKSE::log::info("[HCBF] watched shape detached; shape='{}'", it->second.shapeName);
                    if (it->first == Track().snapshotBodyGeometry) {
                        Track().snapshotBodySkin = nullptr;
                        Track().snapshotBodyGeometry = nullptr;
                        SetSelectedBodyGeometry(nullptr);
                        Track().initialPlayerScanComplete.store(false, std::memory_order_release);
                        if (!Track().initialBodyBaselineConfirmed)
                            Track().initialBodyCandidateLogged = false;
                        Track().snapshotBodyIsPreferred = false;
                        Track().bodySnapshot.publish(nullptr);
                        SKSE::log::info("[HCBF] selected Body snapshot invalidated after detach");
                    }
                    it = Track().shapes.erase(it);
                } else {
                    ++it;
                }
            }

            // If the selected Body Geometry detached while another tracked Body
            // candidate remains in the current player tree, recover that candidate.
            if (!Track().snapshotBodySkin) {
                auto best = Track().shapes.end();
                bool bestPreferred = false;
                for (auto it = Track().shapes.begin(); it != Track().shapes.end(); ++it) {
                    if (!IsBodyShape(it->second.shapeName))
                        continue;
                    const bool preferred = IsPrimaryBodyShape(it->second.shapeName);
                    if (best == Track().shapes.end() || (preferred && !bestPreferred)) {
                        best = it;
                        bestPreferred = preferred;
                    }
                }
                if (best != Track().shapes.end()) {
                    Track().snapshotBodySkin = best->second.skin.get();
                    Track().snapshotBodyGeometry = best->first;
                    Track().snapshotBodyIsPreferred = bestPreferred;
                    SetSelectedBodyGeometry(best->second.geometry);
                    Track().bodySnapshot.publish(nullptr);
                    // The first discovered live Body remains provisional until
                    // the morph owner confirms completion through Papyrus.
                    PublishBodySnapshot(best->second);  // no-op before initial confirmation
                    SKSE::log::info("[HCBF] selected current live Body candidate shape='{}' preferred={} provisional={}",
                                    best->second.shapeName, bestPreferred, !Track().initialBodyBaselineConfirmed);
                } else {
                    LogUnsupportedBody(player);
                }
            }
        } else if (g_scanCount == 0) {
            SKSE::log::info("[HCBF] player 3D unavailable during the Body update notification");
        }

        ++g_scanCount;
    }

