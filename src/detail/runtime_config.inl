// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Implementation partition: runtime configuration parsing and loading.
// Included by main.cpp inside its private namespace at the original definition point.

    std::string Trim(std::string value)
    {
        const auto first = value.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
            return {};
        const auto last = value.find_last_not_of(" \t\r\n");
        return value.substr(first, last - first + 1);
    }

    // "1 ; note" / "0 # note": values may carry a trailing comment.
    std::string StripInlineComment(std::string value)
    {
        const auto comment = value.find_first_of(";#");
        if (comment != std::string::npos)
            value.erase(comment);
        return value;
    }

    bool ParseBoolean(std::string value, bool fallback)
    {
        value = Trim(StripInlineComment(std::move(value)));
        std::transform(value.begin(), value.end(), value.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (value == "1" || value == "true" || value == "yes" || value == "on")
            return true;
        if (value == "0" || value == "false" || value == "no" || value == "off")
            return false;
        return fallback;
    }

    std::filesystem::path GetPluginDirectory()
    {
        std::array<wchar_t, 32768> executablePath{};
        const DWORD length = GetModuleFileNameW(nullptr, executablePath.data(),
                                                static_cast<DWORD>(executablePath.size()));
        if (length > 0 && static_cast<std::size_t>(length) < executablePath.size()) {
            return std::filesystem::path(std::wstring(executablePath.data(), length))
                .parent_path() / "Data" / "SKSE" / "Plugins";
        }
        return std::filesystem::current_path() / "Data" / "SKSE" / "Plugins";
    }

    void LoadRuntimeOptions()
    {
        try {
            const auto pluginDirectory = GetPluginDirectory();
            std::error_code ec;
            std::filesystem::create_directories(pluginDirectory, ec);
            g_configPath = pluginDirectory / "HairCollisionBodyFollow.ini";

            if (!std::filesystem::exists(g_configPath, ec)) {
                std::ofstream defaults(g_configPath, std::ios::out | std::ios::trunc);
                if (defaults) {
                    defaults << "; HairCollisionBodyFollow runtime options\n"
                             << "; Diagnostics are off by default (no detailed CSV exports, no diagnostic probe).\n"
                             << "; Set Enabled=1 and restart the game when collecting diagnostics.\n\n"
                             << "[Diagnostics]\n"
                             << "Enabled=0\n\n"
                             << "; Rebuild the FSMP mapping when a body mesh with a wider unmorphed rest shape appears.\n"
                             << "[Mapping]\n"
                             << "RebuildOnWiderRestBody=1\n"
                             << "; Skip rewriting every collision vertex on every physics step while FSMP still holds the\n"
                             << "; values written last time (checked with sample vertices; full rewrite at least once a second).\n"
                             << "SkipUnchangedWriteback=1\n\n"
                             << "; Diagnostic probe (needs Diagnostics Enabled=1): log when the live Body vertices change,\n"
                             << "; e.g. after RaceMenu/OBody morph edits. Interval in ms (100-60000); 0 = off. Log-only.\n"
                             << "[BodyChange]\n"
                             << "ProbeIntervalMs=1000\n"
                             << "; ConfirmWithoutNotify (0/1, default 1): confirm the initial Body by itself once its rest\n"
                             << "; baseline is validated. 0 = legacy: wait for HCBFNative.NotifyBodyUpdated from a MOD.\n"
                             << "ConfirmWithoutNotify=1\n\n"
                             << "; Which method is used is decided by the installed FSMP:\n"
                             << ";   HCBF fork of FSMP -> collision vertices are updated inside FSMP (smooth)\n"
                             << ";   official FSMP     -> the collision mesh is updated and FSMP rebuilds the player's physics once\n"
                             << "; ForceRebuildMode=1 uses the second method with the fork, too (for testing).\n"
                             << "; RebuildDelayMs: second method only; the body must stay unchanged this long before the rebuild (0-5000).\n"
                             << "[FSMP]\n"
                             << "ForceRebuildMode=0\n"
                             << "RebuildDelayMs=400\n"
                             ;
                }
            }

            std::ifstream input(g_configPath);
            if (!input) {
                SKSE::log::warn("[HCBF] unable to read config '{}'; diagnostics remain disabled",
                                g_configPath.string());
                return;
            }

            bool inDiagnosticsSection = false;
            bool inMappingSection = false;
            bool inBodyChangeSection = false;
            bool inFsmpSection = false;
            std::string line;
            while (std::getline(input, line)) {
                line = Trim(std::move(line));
                if (line.empty() || line.front() == ';' || line.front() == '#')
                    continue;
                if (line.front() == '[' && line.back() == ']') {
                    auto section = line.substr(1, line.size() - 2);
                    std::transform(section.begin(), section.end(), section.begin(),
                        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    inDiagnosticsSection = section == "diagnostics";
                    inMappingSection = section == "mapping";
                    inBodyChangeSection = section == "bodychange";
                    inFsmpSection = section == "fsmp";
                    continue;
                }
                if (!inDiagnosticsSection && !inMappingSection && !inBodyChangeSection && !inFsmpSection)
                    continue;
                const auto equals = line.find('=');
                if (equals == std::string::npos)
                    continue;
                auto key = Trim(line.substr(0, equals));
                std::transform(key.begin(), key.end(), key.begin(),
                    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (inDiagnosticsSection && key == "enabled")
                    g_runtimeOptions.diagnosticsEnabled = ParseBoolean(line.substr(equals + 1), false);
                else if (inMappingSection && key == "rebuildonwiderrestbody")
                    g_runtimeOptions.rebuildMappingOnWiderRestBody = ParseBoolean(line.substr(equals + 1), true);
                else if (inMappingSection && key == "skipunchangedwriteback")
                    g_runtimeOptions.skipUnchangedWriteback = ParseBoolean(line.substr(equals + 1), true);
                else if (inBodyChangeSection && key == "confirmwithoutnotify")
                    g_runtimeOptions.confirmWithoutNotify = ParseBoolean(line.substr(equals + 1), true);
                else if (inFsmpSection && key == "forcerebuildmode")
                    g_runtimeOptions.forceRebuildMode = ParseBoolean(line.substr(equals + 1), false);
                else if (inFsmpSection && key == "rebuilddelayms") {
                    try {
                        g_runtimeOptions.rebuildDelayMs = static_cast<std::uint32_t>(std::min<unsigned long>(
                            std::stoul(Trim(StripInlineComment(line.substr(equals + 1)))), 5000ul));
                    } catch (...) {
                        // keep the default
                    }
                }
                else if (inBodyChangeSection && key == "probeintervalms") {
                    try {
                        const auto value = std::stoul(Trim(StripInlineComment(line.substr(equals + 1))));
                        g_runtimeOptions.bodyChangeProbeIntervalMs =
                            value == 0 ? 0u : static_cast<std::uint32_t>(std::clamp<unsigned long>(value, 100ul, 60000ul));
                    } catch (...) {
                        // keep the default
                    }
                } else {
                    SKSE::log::warn("[HCBF] config: unknown key '{}' in [{}] ignored", Trim(line.substr(0, equals)),
                                    inDiagnosticsSection ? "Diagnostics" : inMappingSection ? "Mapping" : inBodyChangeSection ? "BodyChange" : "FSMP");
                }
            }

            SKSE::log::info("[HCBF] diagnostics={} rebuildMappingOnWiderRestBody={} skipUnchangedWriteback={} bodyChangeProbeIntervalMs={} confirmWithoutNotify={} config='{}'",
                            g_runtimeOptions.diagnosticsEnabled ? "enabled" : "disabled",
                            g_runtimeOptions.rebuildMappingOnWiderRestBody, g_runtimeOptions.skipUnchangedWriteback,
                            g_runtimeOptions.bodyChangeProbeIntervalMs, g_runtimeOptions.confirmWithoutNotify,
                            g_configPath.string());
        } catch (const std::exception& e) {
            SKSE::log::warn("[HCBF] failed to load runtime options; diagnostics remain disabled: {}", e.what());
        }
    }

