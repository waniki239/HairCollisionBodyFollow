// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: FSMP startup and deferred integration work.
// Included by main.cpp in the same private namespace as fsmp_runtime.inl.

    bool IsFsmpSender(const char* sender)
    {
        if (!sender) return false;
        std::string value(sender);
        std::transform(value.begin(), value.end(), value.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return value.find("hdtsmp64") != std::string::npos;
    }

    // Searches the loaded image of the DLL that implements `api`.
    bool FsmpImageContains(const hdt::PluginInterface* api, std::string_view needle)
    {
        const auto* vtable = *reinterpret_cast<const void* const*>(api);
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(vtable), &module) || !module)
            return false;
        const auto* base = reinterpret_cast<const char*>(module);
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        const auto* section = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (!(section->Characteristics & IMAGE_SCN_MEM_READ) ||
                (section->Characteristics & (IMAGE_SCN_MEM_DISCARDABLE | IMAGE_SCN_MEM_EXECUTE)))
                continue;
            const std::string_view data(base + section->VirtualAddress, section->Misc.VirtualSize);
            if (data.find(needle) != std::string_view::npos)
                return true;
        }
        return false;
    }

    // HCBF uses two things every official FSMP with Plugin API 2.x offers: PreStepEvent (as a heartbeat only) and the
    // Papyrus function DynamicHDT.ResetPhysics. Both listener functions belong to API 2.0, so the later API
    // versions of official FSMP and of forks do not matter here.
    void HandleFsmpStartup(SKSE::MessagingInterface::Message* message)
    {
        if (!message || message->type != hdt::PluginInterface::MSG_STARTUP ||
            !IsFsmpSender(message->sender) || !message->data) {
            return;
        }
        auto* api = static_cast<hdt::PluginInterface*>(message->data);
        const auto& version = api->getVersionInfo().interfaceVersion;
        const auto& bullet = api->getVersionInfo().bulletVersion;
        if (version.major != 2) {
            SKSE::log::error("[HCBF] FSMP Plugin API {}.{}.{} is not supported (2.x required); hair collision deformation disabled",
                             version.major, version.minor, version.patch);
            return;
        }
        if (!FsmpImageContains(api, "ResetPhysics")) {
            SKSE::log::error("[HCBF] this FSMP build (Plugin API {}.{}.{}) has no DynamicHDT.ResetPhysics; hair collision deformation disabled. Update FSMP to 4.1.1 or later.",
                             version.major, version.minor, version.patch);
            return;
        }
        hdt::PluginInterface* expected = nullptr;
        if (g_fsmpInterface.compare_exchange_strong(expected, api, std::memory_order_acq_rel)) {
            // CopyFsmpObjects reads Bullet's array by its layout, which is the same in Bullet 2.89, 3.17, 3.24 and 3.25.
            const bool knownLayout = bullet.major == 3;
            if (version.minor < 2 && !knownLayout)
                SKSE::log::warn("[HCBF] FSMP uses Bullet {}.{}.{}; HCBF does not check whether FSMP rebuilt the player's physics",
                                bullet.major, bullet.minor, bullet.patch);
            g_checkPlayerRebuild.store(version.minor < 2 && knownLayout, std::memory_order_release);
            ConnectRebuildHeartbeat(api);
            SKSE::log::info("[HCBF] connected to FSMP Plugin API {}.{}.{}; rebuildDelayMs={}",
                            version.major, version.minor, version.patch, g_runtimeOptions.rebuildDelayMs);
        }
    }

    void CALLBACK InitialPlayerScanWorkCallback(PTP_CALLBACK_INSTANCE, void*, PTP_WORK)
    {
        QueueInitialPlayerScanTask();
        g_initialPlayerScanWorkQueued.store(false, std::memory_order_release);
    }

    void NotifyInitialPlayerScanNeeded() noexcept
    {
        // FSMP may dispatch events before the player 3D tree is ready. Coalesce
        // notifications while the deferred UI scan is queued; a later event
        // retries if the previous attempt found no loaded player Body.
        auto* work = g_initialPlayerScanWork;
        if (!work)
            return;
        // Rate-limit lifecycle checks: before initial confirmation this avoids
        // repeated discovery walks; afterward it bounds the lightweight selected
        // Geometry attachment/identity check to at most once per 250 ms once confirmed (1 s before).
        const ULONGLONG now = GetTickCount64();
        const ULONGLONG last = g_lastInitialScanRequestTick.load(std::memory_order_relaxed);
        // The diagnostic body-change probe may ask for a shorter spacing (never longer).
        ULONGLONG spacing = Track().initialPlayerScanComplete.load(std::memory_order_acquire)
            ? kConfirmedScanIntervalMs : kInitialScanRetryIntervalMs;
        if (g_runtimeOptions.diagnosticsEnabled && g_runtimeOptions.bodyChangeProbeIntervalMs != 0)
            spacing = std::min<ULONGLONG>(spacing, g_runtimeOptions.bodyChangeProbeIntervalMs);
        if (last != 0 && now - last < spacing)
            return;
        if (g_initialPlayerScanWorkQueued.exchange(true, std::memory_order_acq_rel))
            return;
        g_lastInitialScanRequestTick.store(now, std::memory_order_relaxed);
        SubmitThreadpoolWork(work);
    }

