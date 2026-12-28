// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: moves the collision vertices over a hole in an outfit's body mesh. No game types, also used by
// tests/follow. Included by main.cpp inside its private namespace, before body_mapping.inl.
//
// Outfits often leave out the part of the body they cover, for example the middle of each breast. When the Body changes, that
// part would move farther than the rim of the hole. Its movement is estimated from the body around the hole (biharmonic
// interpolation with a linear part; r^3 is as exact but its weights are five times as large). The weights depend on the unmorphed shape only and are calculated once per mapping.

    constexpr float kHoleMinGap = 0.25f;        // closer to the rim, the rim itself is good enough
    constexpr float kHoleFullGap = 4.0f;        // up to here the estimate is used, then it fades into the rim's movement
    constexpr float kHoleMaxGap = 6.0f;
    constexpr float kHoleMaxSize = 16.0f;       // a larger one (a whole back or arm) cannot be estimated
    constexpr float kHoleSupportDistance = 3.0f;
    constexpr std::size_t kHoleSupport = 150;
    constexpr std::size_t kHoleMinSupport = 20;
    constexpr double kHoleMaxWeightSum = 6.0;   // more would multiply small differences

    struct HoleQuery {
        std::uint32_t vertex{};  // of the collision mesh
        Vec3 rest{};             // its place on the naked body
        float gap{};             // distance to the rim
    };

    // Solves a*x = b for all right-hand sides in b (rows of n). False when a is singular.
    bool SolveDense(std::vector<double>& a, std::size_t n, std::vector<std::vector<double>>& rightSides)
    {
        for (std::size_t column = 0; column < n; ++column) {
            std::size_t pivot = column;
            for (std::size_t row = column + 1; row < n; ++row) {
                if (std::abs(a[row * n + column]) > std::abs(a[pivot * n + column]))
                    pivot = row;
            }
            if (!(std::abs(a[pivot * n + column]) > 1.0e-12))
                return false;
            if (pivot != column) {
                std::swap_ranges(a.begin() + static_cast<std::ptrdiff_t>(pivot * n), a.begin() + static_cast<std::ptrdiff_t>((pivot + 1) * n),
                                 a.begin() + static_cast<std::ptrdiff_t>(column * n));
                for (auto& b : rightSides)
                    std::swap(b[pivot], b[column]);
            }
            for (std::size_t row = column + 1; row < n; ++row) {
                const double factor = a[row * n + column] / a[column * n + column];
                if (factor == 0.0)
                    continue;
                for (std::size_t k = column + 1; k < n; ++k)
                    a[row * n + k] -= factor * a[column * n + k];
                for (auto& b : rightSides)
                    b[row] -= factor * b[column];
            }
        }
        for (auto& b : rightSides) {
            for (std::size_t row = n; row-- > 0;) {
                for (std::size_t k = row + 1; k < n; ++k)
                    b[row] -= a[row * n + k] * b[k];
                b[row] /= a[row * n + row];
            }
        }
        return true;
    }

    // One hole. An empty patch means that the rim has to do.
    HolePatch BuildHolePatch(const std::vector<HoleQuery>& hole, const std::vector<Vec3>& surface)
    {
        if (hole.empty())
            return {};
        Vec3 low = hole.front().rest, high = low;
        for (const auto& query : hole) {
            low = {std::min(low.x, query.rest.x), std::min(low.y, query.rest.y), std::min(low.z, query.rest.z)};
            high = {std::max(high.x, query.rest.x), std::max(high.y, query.rest.y), std::max(high.z, query.rest.z)};
        }
        if (std::max({high.x - low.x, high.y - low.y, high.z - low.z}) > kHoleMaxSize)
            return {};

        // The body around the hole, one vertex per place, thinned out evenly.
        std::vector<std::uint32_t> around;
        std::set<std::array<std::int64_t, 3>> places;
        for (std::uint32_t i = 0; i < surface.size(); ++i) {
            const auto& p = surface[i];
            constexpr float d = kHoleSupportDistance;
            if (p.x < low.x - d || p.y < low.y - d || p.z < low.z - d || p.x > high.x + d || p.y > high.y + d || p.z > high.z + d)
                continue;
            if (std::none_of(hole.begin(), hole.end(), [&](const HoleQuery& q) { return LengthSquared(Subtract(q.rest, p)) < d * d; }))
                continue;
            if (places.insert({std::llround(p.x * 1000.0), std::llround(p.y * 1000.0), std::llround(p.z * 1000.0)}).second)
                around.push_back(i);
        }
        if (around.size() < kHoleMinSupport)
            return {};
        HolePatch patch;
        std::vector<float> distance(around.size(), std::numeric_limits<float>::max());
        for (std::size_t next = 0; patch.support.size() < std::min(kHoleSupport, around.size());) {
            patch.support.push_back(around[next]);
            const auto& chosen = surface[around[next]];
            for (std::size_t i = 0; i < around.size(); ++i)
                distance[i] = std::min(distance[i], LengthSquared(Subtract(surface[around[i]], chosen)));
            next = static_cast<std::size_t>(std::max_element(distance.begin(), distance.end()) - distance.begin());
        }

        const Vec3 center = Multiply(Add(low, high), 0.5f);
        const double scale = 1.0 / std::max({high.x - low.x, high.y - low.y, high.z - low.z, 1.0f});
        const auto place = [&](const Vec3& p) {
            return std::array<double, 3>{(p.x - center.x) * scale, (p.y - center.y) * scale, (p.z - center.z) * scale};
        };
        const auto kernel = [](const std::array<double, 3>& a, const std::array<double, 3>& b) {
            const double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
            return -std::sqrt(x * x + y * y + z * z);
        };
        const auto count = patch.support.size();
        const auto n = count + 4;
        std::vector<std::array<double, 3>> points(count);
        for (std::size_t i = 0; i < count; ++i)
            points[i] = place(surface[patch.support[i]]);
        std::vector<double> matrix(n * n, 0.0);
        for (std::size_t i = 0; i < count; ++i) {
            for (std::size_t j = 0; j < count; ++j)
                matrix[i * n + j] = kernel(points[i], points[j]);
            matrix[i * n + i] += 1.0e-6;
            matrix[i * n + count] = matrix[count * n + i] = 1.0;
            for (std::size_t k = 0; k < 3; ++k)
                matrix[i * n + count + 1 + k] = matrix[(count + 1 + k) * n + i] = points[i][k];
        }
        std::vector<std::vector<double>> weights;
        for (const auto& query : hole) {
            const auto p = place(query.rest);
            auto& row = weights.emplace_back(n);
            for (std::size_t i = 0; i < count; ++i)
                row[i] = kernel(p, points[i]);
            row[count] = 1.0;
            for (std::size_t k = 0; k < 3; ++k)
                row[count + 1 + k] = p[k];
        }
        if (!SolveDense(matrix, n, weights))
            return {};
        for (std::size_t i = 0; i < hole.size(); ++i) {
            double sum = 0.0;
            for (std::size_t j = 0; j < count; ++j)
                sum += std::abs(weights[i][j]);
            const float share = std::clamp((kHoleMaxGap - hole[i].gap) / (kHoleMaxGap - kHoleFullGap), 0.0f, 1.0f);
            if (!(sum <= kHoleMaxWeightSum) || share <= 0.0f)
                continue;
            patch.vertices.push_back({hole[i].vertex, share});
            patch.maxWeightSum = std::max(patch.maxWeightSum, static_cast<float>(sum));
            for (std::size_t j = 0; j < count; ++j)
                patch.weights.push_back(static_cast<float>(weights[i][j]));
        }
        if (patch.vertices.empty())
            return {};
        for (const auto index : patch.support)
            patch.rest.push_back(surface[index]);
        return patch;
    }
