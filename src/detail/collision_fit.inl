// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: fits a hair collision mesh that was built for another body shape to the unmorphed Body.
// Included by main.cpp inside its private namespace, before BuildFsmpMapping. Runs on the mapping worker thread.
//
// The mesh is moved in small steps. In each step every vertex is pulled to the closest Body surface point that faces
// the same way, while neighbours are kept moving together; the coupling is relaxed step by step. Vertices without a
// valid partner (neck and hands beyond the edge of the Body mesh) just follow their neighbours.

    // A mesh counts as built for another shape from these distances on. The second one catches a mesh that fits most of
    // the body but not, for example, the breasts.
    constexpr float kFitMismatch = 0.3f;     // median
    constexpr float kFitMismatchP90 = 0.5f;  // 90th percentile
    constexpr double kFitMinMatched = 0.3;  // share of vertices that must have a partner on the Body
    constexpr int kFitSteps = 12;
    constexpr int kFitRelaxations = 60;
    constexpr float kFitCouplingFirst = 20.0f;
    constexpr float kFitCouplingLast = 0.5f;
    constexpr float kFitClearance = 0.05f;

    struct CollisionFit {
        bool mismatch{false};
        float medianBefore{0.0f};
        float medianAfter{0.0f};
        float p90Before{0.0f};
        float p90After{0.0f};
        float maxMove{0.0f};
        std::vector<Vec3> positions;  // empty when the mesh was not fitted
    };

    Vec3 FitCross(const Vec3& a, const Vec3& b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    Vec3 FitNormalize(const Vec3& v)
    {
        const float length = std::sqrt(LengthSquared(v));
        return length > 1.0e-12f ? Multiply(v, 1.0f / length) : Vec3{};
    }

    // Vertices split along UV seams share one point.
    std::vector<std::uint32_t> FitWeld(const std::vector<Vec3>& positions, std::vector<std::uint32_t>& firstOf)
    {
        std::map<std::array<std::int64_t, 3>, std::uint32_t> points;
        std::vector<std::uint32_t> out(positions.size());
        firstOf.clear();
        for (std::uint32_t i = 0; i < positions.size(); ++i) {
            const auto& p = positions[i];
            const std::array<std::int64_t, 3> key{std::llround(p.x * 1.0e4), std::llround(p.y * 1.0e4), std::llround(p.z * 1.0e4)};
            const auto [it, added] = points.try_emplace(key, static_cast<std::uint32_t>(firstOf.size()));
            if (added)
                firstOf.push_back(i);
            out[i] = it->second;
        }
        return out;
    }

    class CollisionFitter {
    public:
        CollisionFitter(const std::vector<Vec3>& surface, const std::vector<Triangle>& triangles) :
            surface_(surface), triangles_(triangles), grid_(surface, triangles)
        {
            std::vector<std::uint32_t> first;
            const auto weld = FitWeld(surface, first);
            std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
            const auto edge = [&](std::uint32_t a, std::uint32_t b) { return std::minmax(weld[a], weld[b]); };
            for (const auto& t : triangles) {
                ++edges[edge(t.b, t.c)];
                ++edges[edge(t.a, t.c)];
                ++edges[edge(t.a, t.b)];
            }
            normals_.reserve(triangles.size());
            openEdges_.reserve(triangles.size());
            for (const auto& t : triangles) {
                normals_.push_back(FitNormalize(FitCross(Subtract(surface[t.b], surface[t.a]), Subtract(surface[t.c], surface[t.a]))));
                openEdges_.push_back({edges[edge(t.b, t.c)] == 1, edges[edge(t.a, t.c)] == 1, edges[edge(t.a, t.b)] == 1});
            }
        }

        // Closest surface point. False on an open edge of the Body: the vertex lies beyond the mesh.
        bool Closest(const Vec3& point, Vec3& target, Vec3& normal, float& distance)
        {
            ClosestTrianglePoint closest{};
            std::uint32_t triangle = 0;
            if (!grid_.FindClosest(point, surface_, triangles_, ++stamp_, closest, triangle))
                return false;
            target = closest.point;
            normal = normals_[triangle];
            distance = std::sqrt(closest.distanceSquared);
            const auto& open = openEdges_[triangle];
            const auto& b = closest.barycentric;
            return !((open[0] && b.x < 1.0e-4f) || (open[1] && b.y < 1.0e-4f) || (open[2] && b.z < 1.0e-4f));
        }

        // Median and 90th percentile of the distance to the Body.
        std::pair<float, float> Distance(const std::vector<Vec3>& points, double& matched)
        {
            std::vector<float> distances;
            const auto step = std::max<std::size_t>(1, points.size() / 1500);
            std::size_t count = 0;
            for (std::size_t i = 0; i < points.size(); i += step, ++count) {
                Vec3 target{}, normal{};
                float distance = 0.0f;
                if (Closest(points[i], target, normal, distance))
                    distances.push_back(distance);
            }
            matched = count ? static_cast<double>(distances.size()) / static_cast<double>(count) : 0.0;
            if (distances.empty())
                return {};
            std::sort(distances.begin(), distances.end());
            return {distances[distances.size() / 2], distances[distances.size() * 9 / 10]};
        }

        std::vector<Vec3> Fit(const std::vector<Vec3>& positions, const std::vector<Triangle>& triangles)
        {
            std::vector<std::uint32_t> first;
            const auto weld = FitWeld(positions, first);
            const auto count = first.size();
            std::vector<Vec3> base(count);
            for (std::size_t i = 0; i < count; ++i)
                base[i] = positions[first[i]];
            std::vector<Triangle> faces;
            std::set<std::pair<std::uint32_t, std::uint32_t>> edgeSet;
            for (const auto& t : triangles) {
                const Triangle f{weld[t.a], weld[t.b], weld[t.c]};
                if (f.a == f.b || f.b == f.c || f.a == f.c)
                    continue;
                faces.push_back(f);
                edgeSet.insert(std::minmax(f.a, f.b));
                edgeSet.insert(std::minmax(f.b, f.c));
                edgeSet.insert(std::minmax(f.a, f.c));
            }
            const std::vector<std::pair<std::uint32_t, std::uint32_t>> edges(edgeSet.begin(), edgeSet.end());
            std::vector<float> degree(count, 0.0f);
            for (const auto& [a, b] : edges) {
                ++degree[a];
                ++degree[b];
            }

            std::vector<Vec3> move(count), pull(count), sum(count), normals(count);
            std::vector<float> weight(count);
            for (int step = 0; step < kFitSteps; ++step) {
                std::fill(normals.begin(), normals.end(), Vec3{});
                const auto at = [&](std::uint32_t i) { return Add(base[i], move[i]); };
                for (const auto& f : faces) {
                    const Vec3 a = at(f.a);
                    const Vec3 n = FitCross(Subtract(at(f.b), a), Subtract(at(f.c), a));
                    for (const auto i : {f.a, f.b, f.c})
                        normals[i] = Add(normals[i], n);
                }
                for (std::uint32_t i = 0; i < count; ++i) {
                    Vec3 target{}, normal{};
                    float distance = 0.0f;
                    const bool valid = Closest(at(i), target, normal, distance) && Dot(FitNormalize(normals[i]), normal) > 0.3f;
                    weight[i] = valid ? 1.0f : 0.0f;
                    pull[i] = valid ? Subtract(Add(target, Multiply(normal, kFitClearance)), base[i]) : Vec3{};
                }
                const float coupling = kFitCouplingFirst *
                    std::pow(kFitCouplingLast / kFitCouplingFirst, static_cast<float>(step) / (kFitSteps - 1));
                for (int pass = 0; pass < kFitRelaxations; ++pass) {
                    std::fill(sum.begin(), sum.end(), Vec3{});
                    for (const auto& [a, b] : edges) {
                        sum[a] = Add(sum[a], move[b]);
                        sum[b] = Add(sum[b], move[a]);
                    }
                    for (std::size_t i = 0; i < count; ++i) {
                        const float total = weight[i] + coupling * degree[i];
                        if (total > 0.0f)
                            move[i] = Multiply(Add(pull[i], Multiply(sum[i], coupling)), 1.0f / total);
                    }
                }
            }
            std::vector<Vec3> out(positions.size());
            for (std::size_t i = 0; i < out.size(); ++i)
                out[i] = Add(positions[i], move[weld[i]]);
            return out;
        }

    private:
        const std::vector<Vec3>& surface_;
        const std::vector<Triangle>& triangles_;
        BodyTriangleSpatialGrid grid_;
        std::vector<Vec3> normals_;
        std::vector<std::array<bool, 3>> openEdges_;
        std::uint32_t stamp_{0};
    };

    CollisionFit FitCollisionToBody(const std::vector<Vec3>& positions, const std::vector<Triangle>& triangles,
                                    const std::vector<Vec3>& surface, const std::vector<Triangle>& surfaceTriangles, bool enabled)
    {
        CollisionFit out;
        CollisionFitter fitter(surface, surfaceTriangles);
        double matched = 0.0;
        std::tie(out.medianBefore, out.p90Before) = fitter.Distance(positions, matched);
        out.medianAfter = out.medianBefore;
        out.p90After = out.p90Before;
        out.mismatch = matched >= kFitMinMatched && (out.medianBefore > kFitMismatch || out.p90Before > kFitMismatchP90);
        if (!out.mismatch || !enabled || triangles.empty())
            return out;
        auto fitted = fitter.Fit(positions, triangles);
        const auto [median, p90] = fitter.Distance(fitted, matched);
        if (!std::all_of(fitted.begin(), fitted.end(), [](const Vec3& v) { return IsFiniteVec3(v); }) ||
            median + p90 >= out.medianBefore + out.p90Before)
            return out;
        out.medianAfter = median;
        out.p90After = p90;
        for (std::size_t i = 0; i < fitted.size(); ++i)
            out.maxMove = std::max(out.maxMove, std::sqrt(LengthSquared(Subtract(fitted[i], positions[i]))));
        out.positions = std::move(fitted);
        return out;
    }
