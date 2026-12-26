// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: vector helpers and the closest point on a triangle. No game types, also used by tests/follow.
// Included by main.cpp inside its private namespace.

    bool IsFiniteVec3(const Vec3& value)
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    bool IsValidBarycentric(const Vec3& value)
    {
        constexpr float kWeightTolerance = 1.0e-4f;
        constexpr float kSumTolerance = 1.0e-3f;
        if (!IsFiniteVec3(value) ||
            value.x < -kWeightTolerance || value.y < -kWeightTolerance || value.z < -kWeightTolerance ||
            value.x > 1.0f + kWeightTolerance || value.y > 1.0f + kWeightTolerance ||
            value.z > 1.0f + kWeightTolerance) {
            return false;
        }
        const float sum = value.x + value.y + value.z;
        return std::isfinite(sum) && std::abs(sum - 1.0f) <= kSumTolerance;
    }

    Vec3 Add(const Vec3& a, const Vec3& b)
    {
        return {a.x + b.x, a.y + b.y, a.z + b.z};
    }

    Vec3 Subtract(const Vec3& a, const Vec3& b)
    {
        return {a.x - b.x, a.y - b.y, a.z - b.z};
    }

    Vec3 Multiply(const Vec3& a, float scale)
    {
        return {a.x * scale, a.y * scale, a.z * scale};
    }

    float Dot(const Vec3& a, const Vec3& b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    float LengthSquared(const Vec3& value)
    {
        return Dot(value, value);
    }

    struct ClosestTrianglePoint {
        Vec3 point;
        Vec3 barycentric;
        float distanceSquared{};
    };

    ClosestTrianglePoint ClosestPointOnTriangle(const Vec3& p, const Vec3& a,
                                                const Vec3& b, const Vec3& c)
    {
        // Ericson's closest-point-on-triangle region tests, returning barycentric weights.
        const Vec3 ab = Subtract(b, a);
        const Vec3 ac = Subtract(c, a);
        const Vec3 ap = Subtract(p, a);
        const float d1 = Dot(ab, ap);
        const float d2 = Dot(ac, ap);
        if (d1 <= 0.0f && d2 <= 0.0f)
            return {a, {1.0f, 0.0f, 0.0f}, LengthSquared(Subtract(p, a))};

        const Vec3 bp = Subtract(p, b);
        const float d3 = Dot(ab, bp);
        const float d4 = Dot(ac, bp);
        if (d3 >= 0.0f && d4 <= d3)
            return {b, {0.0f, 1.0f, 0.0f}, LengthSquared(Subtract(p, b))};

        const float vc = d1 * d4 - d3 * d2;
        if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
            const float v = d1 / (d1 - d3);
            const Vec3 q = Add(a, Multiply(ab, v));
            return {q, {1.0f - v, v, 0.0f}, LengthSquared(Subtract(p, q))};
        }

        const Vec3 cp = Subtract(p, c);
        const float d5 = Dot(ab, cp);
        const float d6 = Dot(ac, cp);
        if (d6 >= 0.0f && d5 <= d6)
            return {c, {0.0f, 0.0f, 1.0f}, LengthSquared(Subtract(p, c))};

        const float vb = d5 * d2 - d1 * d6;
        if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
            const float w = d2 / (d2 - d6);
            const Vec3 q = Add(a, Multiply(ac, w));
            return {q, {1.0f - w, 0.0f, w}, LengthSquared(Subtract(p, q))};
        }

        const float va = d3 * d6 - d5 * d4;
        if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
            const Vec3 bc = Subtract(c, b);
            const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
            const Vec3 q = Add(b, Multiply(bc, w));
            return {q, {0.0f, 1.0f - w, w}, LengthSquared(Subtract(p, q))};
        }

        const float denom = va + vb + vc;
        if (std::abs(denom) <= 1.0e-20f) {
            // Degenerate triangle: use the closest of its three vertices.
            const float da = LengthSquared(Subtract(p, a));
            const float db = LengthSquared(Subtract(p, b));
            const float dc = LengthSquared(Subtract(p, c));
            if (da <= db && da <= dc) return {a, {1.0f, 0.0f, 0.0f}, da};
            if (db <= dc) return {b, {0.0f, 1.0f, 0.0f}, db};
            return {c, {0.0f, 0.0f, 1.0f}, dc};
        }
        const float invDenom = 1.0f / denom;
        const float v = vb * invDenom;
        const float w = vc * invDenom;
        const float u = 1.0f - v - w;
        const Vec3 q = Add(Add(Multiply(a, u), Multiply(b, v)), Multiply(c, w));
        return {q, {u, v, w}, LengthSquared(Subtract(p, q))};
    }
