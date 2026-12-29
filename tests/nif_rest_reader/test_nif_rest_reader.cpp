// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Offline self-check for src/detail/nif_rest_reader.inl (no game, no Python needed).
// Usage: test_nif_rest_reader [file.nif ...]
// Always: reads small made-up NIFs (one and several partitions) and compares the result, then reads damaged copies.
// For every given file: parses shape "3BA" and checks invariants, then checks that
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
    std::printf("  vertices=%zu partitions=%u triangles=%zu\n", n, shape.partitionCount, shape.triangles.size());
    CHECK(n > 0 && n < 65536, "vertex count %zu", n);

    for (std::size_t i = 0; i < n; ++i) {
        const auto& p = shape.positions[i];
        CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
                  std::fabs(p.x) < 1000.0f && std::fabs(p.y) < 1000.0f && std::fabs(p.z) < 1000.0f,
              "vertex %zu out of range", i);
    }
    if (shape.partitionCount == 1) {
        CHECK(shape.trianglesComplete && !shape.triangles.empty(), "single partition needs triangles");
        for (const auto& t : shape.triangles)
            CHECK(t.a < n && t.b < n && t.c < n, "triangle index out of range");
        CHECK(shape.triangleHash == HashTriangleList(shape.triangles), "hash mismatch");
    } else {
        CHECK(!shape.trianglesComplete, "multi partition has no triangle list");
        CHECK(shape.triangles.empty(), "multi partition has no triangle list");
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

// A made-up NIF with one skinned shape, laid out like a Skyrim SE body mesh.
class NifWriter {
public:
    template <class T>
    void Put(T value)
    {
        const auto* raw = reinterpret_cast<const std::uint8_t*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(T));
    }
    void PutText(std::string_view text) { bytes.insert(bytes.end(), text.begin(), text.end()); }
    void PutSized(std::string_view text)
    {
        Put(static_cast<std::uint32_t>(text.size()));
        PutText(text);
    }
    void PutBytes(const std::vector<std::uint8_t>& other) { bytes.insert(bytes.end(), other.begin(), other.end()); }
    std::vector<std::uint8_t> bytes;
};

static const std::vector<Vec3> kPositions{{0, 0, 70}, {1, 0, 70}, {0, 1, 71}, {1, 1, 71.5f}, {-2, 3, 80}, {-2.25f, 4, 81}};
static const std::vector<Triangle> kTriangles{{0, 1, 2}, {1, 3, 2}, {2, 4, 5}, {2, 3, 4}};

static std::vector<std::uint8_t> MakeNif(std::string_view shapeName, std::size_t partitions, std::uint32_t stream = 100,
                                         const std::vector<Triangle>& triangles = kTriangles, int extraVertices = 0,
                                         int extraVertexBytes = 0, int trailingBytes = 0)
{
    constexpr std::uint32_t kVertexSize = 28;
    constexpr std::uint16_t kWeights = 4;
    NifWriter skin;
    skin.Put(static_cast<std::uint32_t>(partitions));
    skin.Put(static_cast<std::uint32_t>(kPositions.size() * kVertexSize + static_cast<std::size_t>(extraVertexBytes)));
    skin.Put(kVertexSize);
    skin.Put(std::uint64_t{0});
    for (const auto& p : kPositions) {
        skin.Put(p.x);
        skin.Put(p.y);
        skin.Put(p.z);
        for (std::uint32_t i = 12; i < kVertexSize; ++i)
            skin.Put(std::uint8_t{0xAB});
    }
    for (int i = 0; i < extraVertexBytes; ++i)
        skin.Put(std::uint8_t{0});
    const std::size_t each = triangles.size() / partitions;
    for (std::size_t part = 0; part < partitions; ++part) {
        const auto vertices = static_cast<std::uint16_t>(static_cast<int>(kPositions.size()) + extraVertices);
        const auto putTriangles = [&] {
            for (std::size_t t = part * each; t < (part + 1) * each; ++t)
                for (const auto index : {triangles[t].a, triangles[t].b, triangles[t].c})
                    skin.Put(static_cast<std::uint16_t>(index));
        };
        for (const auto value : {vertices, static_cast<std::uint16_t>(each), std::uint16_t{2}, std::uint16_t{0}, kWeights})
            skin.Put(value);
        skin.Put(std::uint32_t{0});  // two bones
        skin.Put(std::uint8_t{1});
        for (std::uint16_t v = 0; v < vertices; ++v)
            skin.Put(v);
        skin.Put(std::uint8_t{1});
        for (int i = 0; i < vertices * kWeights; ++i)
            skin.Put(0.25f);
        skin.Put(std::uint8_t{1});
        putTriangles();
        skin.Put(std::uint8_t{1});
        for (int i = 0; i < vertices * kWeights; ++i)
            skin.Put(std::uint8_t{0});
        skin.Put(std::uint16_t{0});
        skin.Put(std::uint64_t{0});
        putTriangles();
    }
    for (int i = 0; i < trailingBytes; ++i)
        skin.Put(std::uint8_t{0});
    NifWriter extra;
    extra.Put(std::int32_t{1});
    extra.Put(std::int32_t{2});
    NifWriter shape;
    shape.Put(std::int32_t{0});
    for (int i = 0; i < 30; ++i)
        shape.Put(std::uint32_t{0});

    NifWriter out;
    out.PutText("Gamebryo File Format, Version 20.2.0.7\n");
    out.Put(std::uint32_t{0x14020007});
    out.Put(std::uint8_t{1});
    out.Put(std::uint32_t{12});
    out.Put(std::uint32_t{3});  // blocks
    out.Put(stream);
    for (int i = 0; i < 3; ++i) {
        out.Put(std::uint8_t{1});
        out.Put(std::uint8_t{0});
    }
    out.Put(std::uint16_t{3});
    for (const auto type : {"NiStringExtraData", "BSTriShape", "NiSkinPartition"})
        out.PutSized(type);
    for (std::uint16_t i = 0; i < 3; ++i)
        out.Put(i);
    for (const auto* block : {&extra, &shape, &skin})
        out.Put(static_cast<std::uint32_t>(block->bytes.size()));
    out.Put(std::uint32_t{3});
    out.Put(std::uint32_t{64});
    out.PutSized(shapeName);
    out.PutSized("HDT Skinned Mesh Physics Object");
    out.PutSized("meshes\\test.xml");
    out.Put(std::uint32_t{0});
    for (const auto* block : {&extra, &shape, &skin})
        out.PutBytes(block->bytes);
    return out.bytes;
}

