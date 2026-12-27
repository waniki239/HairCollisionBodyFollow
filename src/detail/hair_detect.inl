// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: finds the body collision mesh of the player's hair without knowing its name.
// Included by main.cpp inside its private namespace, after collision_rebuild.inl.
//
// Two places are examined: the player's face node (RaceMenu hair) and equipment worn in the hair slots (wigs). A wig's
// collision mesh can be an armor addon of its own (KS Hairdos SMP: slot 41). The Body's own armor addon is never examined,
// because its SMP shapes have similar names ("VirtualBody") and are none of our business.
//   1. bones:    at least 80 % of its bones are body bones. Hair hangs on the head and its own physics bones.
//   2. XML:      the hair's FSMP XML lists it as a per-triangle-shape (a surface others collide with).
//   3. distance: at least 90 % of its vertices lie within 6 units (3 with FitToBody=0) of the unmorphed Body.
// Wigs must also pass two more tests, so that hoods and helmets are left alone: an XML must exist, and the shape must be
// invisible (no shader, or alpha 0).
// Every shape is judged once per session and hair XML (and again if the Body mesh changes after a failed distance
// test). The XML is part of the key because different hairs may use the same shape name and vertex count.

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

    // UI-task thread only.
    std::unordered_map<std::string, std::vector<std::string>> g_hairXmlShapes;  // path -> per-triangle-shape names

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

    // RaceMenu can swap the partition while HCBF looks at it, so it is only read under the lock both use, and kept alive.
    RE::NiPointer<RE::NiSkinPartition> SkinPartitionOf(RE::NiSkinInstance& skin)
    {
        SkinLockGuard lock(skin);
        return skin.skinPartition;
    }

    // Shape-wide vertex count, 0 for a shape without a usable skin.
    std::uint32_t SkinVertexCount(RE::BSGeometry* geometry)
    {
        const auto skin = geometry->GetGeometryRuntimeData().skinInstance;
        if (!skin || !skin->skinData || !skin->bones)
            return 0;
        const auto partition = SkinPartitionOf(*skin);
        return partition ? partition->vertexCount : 0;
    }

    // The hair chosen in RaceMenu, or one worn piece of equipment.
    struct HairSource {
        bool wig{false};
        RE::NiPointer<RE::NiAVObject> root;  // wig only
        std::vector<std::string> models;     // wig only: NIF paths, both weight variants
        std::vector<std::string> xmlPaths;
        std::string xmlKey;
        std::vector<RE::BSGeometry*> shapes;
    };

    std::string NormalizeXmlPath(std::string_view value)
    {
        std::string path = LowerCase(std::string(value));
        std::replace(path.begin(), path.end(), '/', '\\');
        if (path.starts_with("data\\"))
            path.erase(0, 5);
        return path;
    }

    std::vector<RE::BSGeometry*> PlayerFaceShapes(RE::Actor* player)
    {
        std::vector<RE::BSGeometry*> out;
        if (auto* face = player->GetFaceNodeSkinned()) {
            ForEachChild(*face, [&](RE::NiAVObject* child) {
                if (auto* geometry = child->AsGeometry())
                    out.push_back(geometry);
            });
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
            paths.push_back(NormalizeXmlPath(extra->value));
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

    const NifWornInfo& WornModelInfo(const std::string& path)
    {
        static std::unordered_map<std::string, NifWornInfo> s_cache;  // by path, empty when unreadable
        auto it = s_cache.find(path);
        if (it == s_cache.end()) {
            NifWornInfo info;
            std::vector<std::uint8_t> bytes;
            std::string error;
            // A missing "_0" / "_1" variant is normal, and so is a circlet or helmet in another NIF format.
            if (ReadGameResourceBytes(path, bytes, error) && !ReadNifWornInfo(bytes.data(), bytes.size(), info, error))
                SKSE::log::info("[HCBF][WIG] '{}' is not examined: {}", path, error);
            it = s_cache.emplace(path, std::move(info)).first;
        }
        return it->second;
    }

    void CollectSkinnedShapes(RE::NiAVObject* root, std::vector<RE::BSGeometry*>& out)
    {
        WalkTree(root, [&](RE::NiAVObject* object) {
            if (auto* geometry = object->AsGeometry(); geometry && geometry->GetGeometryRuntimeData().skinInstance)
                out.push_back(geometry);
            return false;
        });
    }

    std::vector<HairSource> PlayerWigs(RE::Actor* player)
    {
        std::vector<HairSource> out;
        auto* biped = g_runtimeOptions.followWigs ? player->GetActorRuntimeData().biped.get() : nullptr;
        if (!biped)
            return out;
        const auto* base = player->GetActorBase();
        const auto sex = base && base->GetSex() == RE::SEX::kMale ? RE::SEX::kMale : RE::SEX::kFemale;
        const auto& body = biped->objects[RE::BIPED_OBJECTS::kBody];
        for (const auto index : {RE::BIPED_OBJECTS::kHair, RE::BIPED_OBJECTS::kLongHair, RE::BIPED_OBJECTS::kHead,
                                 RE::BIPED_OBJECTS::kCirclet, RE::BIPED_OBJECTS::kEars}) {
            const auto& object = biped->objects[index];
            if (!object.item || !object.item->Is(RE::FormType::Armor) || !object.addon || !object.partClone ||
                object.addon == body.addon || object.partClone == body.partClone ||
                std::any_of(out.begin(), out.end(), [&](const HairSource& other) { return other.root == object.partClone; }))
                continue;
            HairSource source;
            source.wig = true;
            source.root = object.partClone;
            for (const char* model : {object.part ? object.part->GetModel() : nullptr,
                                      object.addon->bipedModels[static_cast<std::size_t>(sex)].GetModel()}) {
                if (!model || !*model)
                    continue;
                for (auto& path : BuildWeightVariantPaths(NormalizeMeshPath(model))) {
                    if (std::find(source.models.begin(), source.models.end(), path) == source.models.end())
                        source.models.push_back(std::move(path));
                }
            }
            for (const auto& path : source.models) {
                for (const auto& xml : WornModelInfo(path).xmlPaths)
                    source.xmlPaths.push_back(NormalizeXmlPath(xml));
            }
            std::sort(source.xmlPaths.begin(), source.xmlPaths.end());
            source.xmlPaths.erase(std::unique(source.xmlPaths.begin(), source.xmlPaths.end()), source.xmlPaths.end());
            source.xmlKey = "wig|" + HairXmlKey(source.xmlPaths);
            CollectSkinnedShapes(source.root.get(), source.shapes);
            out.push_back(std::move(source));
        }
        return out;
    }

    std::string FaceGenPath(RE::Actor* actor)
    {
        const RE::TESNPC* npc = actor->GetActorBase();
        if (const auto* root = npc ? npc->GetRootFaceNPC() : nullptr)
            npc = root;
        const auto* file = npc ? npc->GetFile(0) : nullptr;
        if (!file)
            return {};
        return LowerCase(std::format("meshes\\actors\\character\\facegendata\\facegeom\\{}\\{:08x}.nif",
                                     file->GetFilename(), npc->GetLocalFormID()));
    }

    // KS Hairdos SMP, and SMP Hair Auto with a prefix ("SMPA_VirtualHairCollision_2"). Its male and UBE variants do not fit
    // the supported bodies.
    bool IsKsCollisionName(std::string_view name)
    {
        return name.find("VirtualHairCollision") != std::string_view::npos && name.find("CollisionMale") == std::string_view::npos &&
               name.find("CollisionUBE") == std::string_view::npos;
    }

    std::vector<HairSource> PlayerHairSources(RE::Actor* player)
    {
        auto sources = PlayerWigs(player);
        HairSource face;
        face.shapes = PlayerFaceShapes(player);
        face.xmlPaths = HairXmlPaths(face.shapes);
        face.xmlKey = HairXmlKey(face.xmlPaths);
        // The baked face file of an NPC names its XML at the file's root, which the game does not keep.
        if (face.xmlPaths.empty() && !IsPlayerTrack()) {
            for (const auto& xml : WornModelInfo(FaceGenPath(player)).xmlPaths)
                face.xmlPaths.push_back(NormalizeXmlPath(xml));
            face.xmlKey = HairXmlKey(face.xmlPaths);
        }
        sources.insert(sources.begin(), std::move(face));
        return sources;
    }

    // The game renames the attached object, which is the shape itself when a worn model has only one. Files and XML know
    // the original name.
    std::string OriginalShapeName(const HairSource& source, RE::BSGeometry* geometry)
    {
        std::string name = geometry->name.c_str();
        for (const auto& path : source.models) {
            const auto& shapes = WornModelInfo(path).shapes;
            if (std::find(shapes.begin(), shapes.end(), name) != shapes.end())
                return name;
            if (shapes.size() == 1 && source.shapes.size() == 1)
                return shapes.front();
        }
        return name;
    }

    bool ReadWigRest(const HairSource& source, RE::BSGeometry* geometry, std::size_t vertexCount,
                     const std::vector<Triangle>& triangles, std::vector<Vec3>& out, std::string& path)
    {
        const auto name = OriginalShapeName(source, geometry);
        for (const auto& model : source.models) {
            const auto& candidate = GetRestCandidate(model, name);
            if (!candidate.loaded || candidate.shape.positions.size() != vertexCount ||
                (candidate.shape.trianglesComplete && candidate.shape.triangleHash != HashTriangleList(triangles)) ||
                !std::all_of(candidate.shape.positions.begin(), candidate.shape.positions.end(), IsFiniteVec3))
                continue;
            out = candidate.shape.positions;
            path = model;
            return true;
        }
        return false;
    }

    WigRest ReadWigRestPositions(RE::BSGeometry* geometry, std::size_t vertexCount, const std::vector<Triangle>& triangles,
                                 std::vector<Vec3>& out, std::string& path)
    {
        auto* player = CurrentActor();
        if (!player)
            return WigRest::kNotAWig;
        for (const auto& source : PlayerWigs(player)) {
            if (std::find(source.shapes.begin(), source.shapes.end(), geometry) != source.shapes.end())
                return ReadWigRest(source, geometry, vertexCount, triangles, out, path) ? WigRest::kFound : WigRest::kMissing;
        }
        return WigRest::kNotAWig;
    }

    bool IsVisibleShape(RE::BSGeometry* geometry)
    {
        const auto* shader = geometry->GetGeometryRuntimeData().shaderProperty.get();
        return shader && shader->alpha > 0.0f;
    }

    // Shapes to deform: named in the INI, KS Hairdos SMP, or found by the tests below.
    void CollectDetectedHairShapes(RE::Actor* player, std::vector<RE::BSGeometry*>& out)
    {
        for (const auto& source : PlayerHairSources(player)) {
            for (auto* geometry : source.shapes) {
                const std::string name = OriginalShapeName(source, geometry);
                if (name.empty() || IsExcludedHairShape(name) || std::find(out.begin(), out.end(), geometry) != out.end())
                    continue;
                bool use = ContainsName(g_runtimeOptions.includedHairShapes, name) || IsKsCollisionName(name) ||
                           (!source.wig && IsListedHairCollisionShape(name));
                if (!use && g_runtimeOptions.autoDetectHair) {
                    if (const auto vertexCount = SkinVertexCount(geometry)) {
                        const auto it = Track().hairDetections.find(HairDetectionKey(source.xmlKey, name, vertexCount));
                        use = it != Track().hairDetections.end() && it->second.verdict == HairVerdict::kAccepted;
                    }
                }
                if (use)
                    out.push_back(geometry);
            }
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

    void DetectHairCollisions(RE::Actor* player)
    {
        if (!g_runtimeOptions.autoDetectHair || Track().hairDetectJobActive.load(std::memory_order_acquire))
            return;
        auto bodyGuard = Track().bodySnapshot.acquire();
        if (!bodyGuard || bodyGuard->baseline.empty() || bodyGuard->triangles.empty())
            return;
        const auto bodyGeneration = bodyGuard->generation;
        const auto epoch = bodyGuard->trackingEpoch;

        std::vector<HairCandidate> candidates;
        for (const auto& source : PlayerHairSources(player)) {
            std::vector<std::string> xmlNames;
            bool xmlRead = false, xmlFound = false;
            for (auto* geometry : source.shapes) {
                const std::string name = OriginalShapeName(source, geometry);
                const auto vertexCount = SkinVertexCount(geometry);
                if (name.empty() || vertexCount == 0 || IsListedHairCollisionShape(name) || IsKsCollisionName(name) ||
                    IsExcludedHairShape(name) || ContainsName(g_runtimeOptions.includedHairShapes, name))
                    continue;
                const auto skin = geometry->GetGeometryRuntimeData().skinInstance;
                const auto key = HairDetectionKey(source.xmlKey, name, vertexCount);
                if (const auto it = Track().hairDetections.find(key); it != Track().hairDetections.end() &&
                    !(it->second.verdict == HairVerdict::kTooFar && it->second.bodyGeneration != bodyGeneration))
                    continue;

                auto& detection = Track().hairDetections[key];
                detection = {HairVerdict::kRejected, bodyGeneration};
                const auto boneCount = skin->skinData->GetBoneCount();
                std::uint32_t bodyBones = 0;
                for (std::uint32_t i = 0; i < boneCount; ++i)
                    bodyBones += skin->bones[i] && IsBodyBone(skin->bones[i]->name.c_str());
                // Baking a face can reduce a collision mesh to the bones of the face file (upper spine and head). The XML and
                // distance tests decide then.
                const bool baked = !source.wig && !IsPlayerTrack() && !source.xmlPaths.empty();
                if (baked ? bodyBones == 0 : bodyBones < kDetectMinBones || bodyBones < kDetectBoneShare * boneCount)
                    continue;

                if (!xmlRead) {
                    xmlFound = ReadHairXmlShapes(source.xmlPaths, xmlNames);
                    xmlRead = true;
                }
                if ((source.wig || baked) && !xmlFound)
                    continue;  // a helmet or hood without physics
                if (xmlFound && !ContainsName(xmlNames, name)) {
                    SKSE::log::info("[HCBF][DETECT] shape='{}' bodyBones={}/{} is no per-triangle-shape in the hair XML, ignored",
                                    name, bodyBones, boneCount);
                    continue;
                }

                if (source.wig && IsVisibleShape(geometry)) {
                    SKSE::log::info("[HCBF][DETECT] shape='{}' is a visible part of worn equipment, ignored", name);
                    continue;
                }

                HairCandidate candidate{key, name, std::to_string(bodyBones) + "/" + std::to_string(boneCount),
                                        xmlFound ? "yes" : "not found", {}};
                std::vector<Vec3> positions;
                // A mesh HCBF has already deformed is judged by its authored positions.
                const auto target = std::find_if(Track().rebuildTargets.begin(), Track().rebuildTargets.end(), [&](const RebuildTarget& t) {
                    return t.geometry.get() == geometry && t.skin == skin && t.capture;
                });
                if (target != Track().rebuildTargets.end()) {
                    positions = target->capture->positions;
                } else {
                    std::vector<Triangle> triangles;
                    {
                        const auto partition = SkinPartitionOf(*skin);
                        RebuildMeshLock lock(geometry, *skin);
                        if (!ReadRebuildPositions(geometry, partition.get(), positions)) {
                            SKSE::log::warn("[HCBF][DETECT] shape='{}' has an unexpected vertex layout, ignored", name);
                            continue;
                        }
                        if (source.wig)
                            triangles = ReadRebuildTriangles(*partition);
                    }
                    std::vector<Vec3> rest;
                    std::string restPath;
                    if (source.wig && ReadWigRest(source, geometry, positions.size(), triangles, rest, restPath))
                        positions = std::move(rest);
                    if (const auto transform = MeshToBodyTransform(*skin))
                        TransformPositions(*transform, positions);
                }
                const auto step = std::max<std::size_t>(1, positions.size() / kDetectSamples);
                for (std::size_t i = 0; i < positions.size(); i += step)
                    candidate.points.push_back(positions[i]);
                detection.verdict = HairVerdict::kPending;
                candidates.push_back(std::move(candidate));
            }
        }
        if (candidates.empty())
            return;

        // The distance test runs on a worker; the verdicts are used by the next check (about 250 ms later).
        // Verdicts from before a load are dropped: the cache was cleared for the new game.
        const auto finish = [bodyGeneration, epoch](const std::vector<std::string>& keys, const std::vector<HairDistance>& results) {
            const bool current = epoch == g_bodyTrackingEpoch.load(std::memory_order_acquire);
            for (const auto& key : keys) {
                if (!current)
                    break;
                const auto it = std::find_if(results.begin(), results.end(), [&](const HairDistance& r) { return r.key == key; });
                Track().hairDetections[key] = {it != results.end() && it->accepted ? HairVerdict::kAccepted : HairVerdict::kTooFar, bodyGeneration};
            }
            Track().hairDetectJobActive.store(false, std::memory_order_release);
        };
        std::vector<std::string> keys;
        for (const auto& candidate : candidates)
            keys.push_back(candidate.key);
        Track().hairDetectJobActive.store(true, std::memory_order_release);
        try {
            std::thread([track = CurrentTrackRef(), candidates = std::move(candidates), guard = std::move(bodyGuard), keys, finish]() mutable {
                TrackScope scope(track, TrackScope::Use::kNameOnly);  // also keeps the snapshot store of the guard alive
                auto bodyGuard = std::move(guard);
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
                    tasks->AddUITask([track, keys, results, finish] {
                        TrackScope taskScope(track);
                        finish(keys, *results);
                    });
            }).detach();
        } catch (const std::exception& e) {
            SKSE::log::error("[HCBF][DETECT] unable to start the distance test: {}", e.what());
            finish(keys, {});
        }
    }

    std::string ShapeList(const std::vector<RE::BSGeometry*>& shapes, std::size_t limit = 100)
    {
        std::string text;
        for (std::size_t i = 0; i < shapes.size() && i < limit; ++i) {
            text += (text.empty() ? "'" : ", '") + std::string(shapes[i]->name.c_str()) + "' (" +
                    std::to_string(SkinVertexCount(shapes[i])) + ")";
        }
        return text.empty() ? "none" : text;
    }

    // Everything on the head and in the hair slots, for a report about hair that is not followed.
    void LogHairShapes(RE::Actor* actor)
    {
        for (const auto& source : PlayerHairSources(actor))
            SKSE::log::info("[HCBF][DETECT] {}: shapes (vertices) {}; xml '{}'", source.wig ? "worn in a hair slot" : "on the head",
                            ShapeList(source.shapes), source.xmlKey);
    }

    // Tells a user (and a bug report) what an unsupported body or outfit calls its shapes. The body is among the largest ones.
    // Reads no bones: a leftover mesh can still list bones that are gone.
    void LogUnsupportedBody(RE::Actor* actor)
    {
        auto* biped = actor->GetActorRuntimeData().biped.get();
        if (!biped)
            return;
        std::vector<RE::BSGeometry*> shapes;
        CollectSkinnedShapes(biped->objects[RE::BIPED_OBJECTS::kBody].partClone.get(), shapes);
        std::unordered_map<RE::BSGeometry*, std::uint32_t> vertices;
        for (auto* geometry : shapes)
            vertices.emplace(geometry, SkinVertexCount(geometry));
        std::stable_sort(shapes.begin(), shapes.end(), [&](auto* a, auto* b) { return vertices[a] > vertices[b]; });
        const auto list = ShapeList(shapes, 8);
        if (!shapes.empty() && ShouldLogWarningOnce("no-body:" + list))
            SKSE::log::info("[HCBF][BODY] no supported body shape worn; largest shapes in the body slot (vertices): {}", list);
    }

    constexpr std::int64_t kLostHairNs = 5'000'000'000;

    // Safety net: a collision mesh that is known to HCBF or was followed before is on the character, but is not followed now.
    // Compares what the head and the hair slots hold with the targets, whatever the reason for the difference.
    void CheckLostHair(RE::Actor* actor)
    {
        std::string lost;
        for (const auto& target : Track().rebuildTargets)
            Track().followedHair.insert(target.geometry->name.c_str());
        for (const auto& source : PlayerHairSources(actor)) {
            for (auto* geometry : source.shapes) {
                const std::string name = geometry->name.c_str();
                if (IsExcludedHairShape(name) || (!Track().followedHair.contains(name) && !IsListedHairCollisionShape(name)) ||
                    std::any_of(Track().rebuildTargets.begin(), Track().rebuildTargets.end(),
                        [&](const RebuildTarget& target) { return target.geometry.get() == geometry; }))
                    continue;
                lost = name;
            }
        }
        const auto now = SteadyNowNs();
        if (lost != Track().lostHair) {
            Track().lostHair = std::move(lost);
            Track().lostHairSinceNs = now;
        } else if (!lost.empty() && now - Track().lostHairSinceNs >= kLostHairNs && ShouldLogWarningOnce("lost-hair:" + Track().logName + lost)) {
            SKSE::log::warn("[HCBF][CHECK] '{}' is on the character but is not followed. This should not happen; please report it with this log.", lost);
            LogHairShapes(actor);
        }
    }
