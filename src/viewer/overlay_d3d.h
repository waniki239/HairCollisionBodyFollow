// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Developer tool, only on the branch tool/collision-viewer. Never merged, never released.
#pragma once

#include <cstdint>
#include <vector>

namespace hcbf_viewer {
    struct Vertex {
        float clip[4];
        float color[4];
    };

    struct Frame {
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;  // triangles
        bool frontFacesOnly{true};
        bool report{false};  // log how this frame was drawn
    };

    using FillFrame = bool (*)(Frame& frame);  // false: nothing to draw
    using LogLine = void (*)(const char* line);
    using Tick = void (*)();

    // tick runs before every Present of the game's swap chain.
    bool InstallOverlay(void* swapChain, void* deviceContext, Tick tick, FillFrame fill, LogLine log);

    // Draws into the render target that is bound now. Called right after the game has drawn its HUD, so the picture takes the
    // same way to the screen as the HUD, also with frame generation. Drawing at Present was not seen there.
    void DrawOverlay();
}
