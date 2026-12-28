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
    };

    // Called before each Present on the render thread. Returns false when nothing is to be drawn.
    using FillFrame = bool (*)(Frame& frame);
    using LogLine = void (*)(const char* line);

    bool InstallOverlay(void* swapChain, FillFrame fill, LogLine log);
}
