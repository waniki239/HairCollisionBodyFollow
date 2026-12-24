// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
    // ---------------------------------------------------------------------
    // Stage 2: locate the NIF of the worn slot-32 body armor, read the unmorphed
    // 3BA rest vertices from it, validate them against the live Body shape and
    // use them as the Body baseline (AssignBodyBaseline). On any failure the
    // previous behavior (live first-seen surface as baseline) is kept.
    // RunRestBaselineDiagnostic still logs the _1/_0 comparison.
    // All entry points run on the UI thread (never the physics thread).
    // Included after body_tracking.inl; uses NifRestShape from nif_rest_reader.inl.
    // ---------------------------------------------------------------------

    // Reads a whole resource through the game's resource system (BSA + loose files).
    bool ReadGameResourceBytes(const std::string& relativePath, std::vector<std::uint8_t>& out, std::string& error)
    {
        out.clear();
        RE::BSResourceNiBinaryStream stream(relativePath);
        if (!stream.good()) {
            error = "open failed";
            return false;
        }
        constexpr std::uint32_t kChunk = 1u << 16;
        constexpr std::size_t kMaxBytes = 64u * 1024u * 1024u;
        while (out.size() < kMaxBytes) {
            const auto old = out.size();
            out.resize(old + kChunk);
            const std::uint32_t before = stream.tell();
            if (stream.read<std::uint8_t>(out.data() + old, kChunk))
                continue;
            // Short read: the stream position tells how many bytes were delivered.
            std::uint32_t got = stream.tell() - before;
            if (got > kChunk)
                got = 0;
            out.resize(old + got);
            break;
        }
        if (out.empty()) {
            error = "no data";
            return false;
        }
        return true;
    }

    struct RestCandidate {
        std::string path;                 // relative to Data, starts with "meshes\\"
        bool loaded{false};
        std::string error;
        NifRestShape shape;
    };

    std::string NormalizeMeshPath(std::string_view model)
    {
        std::string path(model);
        for (auto& ch : path) {
            if (ch == '/')
                ch = '\\';
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        if (path.rfind("meshes\\", 0) != 0)
            path.insert(0, "meshes\\");
        return path;
    }

    // "..._0.nif" / "..._1.nif" -> both weight variants; otherwise the path as is.
    std::vector<std::string> BuildWeightVariantPaths(const std::string& path)
    {
        std::vector<std::string> paths;
        if (path.size() > 6 && (path.ends_with("_0.nif") || path.ends_with("_1.nif"))) {
            const auto stem = path.substr(0, path.size() - 6);
            paths.push_back(stem + "_1.nif");  // reference variant first
            paths.push_back(stem + "_0.nif");
        } else {
            paths.push_back(path);
        }
        return paths;
    }

    struct RestComparison {
        bool vertexCountMatch{false};
        bool triangleHashMatch{false};
        bool hashChecked{true};
        float edgeMedian{0.0f};
        float edgeP99{0.0f};
        double meanDisplacement{0.0};
        float maxDisplacement{0.0f};
        std::size_t edges{0};
        double knownFraction{1.0};  // < 1 for multi-partition references
    };

    RestComparison CompareRestWithLive(const NifRestShape& ref, const ShapeState& live)
    {
        RestComparison result;
        result.vertexCountMatch = ref.positions.size() == live.vertices.size();
        // Multi-partition references carry no triangle list: the hash check does not
        // apply and validation rests on vertex count + edge-length ratios.
        result.hashChecked = ref.trianglesComplete;
        result.triangleHashMatch = result.vertexCountMatch &&
            (!ref.trianglesComplete ||
             (ref.triangles.size() == live.triangles.size() &&
              ref.triangleHash == HashTriangleList(live.triangles)));
        if (!result.vertexCountMatch)
            return result;

        const bool allKnown = ref.known.empty();
        const auto isKnown = [&](std::size_t i) { return allKnown || ref.known[i] != 0; };
        result.knownFraction = allKnown || ref.positions.empty()
            ? 1.0
            : static_cast<double>(ref.knownCount) / static_cast<double>(ref.positions.size());

        const auto length = [](const Vec3& a, const Vec3& b) {
            const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        };
        const auto count = live.vertices.size();
        std::vector<float> ratios;
        ratios.reserve(live.triangles.size() * 3);
        for (const auto& t : live.triangles) {
            if (t.a >= count || t.b >= count || t.c >= count)
                continue;
            const std::uint32_t edge[3][2] = {{t.a, t.b}, {t.b, t.c}, {t.c, t.a}};
            for (const auto& e : edge) {
                if (!isKnown(e[0]) || !isKnown(e[1]))
                    continue;
                const float refLen = length(ref.positions[e[0]], ref.positions[e[1]]);
                if (refLen < 1.0e-6f)
                    continue;
                const float ratio = length(live.vertices[e[0]], live.vertices[e[1]]) / refLen;
                if (std::isfinite(ratio))
                    ratios.push_back(ratio);
            }
        }
        result.edges = ratios.size();
        if (!ratios.empty()) {
            const auto mid = ratios.begin() + static_cast<std::ptrdiff_t>(ratios.size() / 2);
            std::nth_element(ratios.begin(), mid, ratios.end());
            result.edgeMedian = *mid;
            const auto p99 = ratios.begin() + static_cast<std::ptrdiff_t>((ratios.size() * 99) / 100);
            std::nth_element(ratios.begin(), p99, ratios.end());
            result.edgeP99 = *p99;
        }
        double sum = 0.0;
        std::size_t used = 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (!isKnown(i))
                continue;
            ++used;
            const float d = length(live.vertices[i], ref.positions[i]);
            if (!std::isfinite(d))
                continue;
            sum += d;
            result.maxDisplacement = std::max(result.maxDisplacement, d);
        }
        result.meanDisplacement = used ? sum / static_cast<double>(used) : 0.0;
        return result;
    }

    // Worn pieces that are not body meshes (rings, lanterns, ...) are expected to miss:
    // either they have no such file variant (_0/_1) or no body shape. Not worth a log line.
    bool IsExpectedRestMiss(const std::string& error) noexcept
    {
        return error == "shape not found" || error == "open failed";
    }

    RestCandidate& GetRestCandidate(const std::string& path, const std::string& shapeName)
    {
        static std::unordered_map<std::string, RestCandidate> s_cache;  // by path + shape name (incl. failures)
        const std::string key = path + "|" + shapeName;
        auto cached = s_cache.find(key);
        if (cached == s_cache.end()) {
            // Bound memory over a long session (each parsed body is ~0.25 MB). Callers use
            // the returned reference immediately, so dropping older entries is safe.
            constexpr std::size_t kMaxCachedCandidates = 64;
            if (s_cache.size() >= kMaxCachedCandidates)
                s_cache.clear();
            RestCandidate candidate;
            candidate.path = path;
            std::vector<std::uint8_t> bytes;
            if (ReadGameResourceBytes(path, bytes, candidate.error)) {
                candidate.loaded = ParseNifRestShape(bytes.data(), bytes.size(), shapeName,
                                                     candidate.shape, candidate.error);
            }
            cached = s_cache.emplace(key, std::move(candidate)).first;
        }
        return cached->second;
    }

    bool IsRestComparisonAccepted(const RestComparison& cmp) noexcept
    {
        const bool edgeOk = cmp.edges > 0 && cmp.edgeMedian >= 0.5f && cmp.edgeMedian <= 2.0f &&
            cmp.edgeP99 < 5.0f;
        return cmp.vertexCountMatch && cmp.triangleHashMatch && edgeOk && cmp.knownFraction >= 0.9;
    }

    // Collects the model paths of every worn biped object (slot 32 first), so that
    // the rest shape is found in whichever worn piece carries the live 3BA.
    std::vector<std::string> ResolveWornModelPaths(std::string& info)
    {
        std::vector<std::string> paths;
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            info = "no player";
            return paths;
        }
        auto* biped = player->GetActorRuntimeData().biped.get();
        if (!biped) {
            info = "biped not available";
            return paths;
        }
        auto* base = player->GetActorBase();
        const auto sex = (base && base->GetSex() == RE::SEX::kMale) ? RE::SEX::kMale : RE::SEX::kFemale;

        const auto add = [&paths](const char* model) {
            if (!model || !*model)
                return;
            auto path = NormalizeMeshPath(model);
            if (std::find(paths.begin(), paths.end(), path) == paths.end())
                paths.push_back(std::move(path));
        };
        const auto addObject = [&](std::uint32_t index) {
            const auto& object = biped->objects[index];
            if (object.addon)
                add(object.addon->bipedModels[static_cast<std::size_t>(sex)].GetModel());
            if (object.part)
                add(object.part->GetModel());
        };
        addObject(RE::BIPED_OBJECTS::kBody);
        for (std::uint32_t index = 0; index < RE::BIPED_OBJECTS::kEditorTotal; ++index) {
            if (index != RE::BIPED_OBJECTS::kBody)
                addObject(index);
        }
        info = "worn models=" + std::to_string(paths.size());
        if (paths.empty())
            info = "no worn model paths";
        return paths;
    }

    // Vertices outside partition 0 have no rest position in the file. The morph
    // displacement (live - rest) is smooth over the body, so it is estimated from
    // the nearest known vertices (inverse-distance weighted, by live position) and
    // subtracted from the live position. Offline hold-out on a 3BA body: mean error
    // 0.3 units (using the live position unchanged: 2-3).
    void FillUnknownRestVertices(std::vector<Vec3>& rest, const std::vector<std::uint8_t>& known,
                                 const std::vector<Vec3>& live)
    {
        constexpr std::size_t kNearest = 8;
        std::vector<std::uint32_t> knownIndices;
        knownIndices.reserve(rest.size());
        for (std::size_t i = 0; i < rest.size(); ++i)
            if (known[i])
                knownIndices.push_back(static_cast<std::uint32_t>(i));
        std::vector<std::pair<float, std::uint32_t>> nearest;
        nearest.reserve(knownIndices.size());
        for (std::size_t i = 0; i < rest.size(); ++i) {
            if (known[i])
                continue;
            if (knownIndices.size() < kNearest) {
                rest[i] = live[i];
                continue;
            }
            nearest.clear();
            for (const auto k : knownIndices) {
                const float dx = live[k].x - live[i].x, dy = live[k].y - live[i].y, dz = live[k].z - live[i].z;
                nearest.emplace_back(dx * dx + dy * dy + dz * dz, k);
            }
            std::partial_sort(nearest.begin(), nearest.begin() + kNearest, nearest.end());
            double wsum = 0.0, dx = 0.0, dy = 0.0, dz = 0.0;
            for (std::size_t n = 0; n < kNearest; ++n) {
                const auto k = nearest[n].second;
                const double w = 1.0 / std::pow(std::sqrt(static_cast<double>(nearest[n].first)) + 0.5, 2.0);
                wsum += w;
                dx += w * (live[k].x - rest[k].x);
                dy += w * (live[k].y - rest[k].y);
                dz += w * (live[k].z - rest[k].z);
            }
            rest[i] = Vec3{live[i].x - static_cast<float>(dx / wsum), live[i].y - static_cast<float>(dy / wsum),
                           live[i].z - static_cast<float>(dz / wsum)};
        }
    }

    // Returns the validated rest positions for the live Body, or false.
    bool TryBuildRestBaseline(const ShapeState& live, std::vector<Vec3>& out, std::string& why)
    {
        out.clear();
        if (!IsBodyShape(live.shapeName) || live.vertices.empty() || live.triangles.empty()) {
            why = "not a Body shape or live data incomplete";
            return false;
        }
        std::string info;
        const auto models = ResolveWornModelPaths(info);
        if (models.empty()) {
            why = info;
            return false;
        }
        // The _1 file is the authored reference; _0 is only a fallback. Every worn
        // piece is tried (slot 32 first) until one carries a 3BA matching the live Body.
        std::vector<std::string> variants;
        for (const auto& model : models)
            for (auto& path : BuildWeightVariantPaths(model))
                variants.push_back(std::move(path));
        std::string lastWhy;
        for (const auto& path : variants) {
            const auto& candidate = GetRestCandidate(path, live.shapeName);
            if (!candidate.loaded) {
                if (!IsExpectedRestMiss(candidate.error))
                    lastWhy += "'" + path + "' unusable: " + candidate.error + "; ";
                continue;
            }
            const auto cmp = CompareRestWithLive(candidate.shape, live);
            if (!IsRestComparisonAccepted(cmp)) {
                lastWhy += "'" + path + "' does not match the live Body (vertexCountMatch=" +
                      std::to_string(cmp.vertexCountMatch) + " triangleHashMatch=" +
                      std::to_string(cmp.triangleHashMatch) + " edgeMedian=" + std::to_string(cmp.edgeMedian) +
                      " edgeP99=" + std::to_string(cmp.edgeP99) + "); ";
                continue;
            }
            out = candidate.shape.positions;
            if (!candidate.shape.known.empty())
                FillUnknownRestVertices(out, candidate.shape.known, live.vertices);
            why = path + (cmp.hashChecked ? "" : " partial(multi-partition, unknown vertices estimated from neighbours: known=" +
                          std::to_string(candidate.shape.knownCount) + "/" + std::to_string(out.size()) +
                          ", no triangle hash)") + " meanDisp=" + std::to_string(cmp.meanDisplacement) +
                  " maxDisp=" + std::to_string(cmp.maxDisplacement);
            return true;
        }
        why = lastWhy.empty() ? "no worn model contains a '" + live.shapeName + "' shape" : lastWhy;
        return false;
    }

    // Sets state.baselineVertices. Requires state.vertices and state.triangles to be
    // populated. Uses the unmorphed NIF rest shape when it validates; otherwise the
    // live surface (previous behavior) with a single WARN per live topology.
    void AssignBodyBaseline(ShapeState& state, const char* site)
    {
        static std::unordered_set<std::string> s_warned;
        std::vector<Vec3> rest;
        std::string why;
        bool ok = false;
        try {
            ok = TryBuildRestBaseline(state, rest, why);
        } catch (const std::exception& e) {
            why = std::string("exception: ") + e.what();
        } catch (...) {
            why = "unknown exception";
        }
        if (ok && rest.size() == state.vertices.size()) {
            state.baselineVertices = std::move(rest);
            state.baselineIsRest = true;
            SKSE::log::info("[HCBF][REST] baseline = unmorphed NIF rest shape site='{}' shape='{}' vertices={} {}",
                            site, state.shapeName, state.baselineVertices.size(), why);
        } else {
            state.baselineVertices = state.vertices;
            state.baselineIsRest = false;
            const std::string key = std::to_string(state.vertices.size()) + ":" +
                                    std::to_string(HashTriangleList(state.triangles));
            if (s_warned.insert(key).second) {
                SKSE::log::warn(
                    "[HCBF][REST] rest baseline unavailable; using live first-seen surface site='{}' shape='{}' vertices={} reason: {}",
                    site, state.shapeName, state.vertices.size(), why);
            }
        }
        FlushLog();
    }

    void RunRestBaselineDiagnostic(const ShapeState& live)
    {
        if (!g_runtimeOptions.diagnosticsEnabled)
            return;  // the baseline itself is logged by AssignBodyBaseline regardless
        if (!IsBodyShape(live.shapeName) || live.vertices.empty() || live.triangles.empty())
            return;

        static std::unordered_map<std::string, int> s_attempts;
        static std::unordered_set<std::string> s_reported;
        const auto liveHash = HashTriangleList(live.triangles);
        const std::string key = std::to_string(live.vertices.size()) + ":" + std::to_string(liveHash);
        if (s_reported.contains(key))
            return;
        if (++s_attempts[key] > 5) {
            s_reported.insert(key);
            return;
        }
        try {
            std::string info;
            const auto models = ResolveWornModelPaths(info);
            if (models.empty()) {
                SKSE::log::info("[HCBF][REST] diagnostic: {} (attempt {})", info, s_attempts[key]);
                return;
            }
            SKSE::log::info("[HCBF][REST] {} liveVertices={} liveTriangles={} liveHash={:016x}",
                            info, live.vertices.size(), live.triangles.size(), liveHash);
            std::vector<std::string> variants;
            for (const auto& model : models) {
                SKSE::log::info("[HCBF][REST] worn model '{}'", model);
                for (auto& path : BuildWeightVariantPaths(model))
                    variants.push_back(std::move(path));
            }
            for (const auto& path : variants) {
                const auto& candidate = GetRestCandidate(path, live.shapeName);
                if (!candidate.loaded) {
                    if (!IsExpectedRestMiss(candidate.error))
                        SKSE::log::warn("[HCBF][REST] '{}' not usable: {}", path, candidate.error);
                    continue;
                }
                const auto cmp = CompareRestWithLive(candidate.shape, live);
                SKSE::log::info(
                    "[HCBF][REST] candidate='{}' refVertices={} refTriangles={} refHash={:016x} vertexCountMatch={} triangleHashMatch={} hashChecked={} partitions={} edgeRatioMedian={:.3f} edgeRatioP99={:.3f} edges={} knownFraction={:.3f} liveVsRefMeanDisp={:.4f} maxDisp={:.4f} wouldAccept={}",
                    path, candidate.shape.positions.size(), candidate.shape.triangles.size(),
                    candidate.shape.triangleHash, cmp.vertexCountMatch, cmp.triangleHashMatch,
                    cmp.hashChecked, candidate.shape.partitionCount,
                    cmp.edgeMedian, cmp.edgeP99, cmp.edges, cmp.knownFraction, cmp.meanDisplacement, cmp.maxDisplacement,
                    IsRestComparisonAccepted(cmp));
                // Same order as TryBuildRestBaseline: stop at the first acceptable file so
                // later slots are not read at all.
                if (IsRestComparisonAccepted(cmp))
                    break;
            }
            s_reported.insert(key);
            FlushLog();
        } catch (...) {
            SKSE::log::warn("[HCBF][REST] diagnostic failed");
            s_reported.insert(key);
        }
    }
