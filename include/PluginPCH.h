// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
#pragma once

// CommonLibSSE-NG's PCH defines std::literals inside SKSE/RE/REL namespaces,
// but its generated __<Plugin>Plugin.cpp uses the `sv` suffix at global scope.
// Make the string-view literal namespace visible to that generated translation unit.
#include <SKSE/Impl/PCH.h>

// IVirtualMachine.h declares RegisterFunction, but its template definition lives here.
#include <RE/N/NativeFunction.h>

using namespace std::literals;