static void TestMadeUpNifs()
{
    std::string error;
    for (const std::size_t partitions : {1u, 2u, 4u}) {
        std::printf("made-up NIF, %zu partition(s)\n", partitions);
        const auto bytes = MakeNif("Softbody", partitions);
        NifRestShape shape;
        const bool ok = ParseNifRestShape(bytes.data(), bytes.size(), "Softbody", shape, error);
        CHECK(ok, "%s", error.c_str());
        if (!ok)
            continue;
        CHECK(shape.partitionCount == partitions, "%u", shape.partitionCount);
        CHECK(shape.positions.size() == kPositions.size(), "%zu", shape.positions.size());
        for (std::size_t i = 0; i < std::min(shape.positions.size(), kPositions.size()); ++i)
            CHECK(shape.positions[i].x == kPositions[i].x && shape.positions[i].y == kPositions[i].y &&
                      shape.positions[i].z == kPositions[i].z, "vertex %zu", i);
        CHECK(shape.trianglesComplete == (partitions == 1), "hash only with one partition");
        CHECK(shape.triangles == std::vector<Triangle>(kTriangles.begin(), kTriangles.begin() +
                  static_cast<std::ptrdiff_t>(kTriangles.size() / partitions * partitions)), "triangle list");
        CHECK(partitions != 1 || shape.triangleHash == HashTriangleList(kTriangles), "hash");

        NifWornInfo info;
        CHECK(ReadNifWornInfo(bytes.data(), bytes.size(), info, error), "%s", error.c_str());
        CHECK(info.shapes == std::vector<std::string>{"Softbody"}, "%zu shape(s)", info.shapes.size());
        CHECK(info.xmlPaths == std::vector<std::string>{"meshes\\test.xml"}, "%zu XML path(s)", info.xmlPaths.size());

        NifRestShape other;
        CHECK(!ParseNifRestShape(bytes.data(), bytes.size(), "3BA", other, error), "a missing shape must be reported");
        for (std::size_t cut = 0; cut < bytes.size(); ++cut) {
            // Exactly sized copy, so that a sanitizer sees any read past the end.
            const std::vector<std::uint8_t> copy(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(cut));
            CHECK(!ParseNifRestShape(copy.data(), copy.size(), "Softbody", other, error), "cut at %zu accepted", cut);
        }
        std::uint32_t random = 12345;
        for (int round = 0; round < 20000; ++round) {
            auto copy = bytes;
            for (int i = 0; i < 3; ++i) {
                random = random * 1664525u + 1013904223u;
                copy[(random >> 8) % copy.size()] = static_cast<std::uint8_t>(random >> 24);
            }
            (void)ParseNifRestShape(copy.data(), copy.size(), "Softbody", other, error);
            (void)ReadNifWornInfo(copy.data(), copy.size(), info, error);
        }
    }
    NifRestShape bad;
    const auto past = static_cast<std::uint32_t>(kPositions.size());
    for (const auto& triangle : {Triangle{past, 0, 1}, Triangle{0, past, 1}, Triangle{0, 1, past}}) {
        const auto bytes = MakeNif("3BA", 1, 100, {triangle});
        CHECK(!ParseNifRestShape(bytes.data(), bytes.size(), "3BA", bad, error), "triangle past the last vertex accepted");
    }
    const auto pastInPartitions = MakeNif("3BA", 2, 100, {Triangle{0, 1, 2}, Triangle{past, 0, 1}});
    CHECK(ParseNifRestShape(pastInPartitions.data(), pastInPartitions.size(), "3BA", bad, error) && bad.triangles.empty(),
          "several partitions with a triangle past the last vertex");
    const auto mismatch = MakeNif("3BA", 1, 100, kTriangles, -1);
    CHECK(!ParseNifRestShape(mismatch.data(), mismatch.size(), "3BA", bad, error), "wrong vertex count accepted");

    const auto uneven = MakeNif("3BA", 1, 100, kTriangles, 0, 1);
    CHECK(!ParseNifRestShape(uneven.data(), uneven.size(), "3BA", bad, error), "vertex data that is no multiple of the vertex size accepted");
    const auto trailing = MakeNif("3BA", 2, 100, kTriangles, 0, 0, 1);
    CHECK(!ParseNifRestShape(trailing.data(), trailing.size(), "3BA", bad, error), "bytes after the last partition accepted");

    const auto oldFormat = MakeNif("3BA", 1, 83);
    NifRestShape shape;
    CHECK(!ParseNifRestShape(oldFormat.data(), oldFormat.size(), "3BA", shape, error), "Skyrim LE meshes are not supported");
}

int main(int argc, char** argv)
{
    TestMadeUpNifs();
    for (int i = 1; i < argc; ++i)
        TestFile(argv[i]);
    if (g_failures)
        std::printf("RESULT: %d check(s) FAILED\n", g_failures);
    else
        std::printf("RESULT: all checks passed\n");
    return g_failures ? 1 : 0;
}
