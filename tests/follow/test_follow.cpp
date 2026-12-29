// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Offline test of the calculations that make a hair collision follow the Body (no game, no mesh files needed). It uses the
// same source files as the plugin and a made-up torso, and replaces only the log and the settings.
#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

static std::vector<std::string> g_log;  // every line the calculations log

namespace SKSE::log {
    template <class... Args>
    void info(std::format_string<Args...> text, Args&&... args)
    {
        g_log.push_back(std::format(text, std::forward<Args>(args)...));
    }
    template <class... Args>
    void warn(std::format_string<Args...> text, Args&&... args)
    {
        g_log.push_back(std::format(text, std::forward<Args>(args)...));
    }
}

namespace {
    struct {
        bool rebuildMappingOnWiderRestBody{true};
        bool fitHairToBody{true};
        bool diagnosticsEnabled{true};
        bool supportBhunp{true};
        std::vector<std::string> extraBodyShapes;
    } g_runtimeOptions;

    std::int64_t SteadyNowNs()
    {
        return std::chrono::steady_clock::now().time_since_epoch().count();
    }

#include "../../src/detail/body_names.inl"
#include "../../src/detail/scene_walk.inl"
#include "../../src/detail/mesh_types.inl"
#include "../../src/detail/mesh_math.inl"
#include "../../src/detail/spatial_grid.inl"
#include "../../src/detail/collision_fit.inl"
    void DumpFsmpMappingCsv(const FsmpBaselineCapture&, const BodyDeformationSnapshot&, const FsmpMappingSnapshot&) {}
#include "../../src/detail/hole_fill.inl"
#include "../../src/detail/body_mapping.inl"
#include "../../src/detail/deformed_memory.inl"
#include "../../src/detail/skin_weights.inl"
}

