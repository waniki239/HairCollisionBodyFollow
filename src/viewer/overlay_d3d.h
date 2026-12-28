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

    // Called before each Present on the render thread. Returns false when nothing is to be drawn.
    using FillFrame = bool (*)(Frame& frame);
    using LogLine = void (*)(const char* line);

    // gameView: the game's own render target view of the back buffer, only compared.
    bool InstallOverlay(void* swapChain, void* gameView, FillFrame fill, LogLine log);
}
