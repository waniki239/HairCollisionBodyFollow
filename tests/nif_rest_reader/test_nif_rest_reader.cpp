// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Offline self-check for src/detail/nif_rest_reader.inl (no game, no Python needed).
// Usage: test_nif_rest_reader <file.nif> [more.nif ...]
// For every file: parses shape "3BA" and checks invariants, then checks that
// truncated copies are rejected or parsed without crashing (build with
// sanitizers or /fsanitize=address to also catch memory errors).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

struct Vec3 { float x{}, y{}, z{}; };
struct Triangle {
    std::uint32_t a{}, b{}, c{};
    bool operator==(const Triangle&) const = default;
};
#include "../../src/detail/nif_rest_reader.inl"

static int g_failures = 0;
#define CHECK(cond, ...)                                              \
    do {                                                              \
        if (!(cond)) {                                                \
            ++g_failures;                                             \
            std::printf("  FAIL: %s  ", #cond);                       \
            std::printf(__VA_ARGS__);                                 \
            std::printf("\n");                                        \
        }                                                             \
    } while (0)

static bool ReadFile(const char* path, std::vector<std::uint8_t>& bytes)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !bytes.empty();
}

static void TestFile(const char* path)
{
    std::printf("%s\n", path);
    std::vector<std::uint8_t> bytes;
    if (!ReadFile(path, bytes)) {
        ++g_failures;
        std::printf("  FAIL: cannot read file\n");
        return;
    }
    NifRestShape shape;
    std::string error;
    if (!ParseNifRestShape(bytes.data(), bytes.size(), "3BA", shape, error)) {
        // Files without a 3BA shape (rings, boots, ...) are expected misses.
        std::printf("  no usable 3BA shape (%s) - skipped\n", error.c_str());
        return;
    }
    const std::size_t n = shape.positions.size();
    std::printf("  vertices=%zu partitions=%u triangles=%zu known=%zu\n", n, shape.partitionCount,
                shape.triangles.size(), shape.known.empty() ? n : shape.knownCount);
    CHECK(n > 0 && n < 65536, "vertex count %zu", n);

    std::size_t known = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const bool isKnown = shape.known.empty() || shape.known[i] != 0;
        if (!isKnown) continue;
        ++known;
        const auto& p = shape.positions[i];
        CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
                  std::fabs(p.x) < 1000.0f && std::fabs(p.y) < 1000.0f && std::fabs(p.z) < 1000.0f,
              "vertex %zu out of range", i);
    }
    if (shape.partitionCount == 1) {
        CHECK(shape.known.empty(), "single partition should not carry a known mask");
        CHECK(shape.trianglesComplete && !shape.triangles.empty(), "single partition needs triangles");
        for (const auto& t : shape.triangles)
            CHECK(t.a < n && t.b < n && t.c < n, "triangle index out of range");
        CHECK(shape.triangleHash == HashTriangleList(shape.triangles), "hash mismatch");
    } else {
        CHECK(!shape.trianglesComplete, "multi partition has no triangle list");
        CHECK(shape.known.size() == n, "known mask size");
        CHECK(known == shape.knownCount, "knownCount %zu vs mask %zu", shape.knownCount, known);
        CHECK(shape.knownCount * 10 >= n * 9, "known fraction below 0.9 (%zu/%zu)", shape.knownCount, n);
    }

    // Robustness: truncated copies must not crash; cuts inside the table/blocks
    // are rejected.
    for (std::size_t cut : {std::size_t(0), std::size_t(10), bytes.size() / 4, bytes.size() / 2,
                            bytes.size() - bytes.size() / 20}) {
        NifRestShape t;
        std::string e;
        const bool ok = ParseNifRestShape(bytes.data(), cut, "3BA", t, e);
        if (cut < bytes.size() / 2)
            CHECK(!ok, "cut %zu should be rejected", cut);
    }
    // Corrupt a few header bytes: must not crash.
    for (std::size_t offset : {std::size_t(50), std::size_t(100), std::size_t(200)}) {
        if (offset >= bytes.size()) continue;
        auto copy = bytes;
        copy[offset] ^= 0xFF;
        NifRestShape t;
        std::string e;
        (void)ParseNifRestShape(copy.data(), copy.size(), "3BA", t, e);
    }
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::printf("usage: %s <file.nif> [more.nif ...]\n", argv[0]);
        return 2;
    }
    for (int i = 1; i < argc; ++i)
        TestFile(argv[i]);
    std::printf(g_failures ? "RESULT: %d check(s) FAILED\n" : "RESULT: all checks passed\n", g_failures);
    return g_failures ? 1 : 0;
}
