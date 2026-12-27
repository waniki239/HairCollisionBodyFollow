// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: raises a hair collision mesh to the outside of the worn armor. No game types, also used by
// tests/follow. Included by main.cpp inside its private namespace, after collision_fit.inl. Runs on the rebuild worker.
//
// Every vertex looks along its normal for the outermost armor surface within the limit. The heights are then spread to the
// neighbours, so that fur, chains and spikes become one smooth surface.

    constexpr float kArmorSampleSpacing = 0.5f;
    constexpr float kArmorReach = 0.7f;  // how far beside the normal a piece of armor still counts
    constexpr float kArmorMargin = 0.1f;
    constexpr int kArmorSpreadPasses = 12;
    constexpr int kArmorSmoothPasses = 4;

    struct ArmorRaise {
        std::vector<Vec3> positions;  // empty when nothing was raised
        std::size_t raised{0};
        float median{0.0f};
        float max{0.0f};
    };

    class ArmorSamples {
    public:
        ArmorSamples(const ArmorSurface& armor, const Vec3& low, const Vec3& high)
        {
            const auto inside = [&](const Vec3& p) {
                return p.x >= low.x && p.y >= low.y && p.z >= low.z && p.x <= high.x && p.y <= high.y && p.z <= high.z;
            };
            for (const auto& t : armor.triangles) {
                if (t.a >= armor.positions.size() || t.b >= armor.positions.size() || t.c >= armor.positions.size())
                    continue;
                const auto &a = armor.positions[t.a], &b = armor.positions[t.b], &c = armor.positions[t.c];
                if (!IsFiniteVec3(a) || !IsFiniteVec3(b) || !IsFiniteVec3(c) || (!inside(a) && !inside(b) && !inside(c)))
                    continue;
                const Vec3 ab = Subtract(b, a), ac = Subtract(c, a);
                const Vec3 normal = FitNormalize(FitCross(ab, ac));
                const float longest = std::sqrt(std::max({LengthSquared(ab), LengthSquared(ac), LengthSquared(Subtract(c, b))}));
                const int steps = std::clamp(static_cast<int>(std::ceil(longest / kArmorSampleSpacing)), 1, 60);
                for (int i = 0; i <= steps; ++i)
                    for (int j = 0; i + j <= steps; ++j) {
                        const Vec3 p = Add(a, Add(Multiply(ab, static_cast<float>(i) / static_cast<float>(steps)),
                                                  Multiply(ac, static_cast<float>(j) / static_cast<float>(steps))));
                        if (inside(p))
                            cells_[Key(p)].push_back({p, normal});
                    }
            }
        }

        // Height of the outermost armor surface above `point` that faces the same way, 0 when there is none.
        float Height(const Vec3& point, const Vec3& normal, float limit) const
        {
            float best = 0.0f;
            std::array<std::int32_t, 3> last{};
            bool any = false;
            for (float along = 0.0f; along <= limit + kCell; along += kCell * 0.5f) {
                const auto center = Key(Add(point, Multiply(normal, std::min(along, limit))));
                if (any && center == last)
                    continue;
                any = true;
                last = center;
                for (std::int32_t x = -1; x <= 1; ++x)
                    for (std::int32_t y = -1; y <= 1; ++y)
                        for (std::int32_t z = -1; z <= 1; ++z) {
                            const auto it = cells_.find({center[0] + x, center[1] + y, center[2] + z});
                            if (it == cells_.end())
                                continue;
                            for (const auto& sample : it->second) {
                                const Vec3 to = Subtract(sample.position, point);
                                const float height = Dot(to, normal);
                                if (height > best && height <= limit && Dot(sample.normal, normal) > 0.0f &&
                                    LengthSquared(to) - height * height < kArmorReach * kArmorReach)
                                    best = height;
                            }
                        }
            }
            return best;
        }

    private:
        struct Sample {
            Vec3 position, normal;
        };
        struct Hash {
            std::size_t operator()(const std::array<std::int32_t, 3>& key) const noexcept
            {
                return static_cast<std::size_t>(static_cast<std::uint32_t>(key[0]) * 73856093u ^
                                                static_cast<std::uint32_t>(key[1]) * 19349663u ^
                                                static_cast<std::uint32_t>(key[2]) * 83492791u);
            }
        };
        static constexpr float kCell = 1.0f;
        static std::array<std::int32_t, 3> Key(const Vec3& p)
        {
            return {static_cast<std::int32_t>(std::floor(p.x / kCell)), static_cast<std::int32_t>(std::floor(p.y / kCell)),
                    static_cast<std::int32_t>(std::floor(p.z / kCell))};
        }
        std::unordered_map<std::array<std::int32_t, 3>, std::vector<Sample>, Hash> cells_;
    };

    ArmorRaise RaiseToArmor(const std::vector<Vec3>& positions, const std::vector<Triangle>& triangles, const ArmorSurface& armor, float limit)
    {
        ArmorRaise out;
        if (positions.empty() || triangles.empty() || armor.triangles.empty() || !(limit > 0.0f) ||
            !std::all_of(positions.begin(), positions.end(), IsFiniteVec3))
            return out;

        std::vector<std::uint32_t> first;
        const auto weld = FitWeld(positions, first);
        const auto count = first.size();
        std::vector<Vec3> base(count), normals(count);
        Vec3 low = positions.front(), high = low, center{};
        for (std::size_t i = 0; i < count; ++i) {
            const auto& p = base[i] = positions[first[i]];
            low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
            high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
            center = Add(center, Multiply(p, 1.0f / static_cast<float>(count)));
        }
        std::set<std::pair<std::uint32_t, std::uint32_t>> edges;
        for (const auto& t : triangles) {
            if (t.a >= positions.size() || t.b >= positions.size() || t.c >= positions.size())
                return out;
            const std::uint32_t a = weld[t.a], b = weld[t.b], c = weld[t.c];
            if (a == b || b == c || a == c)
                continue;
            const Vec3 normal = FitCross(Subtract(base[b], base[a]), Subtract(base[c], base[a]));
            for (const auto i : {a, b, c})
                normals[i] = Add(normals[i], normal);
            edges.insert(std::minmax(a, b));
            edges.insert(std::minmax(b, c));
            edges.insert(std::minmax(a, c));
        }
        // Average of the neighbours; a vertex without neighbours keeps its value.
        const auto spread = [&]<class T>(const std::vector<T>& values, auto add, auto scale) {
            std::vector<T> sum(count);
            std::vector<float> degree(count, 0.0f);
            for (const auto& [a, b] : edges) {
                sum[a] = add(sum[a], values[b]);
                sum[b] = add(sum[b], values[a]);
                ++degree[a];
                ++degree[b];
            }
            for (std::size_t i = 0; i < count; ++i)
                sum[i] = degree[i] > 0.0f ? scale(sum[i], 1.0f / degree[i]) : values[i];
            return sum;
        };
        double outward = 0.0;
        for (std::size_t i = 0; i < count; ++i) {
            normals[i] = FitNormalize(normals[i]);
            outward += normals[i].x * (base[i].x - center.x) + normals[i].y * (base[i].y - center.y);
        }
        for (int pass = 0; pass < 30; ++pass) {
            const auto mean = spread(normals, Add, Multiply);
            for (std::size_t i = 0; i < count; ++i)
                normals[i] = FitNormalize(Add(normals[i], mean[i]));
        }
        if (outward < 0.0)
            for (auto& normal : normals)
                normal = Multiply(normal, -1.0f);

        const Vec3 room{limit + 1.0f, limit + 1.0f, limit + 1.0f};
        const ArmorSamples samples(armor, Subtract(low, room), Add(high, room));
        std::vector<float> needed(count, 0.0f);
        bool any = false;
        for (std::size_t i = 0; i < count; ++i) {
            if (const float height = samples.Height(base[i], normals[i], limit); height > 0.0f) {
                needed[i] = height + kArmorMargin;
                any = true;
            }
        }
        if (!any)
            return out;

        const auto add = [](float a, float b) { return a + b; };
        const auto scale = [](float a, float b) { return a * b; };
        auto height = needed;
        for (int pass = 0; pass < kArmorSpreadPasses + kArmorSmoothPasses; ++pass) {
            const auto mean = spread(height, add, scale);
            for (std::size_t i = 0; i < count; ++i) {
                const float smooth = 0.5f * (height[i] + mean[i]);
                height[i] = pass < kArmorSpreadPasses ? std::max(needed[i], smooth) : smooth;
            }
        }

        out.positions = positions;
        for (std::size_t i = 0; i < positions.size(); ++i)
            out.positions[i] = Add(positions[i], Multiply(normals[weld[i]], height[weld[i]]));
        std::vector<float> raised;
        for (const float value : height)
            if (value > 0.05f)
                raised.push_back(value);
        out.raised = raised.size();
        if (!raised.empty()) {
            std::sort(raised.begin(), raised.end());
            out.median = raised[raised.size() / 2];
            out.max = raised.back();
        }
        return out;
    }
