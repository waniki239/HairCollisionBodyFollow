// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: the plain calculations of skin_repair.inl. No game types, also used by tests/follow.
// Included by main.cpp inside its private namespace, after mesh_types.inl.

    using BoneWeight = std::pair<std::uint32_t, float>;  // bone, weight
    using VertexWeights = std::vector<BoneWeight>;

    constexpr std::uint32_t kNoBone = std::numeric_limits<std::uint32_t>::max();

    float HalfToFloat(std::uint16_t half)
    {
        const int exponent = (half >> 10) & 0x1F;
        const float mantissa = static_cast<float>(half & 0x3FF) / 1024.0f;
        const float value = exponent == 0 ? std::ldexp(mantissa, -14) : std::ldexp(1.0f + mantissa, exponent - 15);
        return (half & 0x8000) ? -value : value;
    }

    // For weights: 0 to 1.
    std::uint16_t WeightToHalf(float value)
    {
        value = std::clamp(value, 0.0f, 1.0f);
        if (value < 6.103515625e-05f)
            return 0;
        int exponent = 0;
        const float mantissa = std::frexp(value, &exponent);  // 0.5 <= mantissa < 1
        auto bits = static_cast<std::uint32_t>(std::lround((mantissa * 2.0f - 1.0f) * 1024.0f));
        exponent += 14;
        if (bits == 1024) {
            bits = 0;
            ++exponent;
        }
        return static_cast<std::uint16_t>((exponent << 10) | bits);
    }

    // The bones of a Body triangle, blended at the point a collision vertex is attached to. `target` renames the Body's bones;
    // at most four are kept and add up to 1.
    VertexWeights BlendWeights(const std::vector<VertexWeights>& body, const Triangle& triangle, const Vec3& barycentric,
                               const std::vector<std::uint32_t>& target)
    {
        VertexWeights out;
        const std::pair<std::uint32_t, float> corners[] = {
            {triangle.a, barycentric.x}, {triangle.b, barycentric.y}, {triangle.c, barycentric.z}};
        for (const auto& [vertex, share] : corners) {
            if (vertex >= body.size() || !(share > 0.0f))
                continue;
            for (const auto& [bone, weight] : body[vertex]) {
                if (bone >= target.size() || target[bone] == kNoBone || !(weight > 0.0f))
                    continue;
                const auto it = std::find_if(out.begin(), out.end(), [&](const BoneWeight& w) { return w.first == target[bone]; });
                if (it == out.end())
                    out.emplace_back(target[bone], weight * share);
                else
                    it->second += weight * share;
            }
        }
        std::sort(out.begin(), out.end(), [](const BoneWeight& a, const BoneWeight& b) { return a.second > b.second; });
        if (out.size() > 4)
            out.resize(4);
        while (out.size() > 1 && out.back().second < 0.01f)
            out.pop_back();
        float total = 0.0f;
        for (const auto& w : out)
            total += w.second;
        if (!(total > 0.0f))
            return {};
        for (auto& w : out)
            w.second /= total;
        return out;
    }

    // FSMP gives a bone it meets first in a collision mesh the unnamed bone-default in effect there. With a mass, that bone
    // would fall down. True when the shape comes before any such default.
    bool ShapeBonesStayFixed(std::string text, std::string_view lowerShapeName)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (auto begin = text.find("<!--"); begin != std::string::npos; begin = text.find("<!--", begin)) {
            const auto end = text.find("-->", begin);
            text.erase(begin, end == std::string::npos ? std::string::npos : end + 3 - begin);
        }
        std::size_t shape = std::string::npos;
        for (auto at = text.find("<per-triangle-shape"); at != std::string::npos; at = text.find("<per-triangle-shape", at + 1)) {
            const auto head = text.substr(at, text.find('>', at) - at);
            if (head.find("\"" + std::string(lowerShapeName) + "\"") != std::string::npos ||
                head.find("'" + std::string(lowerShapeName) + "'") != std::string::npos) {
                shape = at;
                break;
            }
        }
        if (shape == std::string::npos)
            return false;
        float mass = 0.0f;
        for (auto at = text.find("<bone-default"); at < shape; at = text.find("<bone-default", at + 1)) {
            const auto close = text.find('>', at);
            if (close == std::string::npos)
                return false;
            if (text.substr(at, close - at).find("name") != std::string::npos)
                continue;  // a named template
            const auto end = text.find("</bone-default>", close);
            const auto value = text.find("<mass>", close);
            if (value != std::string::npos && value < end)
                mass = std::strtof(text.c_str() + value + 6, nullptr);
        }
        return mass == 0.0f;
    }
