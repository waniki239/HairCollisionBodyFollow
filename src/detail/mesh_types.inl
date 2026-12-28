// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: the plain data of meshes, snapshots and mappings. No game types, also used by tests/follow.
// Included by main.cpp inside its private namespace.

    struct Vec3 {
        float x{}, y{}, z{};
    };

    struct Triangle {
        std::uint32_t a{}, b{}, c{};
        bool operator==(const Triangle&) const = default;
    };

    // The unmorphed naked body of the character, while an outfit with a body of its own is worn.
    struct NakedBody {
        std::vector<Vec3> positions;
        std::vector<Triangle> triangles;
    };

    struct BodyDeformationSnapshot {
        std::uint64_t generation{};
        std::uint64_t revision{};
        std::uint64_t trackingEpoch{};
        std::uint32_t ownerFormId{};
        // baseline is used only to seed the first collision-to-Body correspondence.
        // positions always contains the latest live Body coordinates and drives the deformation.
        std::vector<Vec3> baseline;
        std::vector<Vec3> positions;
        std::vector<Triangle> triangles;
        bool baselineIsRest{false};  // baseline is the validated unmorphed NIF rest shape
        std::shared_ptr<const NakedBody> naked;  // null: unknown, or the baseline is the naked body itself
    };

    struct FsmpBaselineCapture {
        std::uint64_t bodyId{};
        std::uint64_t captureKey{};
        std::uint64_t trackingEpoch{};
        std::uint32_t ownerFormId{};
        bool usesBoundingSphere{};
        std::string bodyName;
        std::vector<Vec3> positions;
        std::vector<Triangle> triangles;  // surface of the collision mesh, for collision_fit.inl
    };

    struct VertexMapping {
        std::uint32_t triangle{};
        Vec3 barycentric{};
        Vec3 closestBodyPoint{};
        float surfaceDistance{};
        Vec3 offset{};  // FSMP collision vertex minus its mapped Body surface anchor.
        Vec3 restBodyPoint{};  // the anchor on the unmorphed Body; valid while anchorBaselineIsRest
        Vec3 restOffset{};  // collision vertex minus restBodyPoint
    };

    // Collision vertices over one hole of the body mesh, and the body vertices around it that tell how they move. See hole_fill.inl.
    struct HolePatch {
        std::vector<std::uint32_t> support;  // body vertices
        std::vector<Vec3> rest;              // their unmorphed positions
        std::vector<std::pair<std::uint32_t, float>> vertices;  // collision vertex, share of the estimate (the rest: the rim)
        std::vector<float> weights;          // support.size() for each of `vertices`
        float maxWeightSum{0.0f};
    };

    struct FsmpMappingSnapshot {
        std::uint64_t bodyId{};
        std::uint64_t captureKey{};
        std::uint64_t trackingEpoch{};
        std::uint64_t bodyGeneration{};
        std::uint64_t bodyRevision{};
        std::uint32_t ownerFormId{};
        bool anchorsRefreshedForRemap{};
        // Quality of the surface these anchors were built on. Carried over unchanged
        // when anchors are remapped to another Geometry; replaced on a (re)build.
        bool anchorBaselineIsRest{false};
        std::size_t anchorBaselineVertexCount{0};
        std::string bodyName;
        std::vector<Vec3> baselinePositions;
        std::vector<VertexMapping> vertices;
        std::shared_ptr<const std::vector<HolePatch>> holes;  // null: none
    };
