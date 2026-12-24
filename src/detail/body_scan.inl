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
            for (std::size_t i = 0; i < children.size(); ++i) {
                VisitObject(children[i].get(), visited, seen, sampleBody, sampleAll);
            }
        }
    }

    void ScanPlayerMeshes(bool sampleBody, bool sampleAll)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* root = player ? player->Get3D() : nullptr;
        if (player)
            g_playerFormId.store(player->GetFormID(), std::memory_order_release);
        if (root) {
            std::unordered_set<RE::NiAVObject*> visited;
            std::unordered_set<RE::BSGeometry*> seen;
            VisitObject(root, visited, seen, sampleBody, sampleAll);

            for (auto it = g_shapes.begin(); it != g_shapes.end();) {
                if (!seen.contains(it->first)) {
                    const bool wasWatchedShape = IsWatchedShape(it->second.shapeName);
                    if (wasWatchedShape)
                        SKSE::log::info("[HCBF] watched shape detached; shape='{}'", it->second.shapeName);
                    if (it->first == g_snapshotBodyGeometry) {
                        g_snapshotBodySkin = nullptr;
                        g_snapshotBodyGeometry = nullptr;
                        SetSelectedBodyGeometry(nullptr);
                        g_initialPlayerScanComplete.store(false, std::memory_order_release);
                        if (!g_initialBodyBaselineConfirmed)
                            g_initialBodyCandidateLogged = false;
                        g_snapshotBodyIsPreferred = false;
                        g_bodySnapshot.publish(nullptr);
                        SKSE::log::info("[HCBF] selected Body snapshot invalidated after detach");
                    }
                    it = g_shapes.erase(it);
                } else {
                    ++it;
                }
            }

            // If the selected Body Geometry detached while another tracked Body
            // candidate remains in the current player tree, recover that candidate.
            if (!g_snapshotBodySkin) {
                auto best = g_shapes.end();
                bool bestPreferred = false;
                for (auto it = g_shapes.begin(); it != g_shapes.end(); ++it) {
                    if (!IsBodyShape(it->second.shapeName))
                        continue;
                    const bool preferred = IsPrimaryBodyShape(it->second.shapeName);
                    if (best == g_shapes.end() || (preferred && !bestPreferred)) {
                        best = it;
                        bestPreferred = preferred;
                    }
                }
                if (best != g_shapes.end()) {
                    g_snapshotBodySkin = best->second.skin.get();
                    g_snapshotBodyGeometry = best->first;
                    g_snapshotBodyIsPreferred = bestPreferred;
                    SetSelectedBodyGeometry(best->second.geometry);
                    g_bodySnapshot.publish(nullptr);
                    // The first discovered live Body remains provisional until
                    // the morph owner confirms completion through Papyrus.
                    PublishBodySnapshot(best->second);  // no-op before initial confirmation
                    SKSE::log::info("[HCBF] selected current live Body candidate shape='{}' preferred={} provisional={}",
                                    best->second.shapeName, bestPreferred, !g_initialBodyBaselineConfirmed);
                } else {
                    // Tells a user (and a bug report) what the unsupported body or outfit calls its shapes.
                    for (const auto& [geometry, state] : g_shapes) {
                        if (state.skin && HasTorsoBones(*state.skin) && ShouldLogWarningOnce("no-body:" + state.shapeName))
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

