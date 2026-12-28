// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: ties every collision vertex to the Body surface and computes its new position. No game types, also
// used by tests/follow. Included by main.cpp inside its private namespace, after collision_fit.inl.

    // Fits are kept, because the game rebuilds the head several times after a load. Rebuild worker only: one at a time.
    std::shared_ptr<const CollisionFit> FitHairCollision(const FsmpBaselineCapture& hair, const BodyDeformationSnapshot& body)
    {
        struct Entry {
            std::vector<Vec3> hair, surface;
            std::vector<Triangle> hairTriangles, surfaceTriangles;
            std::shared_ptr<const CollisionFit> fit;
        };
        static std::mutex mutex;
        static std::vector<Entry> cache;
        std::lock_guard lock(mutex);
        const auto same = [](const std::vector<Vec3>& a, const std::vector<Vec3>& b) {
            return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(Vec3)) == 0;
        };
        for (const auto& entry : cache) {
            if (same(entry.hair, hair.positions) && same(entry.surface, body.baseline) &&
                entry.hairTriangles == hair.triangles && entry.surfaceTriangles == body.triangles)
                return entry.fit;
        }
        const auto startNs = SteadyNowNs();
        auto fit = std::make_shared<const CollisionFit>(FitCollisionToBody(
            hair.positions, hair.triangles, body.baseline, body.triangles, g_runtimeOptions.fitHairToBody));
        if (!fit->positions.empty())
            SKSE::log::info("[HCBF][FIT] hair collision '{}' was built for another body shape; fitted to the unmorphed Body (median distance {:.3f} -> {:.3f}, 90% within {:.3f} -> {:.3f}, max move {:.3f}, {:.0f} ms)",
                            hair.bodyName, fit->medianBefore, fit->medianAfter, fit->p90Before, fit->p90After, fit->maxMove, (SteadyNowNs() - startNs) / 1.0e6);
        else if (fit->mismatch)
            SKSE::log::warn("[HCBF][FIT] hair collision '{}' does not match the unmorphed Body (median distance {:.3f}, 90% within {:.3f}) and is used as it is. Hair may float or clip; build this mesh in BodySlide with the same preset as the body (zeroed sliders for OBody).",
                            hair.bodyName, fit->medianBefore, fit->p90Before);
        if (cache.size() >= 8)
            cache.erase(cache.begin());
        cache.push_back({hair.positions, body.baseline, hair.triangles, body.triangles, fit});
        return fit;
    }

    // The open edges of a surface: the rim of a hole. Vertices doubled at texture seams count as one.
    class SurfaceRim {
    public:
        SurfaceRim(const std::vector<Vec3>& positions, const std::vector<Triangle>& triangles) :
            triangles_(triangles), welded_(positions.size()), onRim_(positions.size(), false), parent_(positions.size())
        {
            std::iota(parent_.begin(), parent_.end(), 0u);
            std::map<std::tuple<std::int64_t, std::int64_t, std::int64_t>, std::uint32_t> places;
            const auto grid = [](float value) { return static_cast<std::int64_t>(std::llround(value * 1000.0f)); };
            for (std::uint32_t i = 0; i < positions.size(); ++i)
                welded_[i] = places.try_emplace({grid(positions[i].x), grid(positions[i].y), grid(positions[i].z)}, i).first->second;
            for (const auto& t : triangles_) {
                for (const auto& [a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}}) {
                    if (a < welded_.size() && b < welded_.size())
                        ++uses_[Edge(a, b)];
                }
            }
            for (const auto& [edge, count] : uses_) {
                if (count == 1) {
                    onRim_[edge >> 32] = onRim_[edge & 0xFFFFFFFFu] = true;
                    Join(static_cast<std::uint32_t>(edge >> 32), static_cast<std::uint32_t>(edge & 0xFFFFFFFFu));
                }
            }
        }

        // The rim a point of the surface, given by its triangle, lies on. Each hole has a number of its own.
        std::optional<std::uint32_t> At(std::uint32_t triangle, const Vec3& barycentric)
        {
            constexpr float kZero = 1.0e-4f;
            const auto& t = triangles_[triangle];
            const std::pair<std::uint32_t, float> corners[] = {{t.a, barycentric.x}, {t.b, barycentric.y}, {t.c, barycentric.z}};
            std::vector<std::uint32_t> used;
            for (const auto& [vertex, weight] : corners) {
                if (weight > kZero && vertex < welded_.size())
                    used.push_back(vertex);
            }
            bool rim = false;
            if (used.size() == 1) {
                rim = onRim_[welded_[used[0]]];
            } else if (used.size() == 2) {
                const auto it = uses_.find(Edge(used[0], used[1]));
                rim = it != uses_.end() && it->second == 1;
            }
            return rim ? std::optional(Root(welded_[used[0]])) : std::nullopt;
        }

    private:
        std::uint32_t Root(std::uint32_t i)
        {
            while (parent_[i] != i)
                i = parent_[i] = parent_[parent_[i]];
            return i;
        }

        void Join(std::uint32_t a, std::uint32_t b) { parent_[Root(a)] = Root(b); }

        std::uint64_t Edge(std::uint32_t a, std::uint32_t b) const
        {
            const std::uint64_t x = welded_[a], y = welded_[b];
            return std::min(x, y) << 32 | std::max(x, y);
        }

        const std::vector<Triangle>& triangles_;
        std::vector<std::uint32_t> welded_;
        std::vector<bool> onRim_;
        std::vector<std::uint32_t> parent_;
        std::unordered_map<std::uint64_t, int> uses_;
    };

    // Whether the outfit's body is the naked one with changes. A body of another kind must not be compared with it.
    bool IsSameBodyOtherShape(const BodyDeformationSnapshot& body)
    {
        if (!body.naked || body.naked->positions.empty() || body.naked->triangles.empty())
            return false;
        const auto& naked = *body.naked;
        const auto valid = [&](std::uint32_t i) { return i < naked.positions.size(); };
        if (!std::all_of(naked.positions.begin(), naked.positions.end(), [](const Vec3& v) { return IsFiniteVec3(v); }) ||
            !std::all_of(naked.triangles.begin(), naked.triangles.end(), [&](const Triangle& t) { return valid(t.a) && valid(t.b) && valid(t.c); }))
            return false;
        BodyTriangleSpatialGrid grid(naked.positions, naked.triangles);
        std::vector<float> distances;
        const auto step = std::max<std::size_t>(1, body.baseline.size() / 1000);
        std::uint32_t stamp = 0;
        for (std::size_t i = 0; i < body.baseline.size(); i += step) {
            ClosestTrianglePoint closest{};
            std::uint32_t triangle = 0;
            if (!grid.FindClosest(body.baseline[i], naked.positions, naked.triangles, ++stamp, closest, triangle))
                return false;
            distances.push_back(std::sqrt(closest.distanceSquared));
        }
        const auto middle = distances.begin() + static_cast<std::ptrdiff_t>(distances.size() / 2);
        std::nth_element(distances.begin(), middle, distances.end());
        constexpr float kMaxMedian = 1.0f;
        if (*middle <= kMaxMedian)
            return true;
        SKSE::log::info("[HCBF] the outfit's body is not the naked body in another shape (median distance {:.3f}); hair collision tied to it directly", *middle);
        return false;
    }

    bool BuildFsmpMapping(const FsmpBaselineCapture& fsmp,
                          const BodyDeformationSnapshot& body,
                          const FsmpMappingSnapshot* previous,
                          FsmpMappingSnapshot& out)
    {
        if (fsmp.positions.empty() || body.baseline.empty() || body.positions.empty() ||
            body.triangles.empty() || body.baseline.size() != body.positions.size()) {
            return false;
        }
        for (std::size_t i = 0; i < body.positions.size(); ++i) {
            if (!IsFiniteVec3(body.positions[i]) || !IsFiniteVec3(body.baseline[i]))
                return false;
        }
        for (std::size_t i = 0; i < body.triangles.size(); ++i) {
            const auto& tri = body.triangles[i];
            if (tri.a >= body.positions.size() || tri.b >= body.positions.size() ||
                tri.c >= body.positions.size())
                return false;
        }

        // When the live Body Geometry changes, carry forward each FSMP vertex's
        // anatomical surface anchor and its authored offset. Reproject the old
        // anchor onto the NEW CURRENT Body surface; never project an entire old
        // Body baseline mesh onto a different topology.
        bool reusePreviousAnchors = previous &&
            (previous->bodyGeneration == body.generation || previous->anchorsRefreshedForRemap) &&
            previous->ownerFormId == fsmp.ownerFormId &&
            previous->bodyName == fsmp.bodyName &&
            previous->vertices.size() == fsmp.positions.size() &&
            previous->baselinePositions.size() == fsmp.positions.size();
        // Rebuild instead of carrying anchors over when the new Body offers a validated
        // unmorphed rest shape that covers more of the body than the surface the
        // previous anchors were built on (e.g. nude body after a cuirass body mesh,
        // or after a fallback baseline). The authored collision positions are used again.
        bool rebuildOnWiderRestBody = false;
        if (reusePreviousAnchors && g_runtimeOptions.rebuildMappingOnWiderRestBody &&
            body.baselineIsRest &&
            (!previous->anchorBaselineIsRest ||
             previous->anchorBaselineVertexCount < body.baseline.size())) {
            rebuildOnWiderRestBody = true;
            reusePreviousAnchors = false;
            SKSE::log::info(
                "[HCBF] FSMP mapping will be rebuilt from the authored collision positions: Body rest shape ({} vertices) is wider than the previous anchor surface (rest={} vertices={})",
                body.baseline.size(), previous->anchorBaselineIsRest, previous->anchorBaselineVertexCount);
        }
        if (reusePreviousAnchors) {
            for (std::size_t i = 0; i < fsmp.positions.size(); ++i) {
                const auto& a = previous->baselinePositions[i];
                const auto& b = fsmp.positions[i];
                if (!IsFiniteVec3(a) || !IsFiniteVec3(b) ||
                    LengthSquared(Subtract(a, b)) > 1.0e-6f) {
                    reusePreviousAnchors = false;
                    break;
                }
            }
        }

        // If the Body generation is unchanged, its triangle indices and topology
        // are unchanged too. Preserve the existing triangle+barycentric mapping
        // directly instead of nearest-projecting a potentially stale
        // closestBodyPoint onto a newly deformed live surface. Recompute only the
        // live anchor position from the retained barycentric coordinates.
        const bool reuseSameGenerationBarycentrics = reusePreviousAnchors &&
            previous->bodyGeneration == body.generation &&
            previous->trackingEpoch == fsmp.trackingEpoch;

        // Remap on the unmorphed shapes when both are known. The stored live anchors are only right while the Body keeps
        // the shape it had when they were last refreshed: after another hair was worn meanwhile, the Body may have been
        // morphed, and projecting old live positions onto it would attach the vertices to the wrong places.
        const bool remapOnRestShape = reusePreviousAnchors && !reuseSameGenerationBarycentrics &&
            previous->anchorBaselineIsRest && body.baselineIsRest;

        // Hair collisions are made for the naked body. An outfit can shape the body in its own way, so a mesh seen for the
        // first time with the outfit on is tied to the naked body first and carried over from there, exactly as if the
        // outfit had been put on later. Mapped directly, it would keep the naked shape and stand off the outfit's body.
        if (!reusePreviousAnchors && body.baselineIsRest && IsSameBodyOtherShape(body)) {
            BodyDeformationSnapshot naked;
            naked.trackingEpoch = body.trackingEpoch;
            naked.ownerFormId = body.ownerFormId;
            naked.baseline = naked.positions = body.naked->positions;
            naked.triangles = body.naked->triangles;
            naked.baselineIsRest = true;  // generation 0: no Body of the game has it
            FsmpMappingSnapshot onNaked;
            if (BuildFsmpMapping(fsmp, naked, nullptr, onNaked)) {
                onNaked.anchorsRefreshedForRemap = true;
                onNaked.anchorBaselineVertexCount = std::max(onNaked.anchorBaselineVertexCount, body.baseline.size());
                return BuildFsmpMapping(fsmp, body, &onNaked, out);
            }
        }

        const auto& mappingSurface = reusePreviousAnchors && !remapOnRestShape ? body.positions : body.baseline;
        if (!reusePreviousAnchors && !rebuildOnWiderRestBody) {
            SKSE::log::warn(
                "[HCBF] FSMP mapping has no reusable previous anchors; using initial Body baseline bodyId={} name='{}' bodyGeneration={} fsmpVertices={}",
                fsmp.bodyId, fsmp.bodyName, body.generation, fsmp.positions.size());
        }
        out = {};
        out.bodyId = fsmp.bodyId;
        out.captureKey = fsmp.captureKey;
        out.trackingEpoch = fsmp.trackingEpoch;
        out.bodyGeneration = body.generation;
        out.bodyRevision = body.revision;
        out.ownerFormId = fsmp.ownerFormId;
        out.bodyName = fsmp.bodyName;
        out.baselinePositions = fsmp.positions;
        if (reusePreviousAnchors) {
            // Carried anchors are reprojected onto the new Body's current surface. On a
            // narrower Body, vertices outside its coverage follow its nearest edge, so the
            // anchor surface is only as wide as the smaller of the two. A later wider rest
            // Body then rebuilds the mapping.
            out.anchorBaselineIsRest = previous->anchorBaselineIsRest;
            out.anchorBaselineVertexCount = std::min(previous->anchorBaselineVertexCount, body.baseline.size());
        } else {
            out.anchorBaselineIsRest = body.baselineIsRest;
            out.anchorBaselineVertexCount = body.baseline.size();
        }
        out.vertices.reserve(fsmp.positions.size());

        // A collision mesh built for another body shape is fitted to the unmorphed Body first. Only the anchors use
        // the fitted positions; baselinePositions stay as authored, because they identify the mesh.
        std::shared_ptr<const CollisionFit> fit;
        if (!reusePreviousAnchors && body.baselineIsRest)
            fit = FitHairCollision(fsmp, body);
        const auto& authoredPositions = fit && !fit->positions.empty() ? fit->positions : fsmp.positions;

        std::vector<float> distances;
        std::vector<float> offsetMagnitudes;
        distances.reserve(fsmp.positions.size());
        offsetMagnitudes.reserve(fsmp.positions.size());
        std::size_t distanceOver1 = 0, distanceOver2 = 0, distanceOver5 = 0, distanceOver10 = 0;
        double distanceSum = 0.0;
        const auto mappingBuildStartedAtNs = SteadyNowNs();
        std::unique_ptr<BodyTriangleSpatialGrid> spatialGrid;
        const auto gridBuildStartedAtNs = SteadyNowNs();
        if (!reuseSameGenerationBarycentrics)
            spatialGrid = std::make_unique<BodyTriangleSpatialGrid>(mappingSurface, body.triangles);
        std::unique_ptr<SurfaceRim> rim;
        if (remapOnRestShape)
            rim = std::make_unique<SurfaceRim>(mappingSurface, body.triangles);
        std::map<std::uint32_t, std::vector<HoleQuery>> holes;
        const auto gridBuildElapsedMs = (SteadyNowNs() - gridBuildStartedAtNs) / 1.0e6;
        const auto nearestSearchStartedAtNs = SteadyNowNs();
        for (std::size_t i = 0; i < fsmp.positions.size(); ++i) {
            const auto& fsmpPosition = authoredPositions[i];
            if (!IsFiniteVec3(fsmpPosition))
                return false;

            ClosestTrianglePoint closest{};
            std::uint32_t closestTriangle = 0;
            float bestDistanceSquared = 0.0f;
            Vec3 offset{};

            if (reuseSameGenerationBarycentrics) {
                const auto& previousVertex = previous->vertices[i];
                if (previousVertex.triangle >= body.triangles.size() ||
                    !IsValidBarycentric(previousVertex.barycentric) ||
                    !IsFiniteVec3(previousVertex.offset)) {
                    return false;
                }
                closestTriangle = previousVertex.triangle;
                closest.barycentric = previousVertex.barycentric;
                const auto& tri = body.triangles[closestTriangle];
                if (tri.a >= body.positions.size() || tri.b >= body.positions.size() ||
                    tri.c >= body.positions.size()) {
                    return false;
                }
                closest.point = Add(Add(Multiply(body.positions[tri.a], closest.barycentric.x),
                                        Multiply(body.positions[tri.b], closest.barycentric.y)),
                                    Multiply(body.positions[tri.c], closest.barycentric.z));
                closest.distanceSquared = 0.0f;
                offset = previousVertex.offset;
            } else {
                const Vec3 query = remapOnRestShape ? previous->vertices[i].restBodyPoint :
                    (reusePreviousAnchors ? previous->vertices[i].closestBodyPoint : fsmpPosition);
                if (!IsFiniteVec3(query))
                    return false;
                bestDistanceSquared = std::numeric_limits<float>::max();
                const auto queryStamp = static_cast<std::uint32_t>(i + 1);
                if (!spatialGrid || !spatialGrid->FindClosest(
                        query, mappingSurface, body.triangles, queryStamp, closest, closestTriangle))
                    return false;
                bestDistanceSquared = closest.distanceSquared;
                if (const auto hole = rim ? rim->At(closestTriangle, closest.barycentric) : std::nullopt) {
                    // The new Body has a hole here (outfits can leave out what they cover) and the nearest surface is its rim.
                    // Measured from the vertex itself, the offset bridges the hole; the old one would pull the vertex onto
                    // the rim. Elsewhere the old offset is right: the vertex follows a body the outfit has shaped otherwise.
                    const auto& anchor = previous->vertices[i];
                    offset = Subtract(Add(anchor.restBodyPoint, anchor.restOffset), closest.point);
                    if (const float gap = std::sqrt(closest.distanceSquared); gap > kHoleMinGap && gap < kHoleMaxGap)
                        holes[*hole].push_back({static_cast<std::uint32_t>(i), anchor.restBodyPoint, gap});
                } else {
                    offset = remapOnRestShape ? previous->vertices[i].restOffset :
                        reusePreviousAnchors ? previous->vertices[i].offset : Subtract(fsmpPosition, closest.point);
                }
            }

            const float distance = std::sqrt(bestDistanceSquared);
            if (!std::isfinite(distance) || !IsFiniteVec3(offset))
                return false;
            // The rest anchor is kept from the first mapping, so a narrower Body in between does not wear it down.
            const Vec3 restPoint = reusePreviousAnchors ? previous->vertices[i].restBodyPoint : closest.point;
            const Vec3 restOffset = reusePreviousAnchors ? previous->vertices[i].restOffset : offset;
            out.vertices.push_back({closestTriangle, closest.barycentric, closest.point, distance, offset, restPoint, restOffset});
            distances.push_back(distance);
            offsetMagnitudes.push_back(std::sqrt(LengthSquared(offset)));
            distanceSum += distance;
            distanceOver1 += distance > 1.0f;
            distanceOver2 += distance > 2.0f;
            distanceOver5 += distance > 5.0f;
            distanceOver10 += distance > 10.0f;
        }
        if (reuseSameGenerationBarycentrics) {
            out.holes = previous->holes;
        } else if (!holes.empty()) {
            std::vector<HolePatch> patches;
            for (const auto& [rimId, queries] : holes) {
                if (auto patch = BuildHolePatch(queries, body.baseline); !patch.vertices.empty()) {
                    SKSE::log::info("[HCBF] hole in the body mesh: {} of {} collision vertices over it move as estimated from {} body vertices around it (largest gap {:.2f}, weight sum {:.2f})",
                                    patch.vertices.size(), queries.size(), patch.support.size(),
                                    std::max_element(queries.begin(), queries.end(), [](const auto& a, const auto& b) { return a.gap < b.gap; })->gap, patch.maxWeightSum);
                    patches.push_back(std::move(patch));
                }
            }
            if (!patches.empty())
                out.holes = std::make_shared<const std::vector<HolePatch>>(std::move(patches));
        }
        const auto nearestSearchElapsedMs = (SteadyNowNs() - nearestSearchStartedAtNs) / 1.0e6;
        const auto mappingBuildElapsedMs = (SteadyNowNs() - mappingBuildStartedAtNs) / 1.0e6;
        if (distances.empty() || out.vertices.size() != fsmp.positions.size())
            return false;

        const auto summarize = [](std::vector<float>& values, double q) {
            std::sort(values.begin(), values.end());
            const auto index = static_cast<std::size_t>(std::clamp(q, 0.0, 1.0) * (values.size() - 1));
            return values[index];
        };
        const double mean = distanceSum / distances.size();
        const float median = summarize(distances, 0.50);
        const float p95 = summarize(distances, 0.95);
        const float maxDistance = distances.back();
        const float offsetMedian = summarize(offsetMagnitudes, 0.50);
        const float offsetP95 = summarize(offsetMagnitudes, 0.95);
        const float offsetMax = offsetMagnitudes.back();
        SKSE::log::info(
            "[HCBF] FSMP mapping complete mode={} bodyId={} name='{}' bodyGeneration={} bodyRevision={} vertices={} bodyTriangles={} anchorDistanceMean={:.4f} median={:.4f} p95={:.4f} max={:.4f} over1={} over2={} over5={} over10={} offsetMedian={:.4f} offsetP95={:.4f} offsetMax={:.4f}",
            reuseSameGenerationBarycentrics ? "reuse-same-generation-barycentric" :
                (remapOnRestShape ? "remap-rest-anchor" : reusePreviousAnchors ? "remap-preserved-anchor" :
                    (rebuildOnWiderRestBody ? "rebuild-wider-rest-body" : "initial-fsmp-to-body")),
            fsmp.bodyId, fsmp.bodyName, body.generation, body.revision, fsmp.positions.size(), body.triangles.size(),
            mean, median, p95, maxDistance, distanceOver1, distanceOver2, distanceOver5,
            distanceOver10, offsetMedian, offsetP95, offsetMax);
        if (g_runtimeOptions.diagnosticsEnabled) {
            SKSE::log::info(
                "[HCBF][TIMING] mapping-build bodyId={} generation={} mode={} gridBuildMs={:.3f} nearestSearchMs={:.3f} mappingCoreMs={:.3f}",
                fsmp.bodyId, body.generation,
                reuseSameGenerationBarycentrics ? "reuse-same-generation-barycentric" :
                    (remapOnRestShape ? "remap-rest-anchor" : reusePreviousAnchors ? "remap-preserved-anchor" :
                        (rebuildOnWiderRestBody ? "rebuild-wider-rest-body" : "initial-fsmp-to-body")),
                gridBuildElapsedMs, nearestSearchElapsedMs, mappingBuildElapsedMs);
        }
        DumpFsmpMappingCsv(fsmp, body, out);
        return true;
    }

    // Current Body surface point + authored offset. Also moves the stored
    // anchors to the current surface, so the next Body mesh can take them over.
    std::vector<Vec3> ComputeRebuildPositions(const BodyDeformationSnapshot& body, FsmpMappingSnapshot& mapping,
                                              std::size_t& invalid)
    {
        invalid = 0;
        std::vector<Vec3> out(mapping.vertices.size());
        for (std::size_t i = 0; i < out.size(); ++i) {
            auto& vertex = mapping.vertices[i];
            out[i] = mapping.baselinePositions[i];
            if (vertex.triangle >= body.triangles.size() || !IsValidBarycentric(vertex.barycentric)) {
                ++invalid;
                continue;
            }
            const auto& tri = body.triangles[vertex.triangle];
            if (tri.a >= body.positions.size() || tri.b >= body.positions.size() || tri.c >= body.positions.size()) {
                ++invalid;
                continue;
            }
            const Vec3 point = Add(Add(Multiply(body.positions[tri.a], vertex.barycentric.x),
                                       Multiply(body.positions[tri.b], vertex.barycentric.y)),
                                   Multiply(body.positions[tri.c], vertex.barycentric.z));
            const Vec3 result = Add(point, vertex.offset);
            if (!IsFiniteVec3(point) || !IsFiniteVec3(result)) {
                ++invalid;
                continue;
            }
            vertex.closestBodyPoint = point;
            out[i] = result;
        }
        if (mapping.holes) {
            for (const auto& patch : *mapping.holes) {
                if (std::any_of(patch.support.begin(), patch.support.end(), [&](std::uint32_t i) { return i >= body.positions.size(); }))
                    continue;
                for (std::size_t i = 0; i < patch.vertices.size(); ++i) {
                    const auto [index, share] = patch.vertices[i];
                    Vec3 move{};
                    for (std::size_t j = 0; j < patch.support.size(); ++j)
                        move = Add(move, Multiply(Subtract(body.positions[patch.support[j]], patch.rest[j]), patch.weights[i * patch.support.size() + j]));
                    const auto& vertex = mapping.vertices[index];
                    const Vec3 estimated = Add(Add(vertex.restBodyPoint, vertex.restOffset), move);
                    if (IsFiniteVec3(estimated))
                        out[index] = Add(Multiply(estimated, share), Multiply(out[index], 1.0f - share));
                }
            }
        }
        mapping.anchorsRefreshedForRemap = invalid == 0;
        return out;
    }
