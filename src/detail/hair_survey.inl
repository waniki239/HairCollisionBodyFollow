// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: survey build only. Log-only; changes nothing in the game.
// Included by main.cpp inside its private namespace, after collision_rebuild.inl.
//
// Lists every shape on the player's face node once per session, with the data needed to choose rules for finding body
// collision meshes automatically: bones, bind-space difference to the Body, distance to the unmorphed and the current
// Body surface, and the shape blocks of the hair's FSMP XML.

    struct SurveyShape {
        std::string name;
        std::vector<Vec3> raw;      // sampled authored positions
        std::vector<Vec3> aligned;  // the same points in the Body's bind space
        bool hasShared{false};
    };

    std::string g_surveySignature;  // UI-task thread only, like everything below
    std::int64_t g_surveyChangedNs = 0;
    bool g_surveyDone = false;
    std::unordered_set<std::string> g_surveySeenShapes;
    std::unordered_set<std::string> g_surveySeenXml;
    constexpr std::size_t kSurveySamples = 1500;

    std::string SurveyDistances(const std::vector<Vec3>& points, BodyTriangleSpatialGrid& grid, const std::vector<Vec3>& surface,
                                const std::vector<Triangle>& triangles, std::uint32_t& stamp)
    {
        std::vector<float> distances;
        for (const auto& point : points) {
            ClosestTrianglePoint closest{};
            std::uint32_t triangle = 0;
            if (IsFiniteVec3(point) && grid.FindClosest(point, surface, triangles, ++stamp, closest, triangle))
                distances.push_back(std::sqrt(closest.distanceSquared));
        }
        if (distances.empty())
            return "none";
        std::sort(distances.begin(), distances.end());
        const auto at = [&](double q) { return distances[static_cast<std::size_t>(q * (distances.size() - 1))]; };
        const auto within = [&](float limit) {
            return 100.0 * static_cast<double>(std::upper_bound(distances.begin(), distances.end(), limit) - distances.begin()) /
                static_cast<double>(distances.size());
        };
        return std::format("median={:.3f} p75={:.3f} p95={:.3f} max={:.3f} within1={:.0f}% within3={:.0f}%",
                           at(0.5), at(0.75), at(0.95), distances.back(), within(1.0f), within(3.0f));
    }

    void SurveyXml(RE::BSGeometry* geometry)
    {
        auto* fmd = geometry->GetExtraData<RE::BSFaceGenModelExtraData>("FMD");
        if (!fmd || !fmd->m_model || !fmd->m_model->modelMeshData || !fmd->m_model->modelMeshData->faceNode) {
            SKSE::log::info("[HCBF][SURVEY]   xml: no original head-part model (FMD)");
            return;
        }
        RE::NiNode* node = fmd->m_model->modelMeshData->faceNode.get();
        auto* extra = node->GetExtraData<RE::NiStringExtraData>("HDT Skinned Mesh Physics Object");
        if (!extra || !extra->value || !*extra->value) {
            SKSE::log::info("[HCBF][SURVEY]   xml: none");
            return;
        }
        std::string path = extra->value;
        std::replace(path.begin(), path.end(), '/', '\\');
        std::string lower = path;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower.starts_with("data\\"))
            path.erase(0, 5);
        SKSE::log::info("[HCBF][SURVEY]   xml: '{}'", path);
        if (!g_surveySeenXml.insert(lower).second)
            return;
        std::vector<std::uint8_t> bytes;
        std::string error;
        if (!ReadGameResourceBytes(path, bytes, error)) {
            SKSE::log::warn("[HCBF][SURVEY]   xml could not be read: {}", error);
            return;
        }
        std::string text(bytes.begin(), bytes.end());
        for (auto begin = text.find("<!--"); begin != std::string::npos; begin = text.find("<!--", begin)) {
            const auto end = text.find("-->", begin);
            text.erase(begin, end == std::string::npos ? std::string::npos : end + 3 - begin);
        }
        for (const std::string tag : {"per-triangle-shape", "per-vertex-shape"}) {
            for (auto begin = text.find("<" + tag); begin != std::string::npos; begin = text.find("<" + tag, begin + 1)) {
                const auto end = text.find("</" + tag, begin);
                std::string block;
                for (const unsigned char c : text.substr(begin, end == std::string::npos ? 600 : end - begin)) {
                    if (std::isspace(c)) {
                        if (!block.empty() && block.back() != ' ')
                            block.push_back(' ');
                    } else {
                        block.push_back(static_cast<char>(c));
                    }
                    if (block.size() >= 600)
                        break;
                }
                SKSE::log::info("[HCBF][SURVEY]     {}", block);
            }
        }
    }

    // Called from UpdateRebuildTargets. Runs once each time the set of face shapes changes and has settled.
    void SurveyPlayerHair(RE::PlayerCharacter* player)
    {
        auto* face = player->GetFaceNodeSkinned();
        if (!face)
            return;
        std::vector<RE::BSGeometry*> shapes;
        std::string signature;
        const auto& children = face->GetChildren();
        for (std::size_t i = 0; i < children.size(); ++i) {
            auto* geometry = children[i] ? children[i]->AsGeometry() : nullptr;
            if (!geometry)
                continue;
            shapes.push_back(geometry);
            signature += std::string(geometry->name.c_str()) + "|";
        }
        const auto now = SteadyNowNs();
        if (signature != g_surveySignature) {
            g_surveySignature = signature;
            g_surveyChangedNs = now;
            g_surveyDone = false;
        }
        auto bodyGuard = g_bodySnapshot.acquire();
        auto body = g_selectedBodyGeometryRef;
        if (g_surveyDone || shapes.empty() || now - g_surveyChangedNs < 1'000'000'000 || !bodyGuard || !body)
            return;
        auto bodySkin = body->GetGeometryRuntimeData().skinInstance;
        if (!bodySkin || !bodySkin->skinData || !bodySkin->bones)
            return;
        g_surveyDone = true;

        std::unordered_map<std::string, RE::NiTransform> bodyBones;
        for (std::uint32_t i = 0; i < bodySkin->skinData->GetBoneCount(); ++i) {
            if (auto* bone = bodySkin->bones[i])
                bodyBones.emplace(bone->name.c_str(), bodySkin->skinData->GetBoneDataSkinToBone(i));
        }

        SKSE::log::info("[HCBF][SURVEY] ===== face shapes: {}", signature);
        auto samples = std::make_shared<std::vector<SurveyShape>>();
        for (auto* geometry : shapes) {
            SurveyShape shape;
            shape.name = geometry->name.c_str();
            auto skin = geometry->GetGeometryRuntimeData().skinInstance;
            if (!skin || !skin->skinData || !skin->bones || !skin->skinPartition)
                continue;
            const auto vertexCount = skin->skinPartition->vertexCount;
            if (!g_surveySeenShapes.insert(shape.name + "#" + std::to_string(vertexCount)).second)
                continue;

            std::vector<Vec3> positions;
            const auto target = std::find_if(g_rebuildTargets.begin(), g_rebuildTargets.end(),
                [&](const RebuildTarget& t) { return t.geometry.get() == geometry && t.capture; });
            if (target != g_rebuildTargets.end()) {
                positions = target->capture->positions;  // authored, not the deformed mesh
            } else {
                RebuildMeshLock lock(geometry, *skin);
                if (!ReadRebuildPositions(geometry, skin->skinPartition.get(), positions))
                    positions.clear();
            }

            std::string bones;
            std::size_t shared = 0;
            float maxShift = 0.0f;
            RE::NiTransform toBody;
            const auto boneCount = skin->skinData->GetBoneCount();
            for (std::uint32_t i = 0; i < boneCount; ++i) {
                auto* bone = skin->bones[i];
                const std::string boneName = bone ? bone->name.c_str() : "(null)";
                if (i < 60)
                    bones += (i ? ", " : "") + boneName;
                const auto it = bodyBones.find(boneName);
                if (!bone || it == bodyBones.end())
                    continue;
                const auto relative = it->second.Invert() * skin->skinData->GetBoneDataSkinToBone(i);
                if (shared++ == 0)
                    toBody = relative;
                maxShift = std::max(maxShift, relative.translate.GetDistance(toBody.translate));
            }
            shape.hasShared = shared != 0;

            Vec3 low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
            const auto step = std::max<std::size_t>(1, positions.size() / kSurveySamples);
            for (std::size_t i = 0; i < positions.size(); ++i) {
                const auto& p = positions[i];
                low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
                if (i % step != 0)
                    continue;
                const auto q = toBody * RE::NiPoint3{p.x, p.y, p.z};
                shape.raw.push_back(p);
                shape.aligned.push_back({q.x, q.y, q.z});
            }
            SKSE::log::info("[HCBF][SURVEY] shape='{}' vertices={} dynamic={} hidden={} supportedNow={} box=({:.1f},{:.1f},{:.1f})..({:.1f},{:.1f},{:.1f})",
                            shape.name, vertexCount, RebuildDynamicData(geometry) != nullptr,
                            geometry->GetFlags().any(RE::NiAVObject::Flag::kHidden),
                            IsSupportedHairCollisionShape(shape.name), low.x, low.y, low.z, high.x, high.y, high.z);
            SKSE::log::info("[HCBF][SURVEY]   bones={} sharedWithBody={} toBody: move=({:.3f},{:.3f},{:.3f}) scale={:.3f} rotDiag=({:.3f},{:.3f},{:.3f}) maxShift={:.3f} [{}]",
                            boneCount, shared, toBody.translate.x, toBody.translate.y, toBody.translate.z, toBody.scale,
                            toBody.rotate.entry[0][0], toBody.rotate.entry[1][1], toBody.rotate.entry[2][2], maxShift, bones);
            SurveyXml(geometry);
            if (!shape.raw.empty())
                samples->push_back(std::move(shape));
        }
        FlushLog();
        if (samples->empty())
            return;
        try {
            std::thread([samples, bodyGuard = std::move(bodyGuard)] {
                try {
                    const auto& body = *bodyGuard.get();
                    BodyTriangleSpatialGrid rest(body.baseline, body.triangles);
                    BodyTriangleSpatialGrid live(body.positions, body.triangles);
                    std::uint32_t restStamp = 0, liveStamp = 0;
                    for (const auto& shape : *samples) {
                        SKSE::log::info("[HCBF][SURVEY] distance shape='{}' raw/unmorphed: {}", shape.name,
                                        SurveyDistances(shape.raw, rest, body.baseline, body.triangles, restStamp));
                        if (!shape.hasShared)
                            continue;
                        SKSE::log::info("[HCBF][SURVEY] distance shape='{}' aligned/unmorphed: {}", shape.name,
                                        SurveyDistances(shape.aligned, rest, body.baseline, body.triangles, restStamp));
                        SKSE::log::info("[HCBF][SURVEY] distance shape='{}' aligned/current: {}", shape.name,
                                        SurveyDistances(shape.aligned, live, body.positions, body.triangles, liveStamp));
                    }
                    SKSE::log::info("[HCBF][SURVEY] ===== done (bodyRest={})", body.baselineIsRest);
                } catch (const std::exception& e) {
                    SKSE::log::error("[HCBF][SURVEY] failed: {}", e.what());
                }
                FlushLog();
            }).detach();
        } catch (const std::exception& e) {
            SKSE::log::error("[HCBF][SURVEY] unable to start: {}", e.what());
        }
    }
