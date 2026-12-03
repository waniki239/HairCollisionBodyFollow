// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
    // Exact spatial broad phase for Body triangle nearest-point queries.
    // Every triangle is inserted into all cells touched by its AABB. A query
    // expands neighboring cell shells until the nearest unvisited cell is
    // farther away than the best exact triangle distance. This preserves the
    // exhaustive search result, including the original lowest-index tie break.
    class BodyTriangleSpatialGrid {
    public:
        explicit BodyTriangleSpatialGrid(const std::vector<Vec3>& positions,
                                         const std::vector<Triangle>& triangles)
        {
            if (positions.empty() || triangles.empty())
                return;

            Vec3 minimum = positions.front();
            for (const auto& position : positions) {
                minimum.x = std::min(minimum.x, position.x);
                minimum.y = std::min(minimum.y, position.y);
                minimum.z = std::min(minimum.z, position.z);
            }
            origin_ = {minimum.x - 1.0e-4f, minimum.y - 1.0e-4f, minimum.z - 1.0e-4f};

            marks_.assign(triangles.size(), 0);
            for (std::uint32_t triangleIndex = 0; triangleIndex < triangles.size(); ++triangleIndex) {
                const auto& triangle = triangles[triangleIndex];
                const auto& a = positions[triangle.a];
                const auto& b = positions[triangle.b];
                const auto& c = positions[triangle.c];
                const Vec3 low{
                    std::min({a.x, b.x, c.x}),
                    std::min({a.y, b.y, c.y}),
                    std::min({a.z, b.z, c.z})
                };
                const Vec3 high{
                    std::max({a.x, b.x, c.x}),
                    std::max({a.y, b.y, c.y}),
                    std::max({a.z, b.z, c.z})
                };
                CellKey first{}, last{};
                if (!ToCell(low, first) || !ToCell(high, last)) {
                    oversizedTriangles_.push_back(triangleIndex);
                    continue;
                }

                const auto nx = static_cast<std::uint64_t>(static_cast<std::int64_t>(last.x) - first.x + 1);
                const auto ny = static_cast<std::uint64_t>(static_cast<std::int64_t>(last.y) - first.y + 1);
                const auto nz = static_cast<std::uint64_t>(static_cast<std::int64_t>(last.z) - first.z + 1);
                if (nx == 0 || ny == 0 || nz == 0 || nx * ny > kMaxCellsPerTriangle ||
                    nx * ny * nz > kMaxCellsPerTriangle) {
                    oversizedTriangles_.push_back(triangleIndex);
                    continue;
                }

                for (std::int32_t x = first.x; x <= last.x; ++x) {
                    for (std::int32_t y = first.y; y <= last.y; ++y) {
                        for (std::int32_t z = first.z; z <= last.z; ++z)
                            cells_[{x, y, z}].push_back(triangleIndex);
                    }
                }
            }
            valid_ = !cells_.empty() || !oversizedTriangles_.empty();
        }

        bool FindClosest(const Vec3& query,
                         const std::vector<Vec3>& positions,
                         const std::vector<Triangle>& triangles,
                         std::uint32_t queryStamp,
                         ClosestTrianglePoint& closest,
                         std::uint32_t& closestTriangle)
        {
            if (!valid_ || !IsFiniteVec3(query) || queryStamp == 0 || marks_.size() != triangles.size())
                return FindClosestExhaustive(query, positions, triangles, closest, closestTriangle);

            CellKey center{};
            if (!ToCell(query, center))
                return FindClosestExhaustive(query, positions, triangles, closest, closestTriangle);

            bool found = false;
            float bestDistanceSquared = std::numeric_limits<float>::max();
            closestTriangle = 0;
            const auto testTriangle = [&](std::uint32_t triangleIndex) {
                if (marks_[triangleIndex] == queryStamp)
                    return;
                marks_[triangleIndex] = queryStamp;
                const auto& triangle = triangles[triangleIndex];
                const auto candidate = ClosestPointOnTriangle(
                    query, positions[triangle.a], positions[triangle.b], positions[triangle.c]);
                if (!std::isfinite(candidate.distanceSquared) || candidate.distanceSquared < 0.0f ||
                    !IsFiniteVec3(candidate.point) || !IsValidBarycentric(candidate.barycentric))
                    return;
                if (!found || candidate.distanceSquared < bestDistanceSquared ||
                    (candidate.distanceSquared == bestDistanceSquared && triangleIndex < closestTriangle)) {
                    found = true;
                    bestDistanceSquared = candidate.distanceSquared;
                    closest = candidate;
                    closestTriangle = triangleIndex;
                }
            };

            for (const auto triangleIndex : oversizedTriangles_)
                testTriangle(triangleIndex);

            for (std::int32_t radius = 0; radius <= kMaxSearchRadius; ++radius) {
                for (std::int32_t x = center.x - radius; x <= center.x + radius; ++x) {
                    for (std::int32_t y = center.y - radius; y <= center.y + radius; ++y) {
                        for (std::int32_t z = center.z - radius; z <= center.z + radius; ++z) {
                            if (radius != 0 &&
                                std::max({std::abs(x - center.x), std::abs(y - center.y), std::abs(z - center.z)}) != radius)
                                continue;
                            const auto it = cells_.find({x, y, z});
                            if (it == cells_.end())
                                continue;
                            for (const auto triangleIndex : it->second)
                                testTriangle(triangleIndex);
                        }
                    }
                }

                if (found) {
                    const double leftX = static_cast<double>(origin_.x) + (center.x - radius) * kCellSize;
                    const double rightX = static_cast<double>(origin_.x) + (center.x + radius + 1) * kCellSize;
                    const double leftY = static_cast<double>(origin_.y) + (center.y - radius) * kCellSize;
                    const double rightY = static_cast<double>(origin_.y) + (center.y + radius + 1) * kCellSize;
                    const double leftZ = static_cast<double>(origin_.z) + (center.z - radius) * kCellSize;
                    const double rightZ = static_cast<double>(origin_.z) + (center.z + radius + 1) * kCellSize;
                    const double lowerBound = std::min({
                        static_cast<double>(query.x) - leftX, rightX - query.x,
                        static_cast<double>(query.y) - leftY, rightY - query.y,
                        static_cast<double>(query.z) - leftZ, rightZ - query.z
                    });
                    if (lowerBound * lowerBound > static_cast<double>(bestDistanceSquared))
                        return true;
                }
            }

            // A distant/out-of-range query may need many empty shells. Fall back
            // to the reference exhaustive scan rather than spending unbounded time.
            return FindClosestExhaustive(query, positions, triangles, closest, closestTriangle);
        }

    private:
        struct CellKey {
            std::int32_t x{}, y{}, z{};
            bool operator==(const CellKey&) const = default;
        };
        struct CellKeyHash {
            std::size_t operator()(const CellKey& key) const noexcept
            {
                std::uint64_t hash = 14695981039346656037ULL;
                const auto mix = [&hash](std::uint32_t value) {
                    hash ^= value;
                    hash *= 1099511628211ULL;
                };
                mix(static_cast<std::uint32_t>(key.x));
                mix(static_cast<std::uint32_t>(key.y));
                mix(static_cast<std::uint32_t>(key.z));
                return static_cast<std::size_t>(hash);
            }
        };

        bool ToCell(const Vec3& position, CellKey& cell) const noexcept
        {
            const auto convert = [](float value, float origin, std::int32_t& output) {
                const double coordinate = std::floor((static_cast<double>(value) - origin) / kCellSize);
                if (!std::isfinite(coordinate) ||
                    coordinate < static_cast<double>(std::numeric_limits<std::int32_t>::min() + kMaxSearchRadius + 1) ||
                    coordinate > static_cast<double>(std::numeric_limits<std::int32_t>::max() - kMaxSearchRadius - 1))
                    return false;
                output = static_cast<std::int32_t>(coordinate);
                return true;
            };
            return convert(position.x, origin_.x, cell.x) &&
                   convert(position.y, origin_.y, cell.y) &&
                   convert(position.z, origin_.z, cell.z);
        }

        bool FindClosestExhaustive(const Vec3& query,
                                   const std::vector<Vec3>& positions,
                                   const std::vector<Triangle>& triangles,
                                   ClosestTrianglePoint& closest,
                                   std::uint32_t& closestTriangle) const
        {
            bool found = false;
            float bestDistanceSquared = std::numeric_limits<float>::max();
            for (std::uint32_t triangleIndex = 0; triangleIndex < triangles.size(); ++triangleIndex) {
                const auto& triangle = triangles[triangleIndex];
                const auto candidate = ClosestPointOnTriangle(
                    query, positions[triangle.a], positions[triangle.b], positions[triangle.c]);
                if (!std::isfinite(candidate.distanceSquared) || candidate.distanceSquared < 0.0f ||
                    !IsFiniteVec3(candidate.point) || !IsValidBarycentric(candidate.barycentric))
                    continue;
                if (!found || candidate.distanceSquared < bestDistanceSquared) {
                    found = true;
                    bestDistanceSquared = candidate.distanceSquared;
                    closest = candidate;
                    closestTriangle = triangleIndex;
                }
            }
            return found;
        }

        static constexpr float kCellSize = 3.0f;
        static constexpr std::uint64_t kMaxCellsPerTriangle = 256;
        static constexpr std::int32_t kMaxSearchRadius = 64;
        Vec3 origin_{};
        bool valid_{};
        std::unordered_map<CellKey, std::vector<std::uint32_t>, CellKeyHash> cells_;
        std::vector<std::uint32_t> oversizedTriangles_;
        std::vector<std::uint32_t> marks_;
    };

