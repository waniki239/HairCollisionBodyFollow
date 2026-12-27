// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: included by main.cpp inside its private namespace.

    void VisitObject(RE::NiAVObject* object,
                     std::unordered_set<RE::NiAVObject*>& visited,
                     std::unordered_set<RE::BSGeometry*>& seen,
                     bool sampleBody,
                     bool sampleAll)
    {
        if (!object || !visited.insert(object).second) {
            return;
        }

        if (auto* geometry = object->AsGeometry()) {
            InspectGeometry(geometry, seen, sampleBody, sampleAll);
        }

        if (auto* node = object->AsNode()) {
            const auto& children = node->GetChildren();
            for (std::size_t i = 0; i < ChildSlots(children); ++i) {
                VisitObject(children[i].get(), visited, seen, sampleBody, sampleAll);
            }
        }
    }

    void ScanPlayerMeshes(bool sampleBody, bool sampleAll)
    {
        auto* player = CurrentActor();
        auto* root = player ? player->Get3D() : nullptr;
        if (player)
            Track().formId.store(player->GetFormID(), std::memory_order_release);
        if (root) {
            std::unordered_set<RE::NiAVObject*> visited;
            std::unordered_set<RE::BSGeometry*> seen;
            VisitObject(root, visited, seen, sampleBody, sampleAll);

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
                    // Tells a user (and a bug report) what the unsupported body or outfit calls its shapes.
                    // RaceMenu overlays only copy the body, and they can outlive its bones for a moment.
                    const LiveNodes live(player);
                    for (const auto& [geometry, state] : Track().shapes) {
                        if (state.shapeName.find("Ovl") != std::string::npos)
                            continue;
                        if (state.skin && HasTorsoBones(*state.skin, &live) && ShouldLogWarningOnce("no-body:" + state.shapeName))
                            SKSE::log::info("[HCBF][BODY] no supported body shape worn; torso shape found: '{}' vertices={}",
                                            state.shapeName, state.vertices.size());
                    }
                }
            }
        } else if (g_scanCount == 0) {
            SKSE::log::info("[HCBF] player 3D unavailable during the Body update notification");
        }

        ++g_scanCount;
    }

