// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition (prototype): gives a hair collision baked into an NPC's face its body bones back.
// Included by main.cpp inside its private namespace, after collision_rebuild.inl.
//
// SMP Hair Auto can only use the bones a face file already has, so it ties the whole body collision to Spine2: the arms and
// the waist stay behind when the body moves. The Body's own bones and weights are copied onto it here, in memory. FSMP reads
// them with the next rebuild. The mesh is hidden, so the game does not draw it. UI-task thread only.
//
// The NiSkinInstance object stays; its data, partition and bone arrays are replaced and put back before HCBF lets go of it.
// The first slots keep the original bones: FSMP names bones by slot from the face file when it skins a head again.

    constexpr const char* kSpine2 = "NPC Spine2 [Spn2]";
    constexpr const char* kPelvis = "NPC Pelvis [Pelv]";
    constexpr float kMaxRepairDistance = 8.0f;  // a vertex farther from the Body keeps Spine2; outfits leave holes

    struct SkinRepair {
        RE::NiPointer<RE::NiSkinData> oldData, newData;
        RE::NiPointer<RE::NiSkinPartition> oldPartition, newPartition;
        RE::NiAVObject** oldBones{};
        RE::NiAVObject** newBones{};
        const RE::NiTransform** oldWorld{};
        const RE::NiTransform** newWorld{};
        std::vector<RE::NiAVObject*> bones;  // what newBones has to hold
    };

    bool IsRepairBone(std::string_view name)
    {
        static constexpr std::string_view kBones[] = {
            "NPC Pelvis [Pelv]", "NPC Spine [Spn0]", "NPC Spine1 [Spn1]", "NPC Spine2 [Spn2]", "NPC Neck [Neck]",
            "NPC L Clavicle [LClv]", "NPC L UpperArm [LUar]", "NPC L UpperarmTwist1 [LUt1]", "NPC L UpperarmTwist2 [LUt2]",
            "NPC L Forearm [LLar]", "NPC L ForearmTwist1 [LLt1]", "NPC L ForearmTwist2 [LLt2]", "NPC L Thigh [LThg]",
            "NPC R Clavicle [RClv]", "NPC R UpperArm [RUar]", "NPC R UpperarmTwist1 [RUt1]", "NPC R UpperarmTwist2 [RUt2]",
            "NPC R Forearm [RLar]", "NPC R ForearmTwist1 [RLt1]", "NPC R ForearmTwist2 [RLt2]", "NPC R Thigh [RThg]"};
        return std::find(std::begin(kBones), std::end(kBones), name) != std::end(kBones);
    }

    // Where weights and bone numbers lie in a vertex, read like FSMP does it.
    std::optional<std::uint32_t> SkinningOffset(RE::BSGraphics::VertexDesc desc)
    {
        using Flag = RE::BSGraphics::Vertex;
        std::uint32_t offset = desc.HasFlag(Flag::VF_VERTEX) ? 16 : 0;
        for (const auto flag : {Flag::VF_UV, Flag::VF_UV_2, Flag::VF_NORMAL, Flag::VF_TANGENT, Flag::VF_COLORS})
            offset += desc.HasFlag(flag) ? 4 : 0;
        if (!desc.HasFlag(Flag::VF_SKINNED) || offset + 12 > desc.GetSize())
            return std::nullopt;
        return offset;
    }

    bool ReadVertexWeights(const RE::NiSkinPartition::Partition* part, std::uint32_t count, std::vector<VertexWeights>& out)
    {
        if (!part || !part->buffData || !part->buffData->rawVertexData)
            return false;
        const auto offset = SkinningOffset(part->vertexDesc);
        if (!offset)
            return false;
        auto desc = part->vertexDesc;  // GetSize is not const
        const std::size_t stride = desc.GetSize();
        out.assign(count, {});
        for (std::uint32_t i = 0; i < count; ++i) {
            const auto* raw = part->buffData->rawVertexData + i * stride + *offset;
            std::uint16_t halves[4];
            std::memcpy(halves, raw, sizeof(halves));
            for (int k = 0; k < 4 && k < part->bonesPerVertex; ++k) {
                if (const float weight = HalfToFloat(halves[k]); weight > 0.0f)
                    out[i].emplace_back(raw[8 + k], weight);
            }
        }
        return true;
    }

    // Every vertex tied to one and the same bone; that is what the converter writes.
    std::uint32_t OnlyBone(const std::vector<VertexWeights>& weights)
    {
        std::uint32_t bone = kNoBone;
        for (const auto& vertex : weights) {
            for (const auto& [index, weight] : vertex) {
                if (weight < 0.01f)
                    continue;
                if (bone != kNoBone && bone != index)
                    return kNoBone;
                bone = index;
            }
        }
        return bone;
    }

    bool HairXmlKeepsBonesFixed(const std::string& shapeName)
    {
        auto* actor = CurrentActor();
        if (!actor)
            return false;
        for (const auto& source : PlayerHairSources(actor)) {
            if (source.wig)
                continue;
            for (const auto& path : source.xmlPaths) {
                std::vector<std::uint8_t> bytes;
                std::string error;
                if (ReadGameResourceBytes(path, bytes, error) &&
                    ShapeBonesStayFixed(std::string(bytes.begin(), bytes.end()), LowerCase(shapeName)))
                    return true;
            }
        }
        return false;
    }

    // Bounds decide whether FSMP looks at the mesh at all, so they have to hold the vertices of each bone.
    void UpdateRepairBounds(SkinRepair& repair, const std::vector<VertexWeights>& weights, const std::vector<Vec3>& positions)
    {
        const auto count = repair.newData->GetBoneCount();
        std::vector<RE::NiPoint3> low(count), high(count);
        std::vector<bool> used(count, false);
        for (std::size_t i = 0; i < positions.size() && i < weights.size(); ++i) {
            for (const auto& [slot, weight] : weights[i]) {
                const auto p = repair.newData->GetBoneDataSkinToBone(slot) * RE::NiPoint3{positions[i].x, positions[i].y, positions[i].z};
                if (!used[slot]) {
                    used[slot] = true;
                    low[slot] = high[slot] = p;
                }
                low[slot] = {std::min(low[slot].x, p.x), std::min(low[slot].y, p.y), std::min(low[slot].z, p.z)};
                high[slot] = {std::max(high[slot].x, p.x), std::max(high[slot].y, p.y), std::max(high[slot].z, p.z)};
            }
        }
        for (std::uint32_t slot = 0; slot < count; ++slot) {
            auto& bound = repair.newData->GetBoneDataBound(slot);
            if (used[slot]) {
                bound.center = (low[slot] + high[slot]) * 0.5f;
                bound.radius = low[slot].GetDistance(high[slot]) * 0.5f + 5.0f;  // later Body changes move the vertices a little
            } else {
                bound.center = {};
                bound.radius = 0.0f;
            }
        }
    }

    // Returns true when the skin was changed, so FSMP has to read the mesh again. `positions` are in the mesh's coordinates.
    bool RepairBakedSkin(RebuildTarget& target, const FsmpMappingSnapshot& mapping, const std::vector<Vec3>& positions)
    {
        const auto& name = target.capture->bodyName;
        if (target.skinRepair || target.skinRepairTried || !target.dynamicData || !name.starts_with("SMPA_") || IsPlayerTrack())
            return false;
        target.skinRepairTried = true;
        const auto refuse = [&](const char* reason) {
            SKSE::log::info("[HCBF][SKIN] name='{}' target={} keeps its bones: {}", name, target.id, reason);
            return false;
        };

        // The collision as it is
        auto& skin = *target.skin;
        const auto oldData = skin.skinData;
        const auto oldPartition = SkinPartitionOf(skin);
        if (!oldData || !oldPartition || !skin.bones || !skin.boneWorldTransforms || oldPartition->numPartitions == 0 ||
            oldPartition->vertexCount != mapping.vertices.size() || positions.size() != mapping.vertices.size())
            return refuse("unexpected skin");
        const auto oldCount = oldData->GetBoneCount();
        std::vector<VertexWeights> weights;
        if (!ReadVertexWeights(&oldPartition->partitions[0], oldPartition->vertexCount, weights))
            return refuse("its weights cannot be read");
        const auto spine = OnlyBone(weights);
        if (spine >= oldCount || !skin.bones[spine] || std::strcmp(skin.bones[spine]->name.c_str(), kSpine2) != 0)
            return refuse("it is not tied to Spine2 alone");
        if (!HairXmlKeepsBonesFixed(name))
            return refuse("its XML would let new bones fall");

        // The Body
        const auto body = Track().bodySnapshot.acquire();
        const auto bodyGeometry = Track().selectedBodyGeometryRef;
        const auto bodySkin = bodyGeometry ? bodyGeometry->GetGeometryRuntimeData().skinInstance : nullptr;
        if (!body || body->generation != mapping.bodyGeneration || !bodySkin || !bodySkin->skinData || !bodySkin->bones) {
            target.skinRepairTried = false;  // try again with the next result
            return false;
        }
        const auto bodyPartition = SkinPartitionOf(*bodySkin);
        std::vector<VertexWeights> bodyWeights;
        if (!bodyPartition || bodyPartition->numPartitions == 0 || bodyPartition->vertexCount != body->positions.size() ||
            !ReadVertexWeights(ShapeWidePartition(*bodyPartition), bodyPartition->vertexCount, bodyWeights))
            return refuse("the Body's weights cannot be read");
        const auto bodyBones = bodySkin->skinData->GetBoneCount();
        std::uint32_t bodySpine = kNoBone, bodyPelvis = kNoBone;
        for (std::uint32_t b = 0; b < bodyBones; ++b) {
            const std::string_view bone = bodySkin->bones[b] ? bodySkin->bones[b]->name.c_str() : "";
            if (bone == kSpine2)
                bodySpine = b;
            else if (bone == kPelvis)
                bodyPelvis = b;
        }
        if (bodySpine == kNoBone)
            return refuse("the Body has no Spine2");
        // Breasts and the like move on their own; the original collisions do not have them either.
        std::vector<std::uint32_t> bodyTarget(bodyBones, bodySpine);
        for (std::uint32_t b = 0; b < bodyBones; ++b) {
            const std::string_view bone = bodySkin->bones[b] ? bodySkin->bones[b]->name.c_str() : "";
            if (IsRepairBone(bone))
                bodyTarget[b] = b;
            else if (bone.find("Breast") == std::string_view::npos && bodyPelvis != kNoBone)
                bodyTarget[b] = bodyPelvis;
        }

        // New weights, still with the Body's bone numbers
        std::size_t tooFar = 0;
        std::vector<std::uint32_t> slotOf(bodyBones, kNoBone);
        slotOf[bodySpine] = spine;
        std::vector<std::uint32_t> added;
        for (std::size_t i = 0; i < weights.size(); ++i) {
            const auto& anchor = mapping.vertices[i];
            VertexWeights blended;
            if (anchor.triangle < body->triangles.size() && LengthSquared(anchor.offset) <= kMaxRepairDistance * kMaxRepairDistance)
                blended = BlendWeights(bodyWeights, body->triangles[anchor.triangle], anchor.barycentric, bodyTarget);
            if (blended.empty()) {
                ++tooFar;
                blended = {{bodySpine, 1.0f}};
            }
            for (auto& [bone, weight] : blended) {
                if (slotOf[bone] == kNoBone) {
                    slotOf[bone] = oldCount + static_cast<std::uint32_t>(added.size());
                    added.push_back(bone);
                }
                bone = slotOf[bone];
            }
            weights[i] = std::move(blended);
        }
        if (added.empty())
            return refuse("no other bone is near");

        // The engine's own copies, so that it can also free them. The Body's data has room for enough bones.
        SkinRepair repair;
        RE::NiPointer<RE::NiObject> dataCopy, partitionCopy;
        bodySkin->skinData->CreateDeepCopy(dataCopy);
        oldPartition->CreateDeepCopy(partitionCopy);
        if (!dataCopy || !partitionCopy || dataCopy->GetRTTI() != oldData->GetRTTI() || partitionCopy->GetRTTI() != oldPartition->GetRTTI())
            return refuse("copying failed");
        repair.newData.reset(static_cast<RE::NiSkinData*>(dataCopy.get()));
        repair.newPartition.reset(static_cast<RE::NiSkinPartition*>(partitionCopy.get()));
        const auto count = repair.newData->GetBoneCount();
        if (count != bodyBones || count < oldCount + added.size() || count > 255)
            return refuse("not enough room for the bones");
        repair.newData->rootParentToSkin = oldData->rootParentToSkin;
        repair.bones.assign(count, skin.bones[spine]);
        for (std::uint32_t slot = 0; slot < count; ++slot) {
            auto& toBone = repair.newData->GetBoneDataSkinToBone(slot);
            if (slot < oldCount) {
                toBone = oldData->GetBoneDataSkinToBone(slot);
                repair.bones[slot] = skin.bones[slot];
            } else if (slot - oldCount < added.size()) {
                const auto bone = added[slot - oldCount];
                toBone = bodySkin->skinData->GetBoneDataSkinToBone(bone);
                if (target.meshToBody)
                    toBone = toBone * *target.meshToBody;
                repair.bones[slot] = bodySkin->bones[bone];
            } else {
                toBone = oldData->GetBoneDataSkinToBone(spine);
            }
        }
        for (std::uint32_t p = 0; p < repair.newPartition->numPartitions; ++p) {
            auto& part = repair.newPartition->partitions[p];
            const auto offset = SkinningOffset(part.vertexDesc);
            if (!offset || !part.buffData || !part.buffData->rawVertexData ||
                part.buffData->rawVertexData == oldPartition->partitions[p].buffData->rawVertexData)
                return refuse("the copy has no vertices of its own");
            const std::size_t stride = part.vertexDesc.GetSize();
            // Later partitions can hold fewer vertices; FSMP reads the first one only.
            for (std::size_t i = 0; p == 0 && i < weights.size(); ++i) {
                std::uint16_t halves[4]{};
                std::uint8_t slots[4]{};
                for (std::size_t k = 0; k < weights[i].size(); ++k) {
                    halves[k] = WeightToHalf(weights[i][k].second);
                    slots[k] = static_cast<std::uint8_t>(weights[i][k].first);
                }
                auto* raw = part.buffData->rawVertexData + i * stride + *offset;
                std::memcpy(raw, halves, sizeof(halves));
                std::memcpy(raw + 8, slots, sizeof(slots));
            }
            part.bonesPerVertex = 4;
        }
        UpdateRepairBounds(repair, weights, positions);

        repair.newBones = static_cast<RE::NiAVObject**>(RE::malloc(sizeof(void*) * count));
        repair.newWorld = static_cast<const RE::NiTransform**>(RE::malloc(sizeof(void*) * count));
        if (!repair.newBones || !repair.newWorld)
            return refuse("out of memory");
        for (std::uint32_t slot = 0; slot < count; ++slot) {
            repair.newBones[slot] = repair.bones[slot];
            repair.newWorld[slot] = repair.bones[slot] ? &repair.bones[slot]->world : nullptr;
        }
        repair.oldData = oldData;
        repair.oldPartition = oldPartition;
        repair.oldBones = skin.bones;
        repair.oldWorld = skin.boneWorldTransforms;
        SKSE::log::info("[HCBF][SKIN] name='{}' target={}: replacing the skin (bones {} -> {} in {} slots, {} vertices too far from the Body keep Spine2, matrices {} / {} bytes)",
                        name, target.id, oldCount, oldCount + added.size(), count, tooFar, skin.numMatrices, skin.allocatedSize);
        FlushLog();  // tells where it stopped if the game does not like it
        {
            SkinLockGuard lock(skin);
            skin.bones = repair.newBones;
            skin.boneWorldTransforms = repair.newWorld;
            skin.skinPartition = repair.newPartition;
            skin.skinData = repair.newData;
        }
        target.skinRepair = std::make_shared<SkinRepair>(std::move(repair));
        SKSE::log::info("[HCBF][SKIN] name='{}' target={}: done", name, target.id);
        FlushLog();
        return true;
    }

    void RestoreSkinRepair(RebuildTarget& target)
    {
        const auto repair = std::exchange(target.skinRepair, nullptr);
        if (!repair || !target.skin)
            return;
        auto& skin = *target.skin;
        bool ours = false;
        {
            SkinLockGuard lock(skin);
            ours = skin.bones == repair->newBones && skin.boneWorldTransforms == repair->newWorld;
            if (ours) {
                skin.bones = repair->oldBones;
                skin.boneWorldTransforms = repair->oldWorld;
            }
            if (skin.skinPartition == repair->newPartition)
                skin.skinPartition = repair->oldPartition;
            if (skin.skinData == repair->newData)
                skin.skinData = repair->oldData;
        }
        if (ours) {
            RE::free(repair->newBones);
            RE::free(repair->newWorld);
        }
        SKSE::log::info("[HCBF][SKIN] name='{}' target={}: original skin put back (still ours={})", target.capture ? target.capture->bodyName : "", target.id, ours);
    }

    // FSMP or the game may skin the head again.
    void VerifySkinRepair(RebuildTarget& target)
    {
        const auto& repair = target.skinRepair;
        if (!repair)
            return;
        auto& skin = *target.skin;
        SkinLockGuard lock(skin);
        if (skin.skinData != repair->newData || skin.bones != repair->newBones) {
            if (ShouldLogWarningOnce("skin-replaced:" + std::to_string(target.id)))
                SKSE::log::warn("[HCBF][SKIN] target={}: somebody else replaced the skin (data={} bones={})", target.id,
                                skin.skinData == repair->newData, skin.bones == repair->newBones);
            return;
        }
        std::size_t changed = 0;
        for (std::size_t slot = 0; slot < repair->bones.size(); ++slot) {
            if (skin.bones[slot] == repair->bones[slot])
                continue;
            ++changed;
            skin.bones[slot] = repair->bones[slot];
            skin.boneWorldTransforms[slot] = repair->bones[slot] ? &repair->bones[slot]->world : nullptr;
        }
        if (changed != 0)
            SKSE::log::warn("[HCBF][SKIN] target={}: {} bones had been changed; put back", target.id, changed);
    }
