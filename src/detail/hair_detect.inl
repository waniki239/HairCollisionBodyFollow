// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: finds the body collision mesh of the player's hair without knowing its name.
// Included by main.cpp inside its private namespace, after collision_rebuild.inl.
//
// Only shapes on the player's face node are examined (RaceMenu hair; wigs are equipment and hang elsewhere):
//   1. bones:    at least 80 % of its bones are body bones. Hair hangs on the head and its own physics bones.
//   2. XML:      the hair's FSMP XML lists it as a per-triangle-shape (a surface others collide with).
//   3. distance: at least 90 % of its vertices lie within 6 units (3 with FitToBody=0) of the unmorphed Body.
// Every shape is judged once per session and hair XML (and again if the Body mesh changes after a failed distance
// test). The XML is part of the key because different hairs may use the same shape name and vertex count.

    enum class HairVerdict { kRejected, kPending, kTooFar, kAccepted };

    struct HairDetection {
        HairVerdict verdict{HairVerdict::kRejected};
        std::size_t bodyVertices{0};  // Body mesh the distance test ran against
    };

    struct HairCandidate {
        std::string key;
        std::string name;
        std::string bones;
        std::string xml;
        std::vector<Vec3> points;
    };

    struct HairDistance {
        std::string key;
        std::string name;
        bool accepted{false};
    };

    // UI-task thread only, except the flag.
    std::unordered_map<std::string, HairDetection> g_hairDetections;
    std::unordered_map<std::string, std::vector<std::string>> g_hairXmlShapes;  // path -> per-triangle-shape names
    std::atomic_bool g_hairDetectJobActive{false};

    constexpr double kDetectBoneShare = 0.8;
    constexpr std::uint32_t kDetectMinBones = 3;
    constexpr float kDetectDistance = 3.0f;
    constexpr float kDetectDistanceWithFit = 6.0f;  // a mesh built for another body shape is fitted afterwards
    constexpr double kDetectNearShare = 0.9;
    constexpr std::size_t kDetectSamples = 1500;

    std::string LowerCase(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return value;
    }

    bool ContainsName(const std::vector<std::string>& lowerNames, std::string_view name)
    {
        return std::find(lowerNames.begin(), lowerNames.end(), LowerCase(std::string(name))) != lowerNames.end();
    }

    bool IsExcludedHairShape(std::string_view name)
    {
        return ContainsName(g_runtimeOptions.excludedHairShapes, name);
    }

    std::string HairDetectionKey(const std::string& xmlKey, const std::string& name, std::uint32_t vertexCount)
    {
        return xmlKey + name + "#" + std::to_string(vertexCount);
    }

    RE::NiSkinInstance* SkinWithPartition(RE::BSGeometry* geometry)
    {
        auto* skin = geometry->GetGeometryRuntimeData().skinInstance.get();
        return skin && skin->skinData && skin->bones && skin->skinPartition ? skin : nullptr;
    }

    std::vector<RE::BSGeometry*> PlayerFaceShapes(RE::PlayerCharacter* player)
    {
        std::vector<RE::BSGeometry*> out;
        if (auto* face = player->GetFaceNodeSkinned()) {
            const auto& children = face->GetChildren();
            for (std::size_t i = 0; i < children.size(); ++i) {
                if (auto* geometry = children[i] ? children[i]->AsGeometry() : nullptr)
                    out.push_back(geometry);
            }
        }
        return out;
    }

    // FSMP XML files attached to the head parts: lower case, relative to Data, sorted. The collision mesh can be a head
    // part of its own without an XML, so the files of all face shapes count.
    std::vector<std::string> HairXmlPaths(const std::vector<RE::BSGeometry*>& shapes)
    {
        std::vector<std::string> paths;
        for (auto* geometry : shapes) {
            auto* fmd = geometry->GetExtraData<RE::BSFaceGenModelExtraData>("FMD");
            if (!fmd || !fmd->m_model || !fmd->m_model->modelMeshData || !fmd->m_model->modelMeshData->faceNode)
                continue;
            auto* extra = fmd->m_model->modelMeshData->faceNode->GetExtraData<RE::NiStringExtraData>("HDT Skinned Mesh Physics Object");
            if (!extra || !extra->value || !*extra->value)
                continue;
            std::string path = LowerCase(extra->value);
            std::replace(path.begin(), path.end(), '/', '\\');
            if (path.starts_with("data\\"))
                path.erase(0, 5);
            paths.push_back(std::move(path));
        }
        std::sort(paths.begin(), paths.end());
        paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
        return paths;
    }

    std::string HairXmlKey(const std::vector<std::string>& paths)
    {
        std::string key;
        for (const auto& path : paths)
            key += path + "|";
        return key;
    }

    // Shapes on the face node to deform: named in the INI, KS Hairdos SMP, or found by the tests below.
    void CollectDetectedHairShapes(RE::PlayerCharacter* player, std::vector<RE::BSGeometry*>& out)
    {
        const auto shapes = PlayerFaceShapes(player);
        const auto xmlKey = HairXmlKey(HairXmlPaths(shapes));
        for (auto* geometry : shapes) {
            const std::string name = geometry->name.c_str();
            if (name.empty() || IsExcludedHairShape(name) || std::find(out.begin(), out.end(), geometry) != out.end())
                continue;
            bool use = ContainsName(g_runtimeOptions.includedHairShapes, name) || name.starts_with("VirtualHairCollision");
            if (!use && g_runtimeOptions.autoDetectHair) {
                if (const auto* skin = SkinWithPartition(geometry)) {
                    const auto it = g_hairDetections.find(HairDetectionKey(xmlKey, name, skin->skinPartition->vertexCount));
                    use = it != g_hairDetections.end() && it->second.verdict == HairVerdict::kAccepted;
                }
            }
            if (use)
                out.push_back(geometry);
        }
    }

    // A standard skeleton bone below the head. FSMP renames the hair's own bones to "hdtSSEPhysics_...".
    bool IsBodyBone(std::string_view name)
    {
        if (name.starts_with("NPC "))
            return name.find("[Head]") == std::string_view::npos && name.find("[Root]") == std::string_view::npos;
        return name.starts_with("L Breast") || name.starts_with("R Breast");
    }

    std::vector<std::string> ParsePerTriangleShapes(std::string text)
    {
        for (auto begin = text.find("<!--"); begin != std::string::npos; begin = text.find("<!--", begin)) {
            const auto end = text.find("-->", begin);
            text.erase(begin, end == std::string::npos ? std::string::npos : end + 3 - begin);
        }
        std::vector<std::string> names;
        constexpr std::string_view tag = "<per-triangle-shape";
        for (auto begin = text.find(tag); begin != std::string::npos; begin = text.find(tag, begin + tag.size())) {
            const auto after = begin + tag.size();
            const auto end = text.find('>', after);
            if (end == std::string::npos)
                break;
            if (!std::isspace(static_cast<unsigned char>(text[after])))
                continue;  // per-triangle-shape-default
            const auto attribute = text.find("name", after);
            const auto open = attribute < end ? text.find_first_of("\"'", attribute) : std::string::npos;
            const auto close = open < end ? text.find(text[open], open + 1) : std::string::npos;
            if (close < end)
                names.push_back(LowerCase(text.substr(open + 1, close - open - 1)));
        }
        return names;
    }

    // per-triangle-shape names of every XML attached to the hair. False when no XML could be read.
    bool ReadHairXmlShapes(const std::vector<std::string>& paths, std::vector<std::string>& names)
    {
        bool any = false;
        for (const auto& path : paths) {
            auto it = g_hairXmlShapes.find(path);
            if (it == g_hairXmlShapes.end()) {
                std::vector<std::uint8_t> bytes;
                std::string error;
                if (!ReadGameResourceBytes(path, bytes, error)) {
                    if (ShouldLogWarningOnce("hair-xml:" + path))
                        SKSE::log::warn("[HCBF][DETECT] unable to read the hair XML '{}': {}", path, error);
                    continue;
                }
                it = g_hairXmlShapes.emplace(path, ParsePerTriangleShapes(std::string(bytes.begin(), bytes.end()))).first;
            }
            any = true;
            names.insert(names.end(), it->second.begin(), it->second.end());
        }
        return any;
    }

    HairDistance MeasureHairCandidate(const HairCandidate& candidate, const BodyDeformationSnapshot& body,
                                      BodyTriangleSpatialGrid& grid, std::uint32_t& stamp)
    {
        std::vector<float> distances;
        for (const auto& point : candidate.points) {
            ClosestTrianglePoint closest{};
            std::uint32_t triangle = 0;
            if (grid.FindClosest(point, body.baseline, body.triangles, ++stamp, closest, triangle))
                distances.push_back(std::sqrt(closest.distanceSquared));
        }
        HairDistance out{candidate.key, candidate.name, false};
        if (distances.empty())
            return out;
        std::sort(distances.begin(), distances.end());
        const float limit = g_runtimeOptions.fitHairToBody ? kDetectDistanceWithFit : kDetectDistance;
        const auto nearCount = std::upper_bound(distances.begin(), distances.end(), limit) - distances.begin();
        const double share = static_cast<double>(nearCount) / static_cast<double>(candidate.points.size());
        out.accepted = share >= kDetectNearShare;
        SKSE::log::info("[HCBF][DETECT] shape='{}' bodyBones={} xml={} near={:.0f}% medianDistance={:.3f} -> {}",
                        candidate.name, candidate.bones, candidate.xml, share * 100.0, distances[distances.size() / 2],
                        out.accepted ? "body collision, followed" : "not close enough to the Body, ignored");
        return out;
    }

    void DetectHairCollisions(RE::PlayerCharacter* player)
    {
        if (!g_runtimeOptions.autoDetectHair || g_hairDetectJobActive.load(std::memory_order_acquire))
            return;
        auto bodyGuard = g_bodySnapshot.acquire();
        if (!bodyGuard || bodyGuard->baseline.empty() || bodyGuard->triangles.empty())
            return;
        const auto bodyVertices = bodyGuard->baseline.size();

        const auto shapes = PlayerFaceShapes(player);
        const auto xmlPaths = HairXmlPaths(shapes);
        const auto xmlKey = HairXmlKey(xmlPaths);
        std::vector<HairCandidate> candidates;
        std::vector<std::string> xmlNames;
        bool xmlRead = false, xmlFound = false;
        for (auto* geometry : shapes) {
            const std::string name = geometry->name.c_str();
            auto* skin = SkinWithPartition(geometry);
            if (name.empty() || !skin || IsListedHairCollisionShape(name) || name.starts_with("VirtualHairCollision") ||
                IsExcludedHairShape(name) || ContainsName(g_runtimeOptions.includedHairShapes, name))
                continue;
            const auto key = HairDetectionKey(xmlKey, name, skin->skinPartition->vertexCount);
            if (const auto it = g_hairDetections.find(key); it != g_hairDetections.end() &&
                !(it->second.verdict == HairVerdict::kTooFar && it->second.bodyVertices != bodyVertices))
                continue;

            auto& detection = g_hairDetections[key];
            detection = {HairVerdict::kRejected, bodyVertices};
            const auto boneCount = skin->skinData->GetBoneCount();
            std::uint32_t bodyBones = 0;
            for (std::uint32_t i = 0; i < boneCount; ++i)
                bodyBones += skin->bones[i] && IsBodyBone(skin->bones[i]->name.c_str());
            if (bodyBones < kDetectMinBones || bodyBones < kDetectBoneShare * boneCount)
                continue;

            if (!xmlRead) {
                xmlFound = ReadHairXmlShapes(xmlPaths, xmlNames);
                xmlRead = true;
            }
            if (xmlFound && !ContainsName(xmlNames, name)) {
                SKSE::log::info("[HCBF][DETECT] shape='{}' bodyBones={}/{} is no per-triangle-shape in the hair XML, ignored",
                                name, bodyBones, boneCount);
                continue;
            }

            HairCandidate candidate{key, name, std::to_string(bodyBones) + "/" + std::to_string(boneCount),
                                    xmlFound ? "yes" : "not found", {}};
            std::vector<Vec3> positions;
            // A mesh HCBF has already deformed is judged by its authored positions.
            const auto target = std::find_if(g_rebuildTargets.begin(), g_rebuildTargets.end(), [&](const RebuildTarget& t) {
                return t.geometry.get() == geometry && t.skin.get() == skin && t.capture;
            });
            if (target != g_rebuildTargets.end()) {
                positions = target->capture->positions;
            } else {
                RebuildMeshLock lock(geometry, *skin);
                if (!ReadRebuildPositions(geometry, skin->skinPartition.get(), positions)) {
                    SKSE::log::warn("[HCBF][DETECT] shape='{}' has an unexpected vertex layout, ignored", name);
                    continue;
                }
            }
            const auto step = std::max<std::size_t>(1, positions.size() / kDetectSamples);
            for (std::size_t i = 0; i < positions.size(); i += step)
                candidate.points.push_back(positions[i]);
            detection.verdict = HairVerdict::kPending;
            candidates.push_back(std::move(candidate));
        }
        if (candidates.empty())
            return;

        // The distance test runs on a worker; the verdicts are used by the next check (about 250 ms later).
        const auto finish = [bodyVertices](const std::vector<std::string>& keys, const std::vector<HairDistance>& results) {
            for (const auto& key : keys) {
                const auto it = std::find_if(results.begin(), results.end(), [&](const HairDistance& r) { return r.key == key; });
                g_hairDetections[key] = {it != results.end() && it->accepted ? HairVerdict::kAccepted : HairVerdict::kTooFar, bodyVertices};
            }
            g_hairDetectJobActive.store(false, std::memory_order_release);
        };
        std::vector<std::string> keys;
        for (const auto& candidate : candidates)
            keys.push_back(candidate.key);
        g_hairDetectJobActive.store(true, std::memory_order_release);
        try {
            std::thread([candidates = std::move(candidates), bodyGuard = std::move(bodyGuard), keys, finish] {
                auto results = std::make_shared<std::vector<HairDistance>>();
                try {
                    const auto& body = *bodyGuard.get();
                    BodyTriangleSpatialGrid grid(body.baseline, body.triangles);
                    std::uint32_t stamp = 0;
                    for (const auto& candidate : candidates)
                        results->push_back(MeasureHairCandidate(candidate, body, grid, stamp));
                } catch (const std::exception& e) {
                    SKSE::log::error("[HCBF][DETECT] distance test failed: {}", e.what());
                } catch (...) {
                    SKSE::log::error("[HCBF][DETECT] distance test failed with an unknown exception");
                }
                if (const auto* tasks = SKSE::GetTaskInterface())
                    tasks->AddUITask([keys, results, finish] { finish(keys, *results); });
            }).detach();
        } catch (const std::exception& e) {
            SKSE::log::error("[HCBF][DETECT] unable to start the distance test: {}", e.what());
            finish(keys, {});
        }
    }