static int g_failures = 0;
#define CHECK(cond, ...)                        \
    do {                                        \
        if (!(cond)) {                          \
            ++g_failures;                       \
            std::printf("  FAIL: %s  ", #cond); \
            std::printf(__VA_ARGS__);           \
            std::printf("\n");                  \
        }                                       \
    } while (0)

struct Mesh {
    std::vector<Vec3> positions;
    std::vector<Triangle> triangles;
};

// A body shape: where the point (angle around the torso, height 0..1) is. The size is close to that of a real body.
using Shape = std::function<Vec3(float angle, float height)>;

static Shape Torso(float chest, float waist, float hips)
{
    return [=](float angle, float height) {
        const float z = 65.0f + 45.0f * height;
        const float belt = std::exp(-std::pow((height - 0.4f) / 0.15f, 2.0f));
        const float low = std::exp(-std::pow(height / 0.2f, 2.0f));
        const float size = 1.0f + waist * belt + hips * low;
        Vec3 p{10.0f * size * std::cos(angle), 7.0f * size * std::sin(angle), z};
        for (const float side : {-1.0f, 1.0f}) {
            const float a = angle - (1.5708f + side * 0.45f);
            const float bump = std::exp(-(a * a) / 0.08f - std::pow((height - 0.7f) / 0.09f, 2.0f));
            p.y += chest * bump;
            p.z -= 0.2f * chest * bump;
        }
        return p;
    };
}

// Closed around the torso, open at the neck and at the bottom.
static Mesh Build(const Shape& shape, int around, int up, float from = 0.0f, float to = 1.0f)
{
    Mesh mesh;
    for (int j = 0; j <= up; ++j)
        for (int i = 0; i < around; ++i)
            mesh.positions.push_back(shape(6.2831853f * static_cast<float>(i) / static_cast<float>(around),
                                           from + (to - from) * static_cast<float>(j) / static_cast<float>(up)));
    const auto at = [&](int i, int j) { return static_cast<std::uint32_t>(j * around + i % around); };
    for (int j = 0; j < up; ++j)
        for (int i = 0; i < around; ++i) {
            mesh.triangles.push_back({at(i, j), at(i + 1, j), at(i + 1, j + 1)});
            mesh.triangles.push_back({at(i, j), at(i + 1, j + 1), at(i, j + 1)});
        }
    return mesh;
}

static float Distance(const Vec3& a, const Vec3& b)
{
    return std::sqrt(LengthSquared(Subtract(a, b)));
}

static float MaxDistance(const std::vector<Vec3>& a, const std::vector<Vec3>& b)
{
    if (a.size() != b.size())
        return std::numeric_limits<float>::max();
    float out = 0.0f;
    for (std::size_t i = 0; i < a.size(); ++i)
        out = std::max(out, Distance(a[i], b[i]));
    return out;
}

static const Shape kRest = Torso(0.0f, 0.0f, 0.0f);
static const Shape kLarge = Torso(6.0f, -0.15f, 0.25f);
static const Shape kOther = Torso(3.0f, 0.2f, -0.1f);

// What the plugin hands over: a Body whose unmorphed mesh is known, in its current shape.
static BodyDeformationSnapshot Body(const Shape& now, std::uint64_t generation, std::uint64_t revision = 1, int around = 72,
                                    int up = 60, float from = 0.0f, float to = 1.0f)
{
    const auto rest = Build(kRest, around, up, from, to);
    BodyDeformationSnapshot body;
    body.generation = generation;
    body.revision = revision;
    body.ownerFormId = 0x14;
    body.baseline = rest.positions;
    body.positions = Build(now, around, up, from, to).positions;
    body.triangles = rest.triangles;
    body.baselineIsRest = true;
    return body;
}

constexpr float kHairFrom = 0.3f, kHairTo = 0.95f;

// A collision mesh as BodySlide builds it for this body shape: the same surface with fewer vertices.
static FsmpBaselineCapture Hair(const Shape& shape, const char* name = "collision", int around = 36, int up = 26)
{
    auto mesh = Build(shape, around, up, kHairFrom, kHairTo);
    FsmpBaselineCapture hair;
    hair.bodyId = 1;
    hair.ownerFormId = 0x14;
    hair.bodyName = name;
    hair.positions = std::move(mesh.positions);
    hair.triangles = std::move(mesh.triangles);
    return hair;
}

// Moves the mesh away from the body by this distance.
static FsmpBaselineCapture Outside(FsmpBaselineCapture hair, float distance)
{
    const auto p = hair.positions;
    std::vector<Vec3> normals(p.size());
    for (const auto& t : hair.triangles) {
        const auto normal = FitCross(Subtract(p[t.b], p[t.a]), Subtract(p[t.c], p[t.a]));
        for (const auto i : {t.a, t.b, t.c})
            normals[i] = Add(normals[i], normal);
    }
    for (std::size_t i = 0; i < p.size(); ++i)
        hair.positions[i] = Add(p[i], Multiply(FitNormalize(normals[i]), distance));
    return hair;
}

struct Result {
    bool ok{false};
    std::size_t invalid{0};
    FsmpMappingSnapshot mapping;
    std::vector<Vec3> positions;
};

static Result Follow(const FsmpBaselineCapture& hair, const BodyDeformationSnapshot& body, const FsmpMappingSnapshot* previous = nullptr)
{
    Result out;
    out.ok = BuildFsmpMapping(hair, body, previous, out.mapping);
    CHECK(out.ok, "mapping failed");
    if (out.ok)
        out.positions = ComputeRebuildPositions(body, out.mapping, out.invalid);
    CHECK(out.invalid == 0, "%zu invalid vertices", out.invalid);
    return out;
}

static bool Logged(std::string_view text)
{
    return std::any_of(g_log.begin(), g_log.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
}

// The search with the grid must give exactly what looking at every triangle gives.
static void TestClosestPoint()
{
    std::printf("closest point on the body\n");
    std::mt19937 random(7);
    const auto body = Build(kLarge, 48, 40);
    BodyTriangleSpatialGrid grid(body.positions, body.triangles);
    std::uniform_real_distribution<float> x(-40, 40), y(-40, 40), z(40, 135);
    for (std::uint32_t i = 1; i <= 1500; ++i) {
        const Vec3 query{x(random), y(random), i % 50 ? z(random) : z(random) + 400.0f};
        ClosestTrianglePoint best{}, found{};
        std::uint32_t bestTriangle = 0, foundTriangle = 0;
        best.distanceSquared = std::numeric_limits<float>::max();
        for (std::uint32_t t = 0; t < body.triangles.size(); ++t) {
            const auto& tri = body.triangles[t];
            const auto candidate = ClosestPointOnTriangle(query, body.positions[tri.a], body.positions[tri.b], body.positions[tri.c]);
            if (candidate.distanceSquared < best.distanceSquared) {
                best = candidate;
                bestTriangle = t;
            }
        }
        CHECK(grid.FindClosest(query, body.positions, body.triangles, i, found, foundTriangle), "query %u", i);
        CHECK(foundTriangle == bestTriangle && found.distanceSquared == best.distanceSquared, "query %u: triangle %u instead of %u", i,
              foundTriangle, bestTriangle);
    }

    // No point of the triangle may be closer than the one returned, and the weights must describe that point.
    std::uniform_real_distribution<float> c(-5, 5), u(0, 1);
    for (int i = 0; i < 2000; ++i) {
        const Vec3 p{c(random), c(random), c(random)}, a{c(random), c(random), c(random)}, b{c(random), c(random), c(random)},
            d{c(random), c(random), c(random)};
        const auto hit = ClosestPointOnTriangle(p, a, b, d);
        const auto& w = hit.barycentric;
        CHECK(IsValidBarycentric(w), "weights %f %f %f", w.x, w.y, w.z);
        CHECK(Distance(Add(Add(Multiply(a, w.x), Multiply(b, w.y)), Multiply(d, w.z)), hit.point) < 1.0e-3f, "point and weights differ");
        CHECK(std::abs(std::sqrt(hit.distanceSquared) - Distance(p, hit.point)) < 1.0e-3f, "distance");
        for (int k = 0; k < 30; ++k) {
            float s = u(random), t = u(random);
            if (s + t > 1.0f) {
                s = 1.0f - s;
                t = 1.0f - t;
            }
            const Vec3 q = Add(a, Add(Multiply(Subtract(b, a), s), Multiply(Subtract(d, a), t)));
            CHECK(Distance(p, q) >= Distance(p, hit.point) - 1.0e-3f, "a closer point exists");
        }
    }
}

// The goal of HCBF: the same result as a collision mesh built in BodySlide for the current body shape.
static void TestFollowsBody()
{
    std::printf("follows a body change\n");
    // Every second vertex of the body around it, on the same heights: the target positions are known exactly.
    const auto hair = Hair(kRest, "exact", 36, 39);
    for (const auto& shape : {kRest, kLarge, kOther}) {
        const auto want = Hair(shape, "exact", 36, 39).positions;
        const auto got = Follow(hair, Body(shape, 1));
        CHECK(MaxDistance(got.positions, want) < 0.01f, "off by %f", MaxDistance(got.positions, want));
    }
    const auto still = Hair(kLarge, "exact", 36, 39).positions;
    CHECK(MaxDistance(hair.positions, still) > 5.0f, "the body change of this test is too small");

    // A mesh lying a little outside the body keeps that distance.
    const auto outside = Outside(hair, 0.1f);
    const auto got = Follow(outside, Body(kLarge, 1));
    for (std::size_t i = 0; i < got.positions.size(); ++i)
        CHECK(std::abs(Distance(got.positions[i], still[i]) - 0.1f) < 0.02f, "vertex %zu: distance %f", i, Distance(got.positions[i], still[i]));
}

static void TestNoDrift()
{
    std::printf("many body changes do not add up\n");
    const auto hair = Outside(Hair(kRest), 0.1f);
    auto mapping = Follow(hair, Body(kRest, 1)).mapping;
    const auto direct = Follow(hair, Body(kLarge, 1)).positions;
    std::uint64_t revision = 1;
    for (int i = 0; i < 60; ++i) {
        for (const auto& shape : {kOther, kLarge}) {
            g_log.clear();
            auto step = Follow(hair, Body(shape, 1, ++revision), &mapping);
            CHECK(Logged("mode=reuse-same-generation-barycentric"), "the mapping was built again");
            mapping = std::move(step.mapping);
        }
    }
    const auto large = Follow(hair, Body(kLarge, 1, ++revision), &mapping).positions;
    CHECK(MaxDistance(large, direct) == 0.0f, "off by %f", MaxDistance(large, direct));
    const auto back = Follow(hair, Body(kRest, 1, ++revision), &mapping).positions;
    CHECK(MaxDistance(back, hair.positions) < 1.0e-3f, "off by %f", MaxDistance(back, hair.positions));
}

// Another outfit brings another body mesh. The collision must end where it would be if it had been mapped to that one.
static void TestBodyMeshChange()
{
    std::printf("another body mesh\n");
    const auto hair = Hair(kRest);
    const auto want = Hair(kLarge).positions;
    auto mapping = Follow(hair, Body(kLarge, 1)).mapping;
    float worst = 0.0f;
    for (std::uint64_t generation = 2; generation < 30; ++generation) {
        g_log.clear();
        const bool other = generation % 2 == 0;
        // Same extent and vertex count, other topology.
        auto next = Follow(hair, other ? Body(kLarge, generation, 1, 60, 72, 0.0f, 1.0f) : Body(kLarge, generation, 1, 73, 59, 0.0f, 1.0f), &mapping);
        CHECK(Logged("mode=remap-rest-anchor") || Logged("mode=rebuild-wider-rest-body"), "unexpected way of mapping");
        worst = std::max(worst, MaxDistance(next.positions, want));
        mapping = std::move(next.mapping);
    }
    CHECK(worst < 0.35f, "off by %f", worst);
}

// Fixed in v0.4.1: another hair was worn while the body changed, so the stored live anchors are out of date.
static void TestOldAnchors()
{
    std::printf("body changed while another hair was worn\n");
    const auto hair = Hair(kRest);
    const auto old = Follow(hair, Body(kRest, 1)).mapping;
    CHECK(old.anchorsRefreshedForRemap, "anchors should be usable for another mesh");
    g_log.clear();
    const auto got = Follow(hair, Body(kLarge, 2), &old);
    CHECK(Logged("mode=remap-rest-anchor"), "unexpected way of mapping");
    const auto fresh = Follow(hair, Body(kLarge, 2));
    CHECK(MaxDistance(got.positions, fresh.positions) < 1.0e-3f, "off by %f", MaxDistance(got.positions, fresh.positions));
}

static void TestPartialBody()
{
    std::printf("outfit with a partial body in between\n");
    const auto hair = Hair(kRest);
    const auto full = Follow(hair, Body(kLarge, 1));
    // Only the chest is left.
    const auto partial = Follow(hair, Body(kLarge, 2, 1, 40, 20, 0.55f, 1.0f), &full.mapping);
    CHECK(partial.mapping.anchorBaselineVertexCount < full.mapping.anchorBaselineVertexCount, "extent of the partial body not recorded");
    g_log.clear();
    const auto again = Follow(hair, Body(kLarge, 3), &partial.mapping);
    CHECK(Logged("mode=rebuild-wider-rest-body"), "the full body must be mapped anew");
    CHECK(MaxDistance(again.positions, full.positions) == 0.0f, "off by %f", MaxDistance(again.positions, full.positions));

    g_runtimeOptions.rebuildMappingOnWiderRestBody = false;
    const auto kept = Follow(hair, Body(kLarge, 3), &partial.mapping);
    g_runtimeOptions.rebuildMappingOnWiderRestBody = true;
    CHECK(kept.mapping.anchorBaselineVertexCount == partial.mapping.anchorBaselineVertexCount, "carried anchors do not become wider");
    CHECK(MaxDistance(kept.positions, full.positions) < 1.0e-3f, "off by %f", MaxDistance(kept.positions, full.positions));
}

// An outfit whose body mesh lacks the front . The vertices over the hole must stay where they are, whichever way the mapping was made.
static void TestHoleInBody()
{
    std::printf("outfit with a hole in its body mesh\n");
    const auto naked = Build(kRest, 72, 60);
    const auto holed = [&](const Shape& now, std::uint64_t generation, float half) {
        auto body = Body(now, generation);
        std::erase_if(body.triangles, [&](const Triangle& t) {
            const auto& p = body.baseline[t.a];
            return p.y > 0.0f && std::abs(p.x) < half && std::abs(p.z - 95.0f) < half;
        });
        body.naked = std::make_shared<const NakedBody>(NakedBody{naked.positions, naked.triangles});
        return body;
    };
    const auto hair = Hair(kRest);
    const auto full = Follow(hair, Body(kRest, 1));
    const auto changed = Follow(hair, holed(kRest, 2, 3.5f), &full.mapping);
    CHECK(Logged("mode=remap-rest-anchor"), "carried over");
    CHECK(MaxDistance(changed.positions, hair.positions) < 0.05f, "moved by %.3f", MaxDistance(changed.positions, hair.positions));

    std::uint64_t generation = 10;
    for (const Shape& now : {kLarge, kOther}) {
        const auto truth = Follow(hair, Body(now, 1)).positions;  // the whole body is there
        g_log.clear();
        const auto worn = Follow(hair, holed(now, ++generation, 3.5f), &full.mapping);
        CHECK(worn.mapping.holes && worn.mapping.holes->size() == 1 && worn.mapping.holes->front().maxWeightSum < kHoleMaxWeightSum, "no estimate");
        auto rimOnly = worn.mapping;
        rimOnly.holes = nullptr;
        std::size_t invalid = 0;
        const auto rim = ComputeRebuildPositions(holed(now, generation, 3.5f), rimOnly, invalid);
        CHECK(MaxDistance(worn.positions, truth) < 0.5f && MaxDistance(worn.positions, truth) < 0.6f * MaxDistance(rim, truth),
              "off the real body by %.3f, with the rim alone %.3f", MaxDistance(worn.positions, truth), MaxDistance(rim, truth));
        // The same after loading, after another outfit of that kind, and with the anchors reused.
        const auto loaded = Follow(hair, holed(now, generation, 3.5f));
        CHECK(MaxDistance(worn.positions, loaded.positions) < 0.001f, "loaded %.4f", MaxDistance(worn.positions, loaded.positions));
        const auto again = Follow(hair, holed(now, ++generation, 3.5f), &worn.mapping);
        CHECK(MaxDistance(worn.positions, again.positions) < 0.001f, "again %.4f", MaxDistance(worn.positions, again.positions));
        const auto reused = Follow(hair, holed(now, generation, 3.5f), &again.mapping);
        CHECK(Logged("reuse-same-generation") && MaxDistance(worn.positions, reused.positions) < 0.001f, "reused %.4f", MaxDistance(worn.positions, reused.positions));
        const auto whole = Follow(hair, Body(now, ++generation), &reused.mapping);
        CHECK(!whole.mapping.holes && MaxDistance(whole.positions, truth) < 0.001f, "full body again %.4f", MaxDistance(whole.positions, truth));
        // Too large for an estimate: the rim's movement, nothing wild.
        const auto large = Follow(hair, holed(now, ++generation, 12.0f), &full.mapping);
        CHECK(!large.mapping.holes && MaxDistance(large.positions, truth) < 8.0f, "large hole %.3f", MaxDistance(large.positions, truth));
    }
}

// An outfit that has the whole body, but shapes it (seen in game: a bikini armour with a chest of its own). The collision has to
// lie on that body, not to keep the naked shape.
static void TestReshapedBody()
{
    std::printf("outfit with a reshaped body\n");
    const auto hair = Hair(kLarge);  // the naked body is the large one here
    auto naked = Body(kLarge, 1);
    naked.baseline = naked.positions;
    const auto full = Follow(hair, naked);
    auto pressed = Body(Torso(3.0f, -0.15f, 0.25f), 2, 1, 73, 59);
    pressed.baseline = pressed.positions;
    const auto worn = Follow(hair, pressed, &full.mapping);
    BodyTriangleSpatialGrid grid(pressed.positions, pressed.triangles);
    float worst = 0.0f, moved = 0.0f;
    std::uint32_t stamp = 0;
    for (std::size_t i = 0; i < worn.positions.size(); ++i) {
        ClosestTrianglePoint closest{};
        std::uint32_t triangle = 0;
        CHECK(grid.FindClosest(worn.positions[i], pressed.positions, pressed.triangles, ++stamp, closest, triangle), "no surface");
        worst = std::max(worst, std::sqrt(closest.distanceSquared));
        moved = std::max(moved, Distance(worn.positions[i], hair.positions[i]));
    }
    CHECK(moved > 1.5f && worst < 0.35f, "moved %.3f, off the new body by %.3f", moved, worst);
}

// Loading a save with an outfit on must give the same shape as putting the outfit on (wrong up to v0.6.3).
static void TestLoadedInOutfit()
{
    std::printf("save loaded with the outfit on\n");
    const auto withNaked = [](BodyDeformationSnapshot body, const Shape& naked) {
        const auto mesh = Build(naked, 72, 60);
        body.naked = std::make_shared<const NakedBody>(NakedBody{mesh.positions, mesh.triangles});
        return body;
    };
    auto naked = Body(kLarge, 1);
    naked.baseline = naked.positions;
    const auto outfit = [&](const Shape& rest, const Shape& now, std::uint64_t generation, bool hole) {
        auto body = Body(rest, generation, 1, 73, 59);
        body.baseline = body.positions;
        body.positions = Build(now, 73, 59).positions;
        if (hole)
            std::erase_if(body.triangles, [&](const Triangle& t) {
                const auto& p = body.baseline[t.a];
                return p.y < -4.0f && p.z > 85.0f && p.z < 100.0f;
            });
        return withNaked(std::move(body), kLarge);
    };
    const Shape pressed = Torso(3.0f, -0.15f, 0.25f), pressedNow = Torso(4.5f, -0.05f, 0.35f);
    for (const bool hole : {false, true}) {
        for (const auto& hair : {Hair(kLarge), Outside(Hair(kLarge), 0.4f), Hair(kRest)}) {
            const auto body = outfit(pressed, pressedNow, 2, hole);
            const auto before = Follow(hair, naked);
            const auto worn = Follow(hair, body, &before.mapping);
            g_log.clear();
            const auto loaded = Follow(hair, body);
            CHECK(Logged("mode=remap-rest-anchor"), "not tied to the naked body");
            CHECK(MaxDistance(loaded.positions, worn.positions) < 1.0e-3f, "hole=%d differ by %.4f", hole, MaxDistance(loaded.positions, worn.positions));
            // Undressed afterwards, and dressed again.
            const auto undressed = Follow(hair, naked, &loaded.mapping);
            CHECK(MaxDistance(undressed.positions, before.positions) < 1.0e-3f, "naked again: %.4f", MaxDistance(undressed.positions, before.positions));
            const auto again = Follow(hair, body, &undressed.mapping);
            CHECK(MaxDistance(again.positions, worn.positions) < 1.0e-3f, "dressed again: %.4f", MaxDistance(again.positions, worn.positions));
        }
    }
    // The outfit's own body is reported as the same surface, and the plain way stays as it was.
    auto direct = outfit(pressed, pressedNow, 2, false);
    direct.naked = nullptr;
    const auto old = Follow(Hair(kLarge), direct);
    const auto now = Follow(Hair(kLarge), outfit(pressed, pressedNow, 2, false));
    CHECK(MaxDistance(old.positions, now.positions) > 1.0f, "the test must show the bug");
    // A body of another kind is not used.
    auto other = Body(kLarge, 3);
    other.baseline = other.positions;
    auto far = Build(kLarge, 72, 60);
    for (auto& p : far.positions)
        p.y += 12.0f;
    other.naked = std::make_shared<const NakedBody>(NakedBody{far.positions, far.triangles});
    g_log.clear();
    Follow(Hair(kLarge), other);
    CHECK(Logged("tied to it directly") && Logged("mode=initial-fsmp-to-body"), "another body was used");
}

static void TestNotReused()
{
    std::printf("the mapping of another mesh is not reused\n");
    const auto hair = Hair(kRest);
    const auto old = Follow(hair, Body(kLarge, 1)).mapping;
    auto moved = hair;
    for (auto& p : moved.positions)
        p.z += 0.2f;
    auto renamed = hair;
    renamed.bodyName = "another";
    auto owner = hair;
    owner.ownerFormId = 0x99;
    for (const auto& other : {moved, renamed, owner}) {
        g_log.clear();
        const auto got = Follow(other, Body(kLarge, 1), &old);
        CHECK(Logged("mode=initial-fsmp-to-body"), "reused");
        CHECK(MaxDistance(got.positions, Follow(other, Body(kLarge, 1)).positions) == 0.0f, "result depends on the other mesh");
    }
}

static void TestFit()
{
    std::printf("collision mesh built for another body\n");
    const auto rest = Build(kRest, 72, 60);
    const auto toSurface = [&](const std::vector<Vec3>& points) {
        BodyTriangleSpatialGrid grid(rest.positions, rest.triangles);
        std::vector<float> out;
        std::uint32_t stamp = 0;
        for (const auto& p : points) {
            ClosestTrianglePoint hit{};
            std::uint32_t triangle = 0;
            grid.FindClosest(p, rest.positions, rest.triangles, ++stamp, hit, triangle);
            out.push_back(std::sqrt(hit.distanceSquared));
        }
        std::sort(out.begin(), out.end());
        return std::pair{out[out.size() / 2], out[out.size() * 9 / 10]};
    };

    const auto foreign = Hair(kOther, "foreign");
    const auto [before, before90] = toSurface(foreign.positions);
    const auto fit = FitCollisionToBody(foreign.positions, foreign.triangles, rest.positions, rest.triangles, true);
    CHECK(fit.mismatch && fit.positions.size() == foreign.positions.size(), "not fitted (median %f, 90%% %f)", before, before90);
    if (!fit.positions.empty()) {
        const auto [after, after90] = toSurface(fit.positions);
        CHECK(after < 0.15f && after90 < 0.3f, "median %f -> %f, 90%% %f -> %f", before, after, before90, after90);
        CHECK(std::abs(fit.maxMove - MaxDistance(fit.positions, foreign.positions)) < 1.0e-4f, "max move");
    }
    const auto off = FitCollisionToBody(foreign.positions, foreign.triangles, rest.positions, rest.triangles, false);
    CHECK(off.mismatch && off.positions.empty(), "FitToBody=0 must only report");
    const auto own = Hair(kRest);
    const auto same = FitCollisionToBody(own.positions, own.triangles, rest.positions, rest.triangles, true);
    CHECK(!same.mismatch && same.positions.empty(), "a mesh that fits must stay as it is");

    // Together with the mapping: ends on the surface of the current body.
    g_log.clear();
    const auto got = Follow(foreign, Body(kLarge, 1));
    CHECK(Logged("[HCBF][FIT]"), "not fitted");
    CHECK(MaxDistance(got.mapping.baselinePositions, foreign.positions) == 0.0f, "the authored positions identify the mesh");
    const auto large = Build(kLarge, 72, 60);
    BodyTriangleSpatialGrid grid(large.positions, large.triangles);
    std::vector<float> distances;
    std::uint32_t stamp = 0;
    for (const auto& p : got.positions) {
        ClosestTrianglePoint hit{};
        std::uint32_t triangle = 0;
        grid.FindClosest(p, large.positions, large.triangles, ++stamp, hit, triangle);
        distances.push_back(std::sqrt(hit.distanceSquared));
    }
    std::sort(distances.begin(), distances.end());
    CHECK(distances[distances.size() / 2] < 0.2f, "median %f", distances[distances.size() / 2]);
}

static void TestBadInput()
{
    std::printf("bad input\n");
    const auto hair = Hair(kRest);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    FsmpMappingSnapshot out;
    const auto refused = [&](const FsmpBaselineCapture& h, const BodyDeformationSnapshot& b) { return !BuildFsmpMapping(h, b, nullptr, out); };
    auto body = Body(kLarge, 1);
    body.positions[5].x = nan;
    CHECK(refused(hair, body), "body position");
    body = Body(kLarge, 1);
    body.baseline[5].y = nan;
    CHECK(refused(hair, body), "body baseline");
    for (const auto part : {&Triangle::a, &Triangle::b, &Triangle::c}) {
        body = Body(kLarge, 1);
        body.triangles[3].*part = static_cast<std::uint32_t>(body.positions.size());
        CHECK(refused(hair, body), "triangle index");
    }
    body = Body(kLarge, 1);
    body.positions.pop_back();
    CHECK(refused(hair, body), "different vertex counts");
    body = Body(kLarge, 1);
    body.triangles.clear();
    CHECK(refused(hair, body), "no triangles");
    auto bad = hair;
    bad.positions[7].z = nan;
    CHECK(refused(bad, Body(kLarge, 1)), "hair position");
    CHECK(refused(FsmpBaselineCapture{}, Body(kLarge, 1)), "no hair");

    // A vertex that cannot be computed stays where the author put it, and the anchors are not carried on.
    auto mapping = Follow(hair, Body(kLarge, 1)).mapping;
    mapping.vertices[4].triangle = 0xFFFFFFFF;
    mapping.vertices[6].barycentric.x = nan;
    std::size_t invalid = 0;
    const auto positions = ComputeRebuildPositions(Body(kLarge, 1), mapping, invalid);
    CHECK(invalid == 2, "%zu", invalid);
    CHECK(Distance(positions[4], hair.positions[4]) == 0.0f && Distance(positions[6], hair.positions[6]) == 0.0f, "moved");
    CHECK(!mapping.anchorsRefreshedForRemap, "incomplete anchors must not be reused");
}

static void TestBodyNames()
{
    std::printf("body shape names\n");
    CHECK((NakedShapeNames("3BA1") == std::vector<std::string>{"3BA1", "3BA"}), "naked body of a numbered shape");
    CHECK(IsAttachedModelName(" (46011D4A)[1]/ (460144E7) [ 1%]") && IsAttachedModelName("Torso (00000D67)[0]/Skin (00000D64) [100%]"), "attached model");
    CHECK(!IsAttachedModelName("3BA") && !IsAttachedModelName("Body [Ovl0]") && !IsAttachedModelName(""), "ordinary names");
    CHECK((NakedShapeNames("3BA") == std::vector<std::string>{"3BA"}), "naked body of a plain shape");
    for (const auto name : {"3BA", "3BA1", "3BA12", "Softbody", "Softbody2", "GTC", "BaseShape", "BaseShape1"})
        CHECK(IsBodyShape(name), "%s", name);
    for (const auto name : {"", "1", "3", "3B", "3BA_Vagina", "3BA_Anus", "3BA 1", "Body [Ovl0]", "Body [SOvl0]", "BaseShapeVagina2", "Hands", "Feet",
                            "body_brs", "VirtualHairCollision_2", "CK_FemCol_Body", "colWigMid", "3ba"})
        CHECK(!IsBodyShape(name), "%s", name);
    // An exact name wins when both are worn.
    CHECK(IsPrimaryBodyShape("3BA") && !IsPrimaryBodyShape("3BA1") && !IsPrimaryBodyShape("BaseShape"), "priority");
    g_runtimeOptions.supportBhunp = false;
    CHECK(!IsBodyShape("BaseShape") && !IsBodyShape("BaseShape1") && IsBodyShape("3BA1"), "BHUNP=0");
    g_runtimeOptions.extraBodyShapes = {"my body", "baseshape"};
    CHECK(IsBodyShape("My Body") && IsBodyShape("BaseShape") && !IsBodyShape("My Body2") && !IsBodyShape("My"), "Shapes=");
    g_runtimeOptions.supportBhunp = true;
    g_runtimeOptions.extraBodyShapes.clear();
}

// Stand-ins for the game's nodes. The child array behaves like the game's: size() leaves out empty slots, and taking a child
// out leaves its slot empty until something new is attached.
struct FakeObject;
struct FakeNode;

struct FakeChildren {
    std::vector<std::shared_ptr<FakeObject>> slots;
    std::uint16_t used{0};  // slots in use, empty ones included
    std::uint16_t capacity() const { return static_cast<std::uint16_t>(slots.size()); }
    std::uint16_t free_idx() const { return used; }
    std::uint16_t size() const { return static_cast<std::uint16_t>(std::count_if(slots.begin(), slots.end(), [](const auto& s) { return s != nullptr; })); }
    const std::shared_ptr<FakeObject>& operator[](std::uint32_t i) const { return slots.at(i); }
};

struct FakeObject {
    explicit FakeObject(std::string text) : name(std::move(text)) {}
    virtual ~FakeObject() = default;
    virtual FakeNode* AsNode() { return nullptr; }
    std::string name;
};

struct FakeNode : FakeObject {
    using FakeObject::FakeObject;
    FakeNode* AsNode() override { return this; }
    const FakeChildren& GetChildren() const { return children; }
    std::shared_ptr<FakeObject> Attach(std::shared_ptr<FakeObject> child, bool firstFree = true)
    {
        for (std::uint16_t i = 0; firstFree && i < children.used; ++i)
            if (!children.slots[i])
                return children.slots[i] = child;
        if (children.used == children.slots.size())
            children.slots.resize(children.slots.size() + 4);  // room to spare, as in the game
        return children.slots[children.used++] = child;
    }
    void Detach(const std::string& child)
    {
        for (auto& slot : children.slots)
            if (slot && slot->name == child) {
                slot.reset();
                return;
            }
    }
    FakeChildren children;
};

static std::vector<FakeObject*> Find(FakeObject* root, const std::string& name)
{
    std::vector<FakeObject*> out;
    WalkTree(root, [&](FakeObject* object) {
        if (object->name == name)
            out.push_back(object);
        return false;
    });
    return out;
}

// Finding the meshes of a character while it changes clothes and hair.
static void TestSearch()
{
    std::printf("finding meshes on a character\n");
    const auto shape = [](const char* name) { return std::make_shared<FakeObject>(name); };
    FakeNode root("root");
    const auto skeleton = std::make_shared<FakeNode>("skeleton");
    const auto bone = std::make_shared<FakeNode>("bone");
    skeleton->Attach(bone);
    bone->Attach(shape("amulet"));
    root.Attach(skeleton);
    for (const char* name : {"boots", "gloves", "3BA", "plate"})
        root.Attach(shape(name));
    const auto face = std::make_shared<FakeNode>("face");
    face->Attach(shape("hair"));
    face->Attach(shape("collision"));
    root.Attach(face);
    const auto count = [&](const char* name) { return Find(&root, name).size(); };
    CHECK(count("3BA") == 1 && count("collision") == 1 && count("amulet") == 1 && count("root") == 1, "at the start");

    // The bug of v0.3.0 to v0.6.2: taking clothes off leaves empty slots, and the head comes after them.
    root.Detach("boots");
    root.Detach("gloves");
    CHECK(root.children.size() < root.children.free_idx(), "the test needs an empty slot");
    CHECK(count("collision") == 1 && count("hair") == 1 && count("3BA") == 1, "behind empty slots");

    // Another outfit: the new body is another object with the same name, in any slot.
    const auto* oldBody = Find(&root, "3BA").at(0);
    const auto keep = root.children;  // keeps the old one alive, so that its address is not used again
    root.Detach("3BA");
    CHECK(count("3BA") == 0, "body taken off");
    root.Attach(shape("3BA"));
    CHECK(count("3BA") == 1 && Find(&root, "3BA").at(0) != oldBody, "new body");
    root.Attach(shape("3BA"), false);
    CHECK(count("3BA") == 2, "two bodies during a change");

    // The hair goes and comes back, also inside a head with an empty slot.
    face->Detach("hair");
    CHECK(count("collision") == 1, "first shape of the head gone");
    face->Detach("collision");
    CHECK(count("collision") == 0, "hair taken off");
    face->Attach(shape("collision"));
    CHECK(count("collision") == 1, "hair is back");
    root.Detach("face");
    CHECK(count("collision") == 0, "head taken off");
    root.Attach(face);
    CHECK(count("collision") == 1, "head is back");

    // Parents first, children in order, and the walk stops when asked to.
    FakeNode small("a");
    const auto inner = std::make_shared<FakeNode>("b");
    inner->Attach(shape("c"));
    small.Attach(inner);
    small.Attach(shape("d"));
    std::string order;
    CHECK(!WalkTree<FakeObject>(&small, [&](FakeObject* o) { order += o->name; return false; }), "walked to the end");
    CHECK(order == "abcd", "order %s", order.c_str());
    order.clear();
    CHECK(WalkTree<FakeObject>(&small, [&](FakeObject* o) { order += o->name; return o->name == "c"; }) && order == "abc", "stopped at %s", order.c_str());
    CHECK(!WalkTree<FakeObject>(nullptr, [](FakeObject*) { return true; }), "no character");
    FakeNode empty("empty");
    CHECK(Find(&empty, "empty").size() == 1, "node without children");
}

// The mesh is replaced by a copy after every rebuild (reported with v0.6.3): the shape must not drift.
static void TestCopiedMesh()
{
    std::printf("copied collision mesh\n");
    const auto authored = Build(kRest, 24, 20).positions;
    const auto deform = [](std::vector<Vec3> positions) {
        for (auto& p : positions)
            p = {p.x * 1.2f, p.y * 1.2f, p.z + 1.0f};
        return positions;
    };
    const auto cycles = [&](bool remember) {
        DeformedMeshMemory memory;
        auto mesh = authored;
        int rebuilds = 0;
        for (int i = 0; i < 10; ++i) {
            const auto* known = remember ? memory.Authored("player|hair", mesh) : nullptr;
            const auto start = known ? *known : mesh;
            const auto result = deform(start);
            float delta = 0.0f;
            for (std::size_t v = 0; v < result.size(); ++v)
                delta = std::max(delta, LengthSquared(Subtract(result[v], mesh[v])));
            if (delta < 0.0001f)
                continue;
            memory.Remember("player|hair", start, result);
            mesh = result;  // the copy holds what was written
            ++rebuilds;
        }
        float drift = 0.0f;
        const auto expected = deform(authored);
        for (std::size_t v = 0; v < mesh.size(); ++v)
            drift = std::max(drift, std::sqrt(LengthSquared(Subtract(mesh[v], expected[v]))));
        return std::pair{rebuilds, drift};
    };
    const auto [rebuilds, drift] = cycles(true);
    CHECK(rebuilds == 1 && drift < 0.001f, "rebuilds %d drift %.3f", rebuilds, drift);
    const auto [without, stretched] = cycles(false);
    CHECK(without == 10 && stretched > 5.0f, "the test must show the bug: %d %.3f", without, stretched);

    DeformedMeshMemory memory;
    const auto first = deform(authored);
    memory.Remember("player|hair", authored, first);
    CHECK(!memory.Authored("other|hair", first), "another actor");
    CHECK(!memory.Authored("player|hair", authored), "the authored mesh itself is not a result");
    for (int i = 0; i < 3; ++i) {
        auto later = first;
        for (auto& p : later)
            p.z += static_cast<float>(i + 1);
        memory.Remember("player|hair", authored, later);
    }
    CHECK(memory.Authored("player|hair", first), "a copy of an earlier shape");
    for (int i = 0; i < 40; ++i) {
        auto other = authored;
        other[0].x += static_cast<float>(i + 1);
        memory.Remember("player|hair", other, deform(other));
    }
    CHECK(!memory.Authored("player|hair", first), "old entries are dropped");
}

static void TestSkinWeights()
{
    std::printf("weights for baked collisions\n");
    float worst = 0.0f;
    for (int i = 0; i <= 10000; ++i) {
        const float value = static_cast<float>(i) / 10000.0f;
        worst = std::max(worst, std::abs(HalfToFloat(WeightToHalf(value)) - value));
    }
    CHECK(worst < 0.0005f && WeightToHalf(1.0f) == 0x3C00 && WeightToHalf(0.5f) == 0x3800, "half %.6f", worst);

    const std::vector<VertexWeights> body{{{0, 1.0f}}, {{1, 0.5f}, {2, 0.5f}}, {{3, 1.0f}}};
    const auto blended = BlendWeights(body, {0, 1, 2}, {0.5f, 0.5f, 0.0f}, {0, 1, 0, 3});  // bone 2 counts as bone 0
    CHECK(blended.size() == 2 && blended[0].first == 0 && std::abs(blended[0].second - 0.75f) < 1e-5f, "blend %zu", blended.size());
    CHECK(BlendWeights(body, {2, 2, 2}, {1.0f, 0.0f, 0.0f}, {0, 1, 2, kNoBone}).empty(), "a bone without a target");
    const std::vector<VertexWeights> many{{{0, 0.3f}, {1, 0.25f}, {2, 0.2f}, {3, 0.15f}, {4, 0.1f}}};
    const auto four = BlendWeights(many, {0, 0, 0}, {1.0f, 0.0f, 0.0f}, {0, 1, 2, 3, 4});
    float total = 0.0f;
    for (const auto& w : four)
        total += w.second;
    CHECK(four.size() == 4 && std::abs(total - 1.0f) < 1e-5f, "four bones %zu %.4f", four.size(), total);

    const std::string shape = "<per-triangle-shape name=\"SMPA_Body\"><margin>1</margin></per-triangle-shape>";
    const std::string heavy = "<bone-default><mass>0.3</mass></bone-default>";
    CHECK(ShapeBonesStayFixed("<system>" + shape + heavy + "</system>", "smpa_body"), "shape first");
    CHECK(!ShapeBonesStayFixed("<system>" + heavy + shape + "</system>", "smpa_body"), "shape after a mass");
    CHECK(ShapeBonesStayFixed(heavy + "<bone-default><mass>0</mass></bone-default>" + shape, "smpa_body"), "mass reset");
    CHECK(ShapeBonesStayFixed("<bone-default name=\"x\"><mass>1</mass></bone-default>" + shape, "smpa_body"), "named default");
    CHECK(!ShapeBonesStayFixed("<!--" + shape + "-->", "smpa_body") && !ShapeBonesStayFixed(shape, "smpa_bod"), "absent");
}

int main()
{
    TestSkinWeights();
    TestCopiedMesh();
    TestSearch();
    TestBodyNames();
    TestClosestPoint();
    TestFollowsBody();
    TestNoDrift();
    TestBodyMeshChange();
    TestOldAnchors();
    TestPartialBody();
    TestHoleInBody();
    TestReshapedBody();
    TestLoadedInOutfit();
    TestNotReused();
    TestFit();
    TestBadInput();
    if (g_failures)
        std::printf("RESULT: %d check(s) FAILED\n", g_failures);
    else
        std::printf("RESULT: all checks passed\n");
    return g_failures ? 1 : 0;
}
