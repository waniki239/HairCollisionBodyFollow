// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: collects the worn armor whose outside the hair should rest on.
// Included by main.cpp inside its private namespace, after hair_detect.inl. UI-task thread only.

    // Everything worn below the head. Weapons and shields come after or are left out: they are not part of the outfit's surface.
    bool IsArmorSlot(std::uint32_t index)
    {
        switch (index) {
        case RE::BIPED_OBJECTS::kHead:
        case RE::BIPED_OBJECTS::kHair:
        case RE::BIPED_OBJECTS::kLongHair:
        case RE::BIPED_OBJECTS::kCirclet:
        case RE::BIPED_OBJECTS::kEars:
        case RE::BIPED_OBJECTS::kShield:
        case RE::BIPED_OBJECTS::kFX01:
            return false;
        default:
            return index < RE::BIPED_OBJECTS::kEditorTotal;
        }
    }

    // Bare skin that comes with an outfit or fills a free slot (hands, feet, parts of the body).
    bool IsSkinShape(RE::BSGeometry* geometry)
    {
        auto* shader = geometry->GetGeometryRuntimeData().shaderProperty.get();
        const auto* material = shader ? shader->GetBaseMaterial() : nullptr;
        return material && material->GetFeature() == RE::BSShaderMaterial::Feature::kFaceGenRGBTint;
    }

    bool IsStandardBone(std::string_view name)
    {
        return name.starts_with("NPC ") || name.starts_with("CME ") || name.starts_with("MOV ") ||
               name.find("Breast") != std::string_view::npos || name.find("Butt") != std::string_view::npos ||
               name.find("Belly") != std::string_view::npos || name.find("Thigh") != std::string_view::npos;
    }

    std::vector<RE::NiPointer<RE::BSGeometry>> WornArmorShapes(RE::Actor* actor)
    {
        std::vector<RE::NiPointer<RE::BSGeometry>> out;
        auto* biped = actor->GetActorRuntimeData().biped.get();
        if (!biped)
            return out;
        std::vector<RE::BSGeometry*> shapes;
        for (std::uint32_t i = 0; i < RE::BIPED_OBJECTS::kEditorTotal; ++i) {
            if (IsArmorSlot(i) && biped->objects[i].item && biped->objects[i].item->Is(RE::FormType::Armor))
                CollectSkinnedShapes(biped->objects[i].partClone.get(), shapes);
        }
        for (auto* geometry : shapes) {
            // A piece that uses several slots is listed once per slot. A shape without shader is a collision mesh.
            if (geometry == Track().selectedBodyGeometryRef.get() || IsBodyShape(geometry->name.c_str()) || geometry->AsDynamicTriShape() ||
                geometry->GetAppCulled() || !IsVisibleShape(geometry) || IsSkinShape(geometry) ||
                std::any_of(out.begin(), out.end(), [&](const auto& other) { return other.get() == geometry; }))
                continue;
            out.emplace_back(geometry);
        }
        return out;
    }

    // Cheap, runs with every check: has the actor changed clothes, or has RaceMenu given a piece another shape?
    void WatchArmor(RE::Actor* actor)
    {
        std::vector<std::pair<const void*, const void*>> signature;
        if (g_runtimeOptions.followArmor && g_runtimeOptions.armorLimit > 0.0f) {
            for (const auto& geometry : WornArmorShapes(actor)) {
                const auto skin = geometry->GetGeometryRuntimeData().skinInstance;
                SkinLockGuard lock(*skin);
                signature.emplace_back(geometry.get(), skin->skinPartition.get());
            }
        }
        if (signature == Track().armorSignature)
            return;
        Track().armorSignature = std::move(signature);
        ++Track().armorRevision;
        Track().armorChangedNs = SteadyNowNs();
    }

    bool IsAttachedTo(const RE::NiAVObject* object, const RE::NiAVObject* root)
    {
        for (int depth = 0; object && depth < 256; ++depth, object = object->parent) {
            if (object == root)
                return true;
        }
        return false;
    }

    // The outfit's current mesh in the Body's coordinates. Kept until the outfit changes.
    std::shared_ptr<const ArmorSurface> CurrentArmorSurface(RE::Actor* actor)
    {
        if (Track().armorSurface && Track().armorSurfaceRevision == Track().armorRevision)
            return Track().armorSurface;
        const auto startNs = SteadyNowNs();
        auto surface = std::make_shared<ArmorSurface>();
        std::string used, skipped;
        std::uint32_t bones = 0, inTree = 0;
        const auto note = [](std::string& list, std::string_view name) { list += (list.empty() ? "'" : ", '") + std::string(name) + "'"; };
        if (!Track().armorSignature.empty()) {
            const LiveNodes live(actor);
            const auto* root = actor->Get3D();
            for (const auto& geometry : WornArmorShapes(actor)) {
                const std::string name = geometry->name.c_str();
                const auto skin = geometry->GetGeometryRuntimeData().skinInstance;
                if (!skin || !skin->skinData || !skin->bones)
                    continue;
                // Parts that swing (capes, skirts) have no fixed shape. The names are read from the worn part itself, like those
                // of the body and of wigs: LiveNodes did not find the bones of any armor in the first test (counted below).
                if (!IsAttachedTo(geometry.get(), root)) {
                    note(skipped, name + ": not attached");
                    continue;
                }
                const auto count = skin->skinData->GetBoneCount();
                std::uint32_t standard = 0;
                for (std::uint32_t i = 0; i < count; ++i) {
                    const char* text = skin->bones[i] ? skin->bones[i]->name.c_str() : nullptr;
                    standard += text && IsStandardBone(text);
                    inTree += live.Bone(*skin, i) != nullptr;
                }
                bones += count;
                std::vector<Vec3> positions;
                std::vector<Triangle> triangles;
                const bool fixed = standard * 2 > count;
                if (fixed) {
                    SkinLockGuard lock(*skin);
                    if (auto* partition = skin->skinPartition.get(); CopyPositions(partition, positions, name))
                        triangles = ReadRebuildTriangles(*partition);
                }
                if (triangles.empty()) {
                    note(skipped, std::format("{}: {} ({}/{} body bones, {} vertices)", name, fixed ? "unreadable" : "swings", standard, count, positions.size()));
                    continue;
                }
                if (const auto transform = MeshToBodyTransform(*skin))
                    TransformPositions(*transform, positions);
                const auto offset = static_cast<std::uint32_t>(surface->positions.size());
                surface->positions.insert(surface->positions.end(), positions.begin(), positions.end());
                for (const auto& t : triangles)
                    surface->triangles.push_back({t.a + offset, t.b + offset, t.c + offset});
                note(used, name);
            }
        }
        SKSE::log::info("[HCBF][ARMOR] outfit read: {} vertices, {} triangles, {:.1f} ms, bones found in the actor {}/{}; used: {}; not used: {}",
                        surface->positions.size(), surface->triangles.size(), (SteadyNowNs() - startNs) / 1.0e6, inTree, bones,
                        used.empty() ? "nothing" : used, skipped.empty() ? "nothing" : skipped);
        Track().armorSurface = std::move(surface);
        Track().armorSurfaceRevision = Track().armorRevision;
        return Track().armorSurface;
    }
