// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Developer tool, only on the branch tool/collision-viewer: shows the hair collision in game. A key switches the view.
// Included by main.cpp inside its private namespace, after followers.inl.
//
// The UI task copies each followed mesh about four times a second (PublishCollisionView). With every HUD the copy is
// posed with the current bones, exactly as FSMP does it, and projected with the game's camera. Nothing of the game is changed.

    enum class ViewMode : int { kOff, kFront, kAll, kOriginal, kCount };
    std::atomic<int> g_viewMode{0};
    std::atomic<std::int64_t> g_viewReportNs{0};  // when to log what is drawn; 0 = done
    std::atomic<std::uint32_t> g_viewPublishes{0};

    struct ViewMesh {
        std::vector<Vec3> positions;  // coordinates of the mesh
        std::vector<Vec3> original;   // the same without HCBF
        std::vector<Triangle> triangles;
        std::vector<std::array<float, 4>> weights;
        std::vector<std::array<std::uint8_t, 4>> boneIndices;
        std::vector<float> distances;  // to the Body's surface; empty before the first mapping
        std::vector<RE::NiPointer<RE::NiAVObject>> bones;
        std::vector<RE::NiTransform> skinToBone;
    };

    struct ViewStore {
        std::mutex mutex;
        std::vector<ViewMesh> meshes;
    };
    ViewStore& Views()
    {
        static auto& store = *new ViewStore();  // never destroyed: it holds objects of the game
        return store;
    }

    float HalfToFloat(std::uint16_t half)
    {
        const int exponent = (half >> 10) & 0x1F;
        const float mantissa = static_cast<float>(half & 0x3FF) / 1024.0f;
        const float value = exponent == 0 ? std::ldexp(mantissa, -14) : std::ldexp(1.0f + mantissa, exponent - 15);
        return (half & 0x8000) ? -value : value;
    }

    bool ReadViewMesh(const RebuildTarget& target, ViewMesh& out)
    {
        if (!target.capture || !target.skin || !target.skin->skinData || !target.skin->bones || !target.authored)
            return false;
        if (target.authored->numPartitions == 0)
            return false;
        // Same reading as FSMP's. A dynamic shape keeps its positions elsewhere, so its buffer starts with the next element.
        const auto& part = target.authored->partitions[0];
        const auto count = target.authored->vertexCount;
        const auto* raw = part.buffData ? part.buffData->rawVertexData : nullptr;
        auto desc = part.vertexDesc;  // GetSize is not const
        const std::uint32_t stride = desc.GetSize();
        using Flag = RE::BSGraphics::Vertex;
        std::uint32_t offset = desc.HasFlag(Flag::VF_VERTEX) ? 16 : 0;
        for (const auto flag : {Flag::VF_UV, Flag::VF_UV_2, Flag::VF_NORMAL, Flag::VF_TANGENT, Flag::VF_COLORS})
            offset += desc.HasFlag(flag) ? 4 : 0;
        if (!raw || target.written.size() != count || target.capture->positions.size() != count ||
            !desc.HasFlag(Flag::VF_SKINNED) || offset + 12 > stride)
            return false;
        const auto boneCount = target.skin->skinData->GetBoneCount();
        for (std::uint32_t b = 0; b < boneCount; ++b) {
            out.bones.emplace_back(target.skin->bones[b]);
            out.skinToBone.push_back(target.skin->skinData->GetBoneDataSkinToBone(b));
        }
        out.weights.resize(count);
        out.boneIndices.resize(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint16_t halves[4];
            std::memcpy(halves, raw + static_cast<std::size_t>(i) * stride + offset, sizeof(halves));
            std::memcpy(out.boneIndices[i].data(), raw + static_cast<std::size_t>(i) * stride + offset + 8, 4);
            for (int k = 0; k < 4; ++k)
                out.weights[i][k] = k < part.bonesPerVertex ? HalfToFloat(halves[k]) : 0.0f;
        }
        out.positions = target.written;
        out.original = target.capture->positions;
        if (target.meshToBody)
            TransformPositions(target.meshToBody->Invert(), out.original);
        out.triangles = target.capture->triangles;
        if (const auto it = Track().rebuildMappings.find(target.capture->bodyName);
            it != Track().rebuildMappings.end() && it->second && it->second->vertices.size() == count) {
            out.distances.reserve(count);
            for (const auto& vertex : it->second->vertices)
                out.distances.push_back(std::sqrt(LengthSquared(vertex.offset)));
        }
        return !out.triangles.empty();
    }

    void ClearCollisionView()
    {
        std::lock_guard lock(Views().mutex);
        Views().meshes.clear();
    }

    // UI-task thread, after the checks of the player and the followers.
    void PublishCollisionView()
    {
        std::vector<ViewMesh> meshes;
        if (g_viewMode.load() != 0) {
            const auto add = [&](const std::shared_ptr<ActorTrack>& track) {
                TrackScope scope(track);
                for (const auto& target : track->rebuildTargets) {
                    ViewMesh mesh;
                    if (ReadViewMesh(target, mesh))
                        meshes.push_back(std::move(mesh));
                    else if (ShouldLogWarningOnce("viewer:" + std::to_string(target.id)))
                        SKSE::log::warn("[HCBF][VIEW] target={} cannot be shown", target.id);
                }
            };
            add(g_playerTrack);
            for (const auto& track : g_followerTracks)
                add(track);
        }
        g_viewPublishes.fetch_add(1);
        std::lock_guard lock(Views().mutex);
        Views().meshes.swap(meshes);
    }

    void SwitchCollisionView()
    {
        const int mode = (g_viewMode.load() + 1) % static_cast<int>(ViewMode::kCount);
        g_viewMode.store(mode);
        g_viewPublishes.store(0);
        g_viewReportNs.store(mode != 0 ? SteadyNowNs() + 2'000'000'000 : 0);
        static constexpr const char* kNames[] = {
            "HCBF viewer: off", "HCBF viewer: collision, front", "HCBF viewer: collision, all", "HCBF viewer: without HCBF"};
        SKSE::log::info("[HCBF][VIEW] {}", kNames[mode]);
        if (const auto* tasks = SKSE::GetTaskInterface())
            tasks->AddTask([mode] { RE::SendHUDMessage::ShowHUDMessage(kNames[mode]); });
    }

    int g_viewKey = VK_SCROLL;
    std::string g_viewKeyName = "ScrollLock";

    // [Viewer] Key= in the INI: F1-F24, A-Z, 0-9, Num0-Num9 or one of the names below. 0 = unknown.
    int ViewKeyFromName(std::string name)
    {
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        static constexpr std::pair<std::string_view, int> kKeys[] = {
            {"SCROLLLOCK", VK_SCROLL}, {"PAUSE", VK_PAUSE}, {"INSERT", VK_INSERT}, {"DELETE", VK_DELETE}, {"HOME", VK_HOME},
            {"END", VK_END}, {"PAGEUP", VK_PRIOR}, {"PAGEDOWN", VK_NEXT}, {"NUM*", VK_MULTIPLY}, {"NUM/", VK_DIVIDE},
            {"NUM+", VK_ADD}, {"NUM-", VK_SUBTRACT}};
        for (const auto& [key, code] : kKeys) {
            if (name == key)
                return code;
        }
        if (name.size() == 1 && std::isalnum(static_cast<unsigned char>(name[0])))
            return name[0];
        if (name.size() == 4 && name.starts_with("NUM") && name[3] >= '0' && name[3] <= '9')
            return VK_NUMPAD0 + (name[3] - '0');
        if ((name.size() == 2 || name.size() == 3) && name[0] == 'F') {
            const int number = std::atoi(name.c_str() + 1);
            if (number >= 1 && number <= 24)
                return VK_F1 + number - 1;
        }
        return 0;
    }

    void ReadViewKey()
    {
        wchar_t text[32]{};
        ::GetPrivateProfileStringW(L"Viewer", L"Key", L"ScrollLock", text, 32, g_configPath.c_str());
        std::string name;
        for (const wchar_t* c = text; *c && *c < 128; ++c)
            name += static_cast<char>(*c);
        if (const int key = ViewKeyFromName(name); key != 0) {
            g_viewKey = key;
            g_viewKeyName = name;
        } else {
            SKSE::log::warn("[HCBF][VIEW] unknown key '{}' in the INI; using {}", name, g_viewKeyName);
        }
    }

    bool ViewKeyPressed()
    {
        static bool wasDown = false;
        DWORD process = 0;
        ::GetWindowThreadProcessId(::GetForegroundWindow(), &process);
        const bool down = process == ::GetCurrentProcessId() && (::GetAsyncKeyState(g_viewKey) & 0x8000) != 0;
        const bool pressed = down && !wasDown;
        wasDown = down;
        return pressed;
    }

    bool FillCollisionFrame(hcbf_viewer::Frame& frame)
    {
        const auto mode = static_cast<ViewMode>(g_viewMode.load());
        if (mode == ViewMode::kOff)
            return false;
        const auto reportNs = g_viewReportNs.load();
        const bool report = reportNs != 0 && SteadyNowNs() >= reportNs;
        if (report)
            g_viewReportNs.store(0);
        frame.report = report;
        // A magenta mark in the upper right corner: visible whenever the overlay itself reaches the screen.
        // Nested outlines, because everything is drawn as lines.
        for (int ring = 0; ring < 8; ++ring) {
            const float inset = 0.008f * static_cast<float>(ring);
            const float left = 0.82f + inset, right = 0.96f - inset, top = 0.93f - inset * 1.6f, bottom = 0.70f + inset * 1.6f;
            const auto first = static_cast<std::uint32_t>(frame.vertices.size());
            for (const auto& [x, y] : {std::pair{left, top}, std::pair{right, top}, std::pair{right, bottom}, std::pair{left, bottom}})
                frame.vertices.push_back({{x, y, 0.5f, 1.0f}, {1.0f, 0.0f, 1.0f, 1.0f}});
            for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u, 2u, 1u, 0u, 3u, 2u, 0u})
                frame.indices.push_back(first + corner);
        }
        auto* ui = RE::UI::GetSingleton();
        auto* camera = RE::Main::WorldRootCamera();
        if (!ui || !camera || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) || ui->IsMenuOpen("Main Menu")) {
            if (report)
                SKSE::log::info("[HCBF][VIEW] nothing to draw: ui={} camera={} or a loading screen", ui != nullptr, camera != nullptr);
            return true;
        }
        const auto& m = camera->GetRuntimeData().worldToCam;
        frame.frontFacesOnly = mode != ViewMode::kAll;

        std::lock_guard lock(Views().mutex);
        std::vector<RE::NiTransform> pose;
        for (const auto& mesh : Views().meshes) {
            pose.clear();
            for (std::size_t b = 0; b < mesh.bones.size(); ++b)
                pose.push_back(mesh.bones[b] ? mesh.bones[b]->world * mesh.skinToBone[b] : RE::NiTransform{});
            const auto& positions = mode == ViewMode::kOriginal ? mesh.original : mesh.positions;
            const auto first = static_cast<std::uint32_t>(frame.vertices.size());
            for (std::size_t i = 0; i < positions.size(); ++i) {
                const RE::NiPoint3 p{positions[i].x, positions[i].y, positions[i].z};
                RE::NiPoint3 world{};
                float total = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    const float weight = mesh.weights[i][k];
                    const std::size_t bone = mesh.boneIndices[i][k];
                    if (weight <= 0.0f || bone >= pose.size() || !mesh.bones[bone])
                        continue;
                    world += (pose[bone] * p) * weight;
                    total += weight;
                }
                hcbf_viewer::Vertex vertex{};
                if (total > 0.0f) {
                    world = world / total;
                    const auto row = [&](int r) { return m[r][0] * world.x + m[r][1] * world.y + m[r][2] * world.z + m[r][3]; };
                    const float w = row(3);
                    vertex.clip[0] = row(0);
                    vertex.clip[1] = row(1);
                    vertex.clip[2] = 0.5f * w;  // only cuts off what is behind the camera
                    vertex.clip[3] = w;
                } else {
                    vertex.clip[3] = -1.0f;  // without bones: clipped away
                }
                float color[3]{0.35f, 0.65f, 1.0f};  // blue: the shape without HCBF, or not calculated yet
                if (mode != ViewMode::kOriginal && !mesh.distances.empty()) {
                    // Distance to the Body: 0 green, 1 yellow, 3 and more red.
                    const float distance = mesh.distances[i];
                    color[0] = std::clamp(distance, 0.0f, 1.0f);
                    color[1] = 1.0f - std::clamp((distance - 1.0f) / 2.0f, 0.0f, 1.0f);
                    color[2] = 0.0f;
                }
                std::copy_n(color, 3, vertex.color);
                vertex.color[3] = 0.8f;
                frame.vertices.push_back(vertex);
            }
            for (const auto& t : mesh.triangles) {
                if (t.a < positions.size() && t.b < positions.size() && t.c < positions.size())
                    frame.indices.insert(frame.indices.end(), {first + t.a, first + t.b, first + t.c});
            }
            if (report) {
                std::size_t visible = 0;
                for (std::size_t i = first; i < frame.vertices.size(); ++i) {
                    const auto& c = frame.vertices[i].clip;
                    visible += c[3] > 0.0f && std::abs(c[0]) <= c[3] && std::abs(c[1]) <= c[3];
                }
                const auto& c = frame.vertices[first].clip;
                SKSE::log::info("[HCBF][VIEW] mesh: vertices={} triangles={} bones={} on screen={} first vertex clip=({:.2f}, {:.2f}, w {:.2f})",
                                positions.size(), mesh.triangles.size(), mesh.bones.size(), visible, c[0], c[1], c[3]);
            }
        }
        if (report) {
            const auto& t = camera->world.translate;
            SKSE::log::info("[HCBF][VIEW] mode={} meshes={} publishes={} targets={} camera=({:.0f}, {:.0f}, {:.0f})",
                            static_cast<int>(mode), Views().meshes.size(), g_viewPublishes.load(), g_playerTrack->rebuildTargets.size(), t.x, t.y, t.z);
            for (int r = 0; r < 4; ++r)
                SKSE::log::info("[HCBF][VIEW] camera matrix row {}: {:.5f} {:.5f} {:.5f} {:.3f}", r, m[r][0], m[r][1], m[r][2], m[r][3]);
        }
        return true;
    }

    struct HudDrawHook {
        static void PostDisplay(RE::HUDMenu* menu)
        {
            original(menu);
            hcbf_viewer::DrawOverlay();
        }
        static inline REL::Relocation<decltype(PostDisplay)> original;
    };

    void InstallCollisionView()
    {
        ReadViewKey();
        auto* renderer = RE::BSGraphics::Renderer::GetRendererDataSingleton();
        void* swapChain = renderer ? renderer->renderWindows[0].swapChain : nullptr;
        const bool installed = hcbf_viewer::InstallOverlay(swapChain, renderer ? renderer->context : nullptr,
            [] {
                if (ViewKeyPressed())
                    SwitchCollisionView();
            },
            &FillCollisionFrame,
            [](const char* line) { SKSE::log::info("[HCBF][VIEW] {}", line); });
        if (installed) {
            REL::Relocation<std::uintptr_t> table{ RE::VTABLE_HUDMenu[0] };
            HudDrawHook::original = table.write_vfunc(0x06, HudDrawHook::PostDisplay);
        }
        SKSE::log::info("[HCBF][VIEW] developer build with the collision viewer, not for release; {} switches the view (installed={})", g_viewKeyName, installed);
    }
