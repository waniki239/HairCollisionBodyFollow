// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: which shape names are a body HCBF follows. No game types, also used by tests/follow.
// Included by main.cpp inside its private namespace, after the runtime options.

    // Outfit Studio adds a number when a project already has a shape of that name, and authors keep it: "3BA1", "BaseShape1".
    std::string_view WithoutNumber(std::string_view name)
    {
        const auto last = name.find_last_not_of("0123456789");
        return last == std::string_view::npos ? name : name.substr(0, last + 1);
    }

    // The names under which the naked body of an outfit's body is looked for: the skin of "3BA1" is still called "3BA".
    std::vector<std::string> NakedShapeNames(std::string_view name)
    {
        std::vector<std::string> names{std::string(name)};
        if (const auto base = WithoutNumber(name); base != name)
            names.emplace_back(base);
        return names;
    }

    // The game renames what it attaches for a worn model: " (46011D4A)[1]/ (460144E7) [ 1%]", with the armor addon, the armor and
    // the weight. When the model holds only one shape, that is the shape itself.
    bool IsAttachedModelName(std::string_view name)
    {
        return name.ends_with("%]") && name.find(")[") != std::string_view::npos && name.find("]/") != std::string_view::npos;
    }

    bool IsPrimaryBodyShape(std::string_view name)
    {
        // Exact names. They win over all others when both are worn.
        // "Softbody" and "GTC" (Ultra) are the body of GT SOFTBODY. Its unmorphed surface is that of 3BA (or of BHUNP, in the
        // version for BHUNP) and it moves by bones only, so it is followed like 3BA. Dents and jiggle are not followed.
        return name == "3BA" || name == "Softbody" || name == "GTC";
    }

    bool IsExtraBodyShape(std::string_view name)
    {
        const auto same = [name](const std::string& lower) {
            return lower.size() == name.size() && std::equal(lower.begin(), lower.end(), name.begin(),
                [](char a, char b) { return a == static_cast<char>(std::tolower(static_cast<unsigned char>(b))); });
        };
        return std::any_of(g_runtimeOptions.extraBodyShapes.begin(), g_runtimeOptions.extraBodyShapes.end(), same);
    }

    // RaceMenu overlays such as "Body [Ovl0]" are copies of the body and never match. "BaseShape" is BHUNP (experimental) and
    // UBE. Every name that is not a primary one also has to pass HasTorsoBones, see InspectGeometry.
    bool IsBodyShape(std::string_view name)
    {
        const auto base = WithoutNumber(name);
        return IsPrimaryBodyShape(base) || (g_runtimeOptions.supportBhunp && base == "BaseShape") || IsExtraBodyShape(name);
    }
