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

    // Comma-separated shape names, compared without case.
    std::vector<std::string> ParseNameList(std::string value)
    {
        value = StripInlineComment(std::move(value)) + ",";
        std::transform(value.begin(), value.end(), value.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::vector<std::string> names;
        for (std::size_t begin = 0, end = 0; (end = value.find(',', begin)) != std::string::npos; begin = end + 1) {
            if (auto name = Trim(value.substr(begin, end - begin)); !name.empty())
                names.push_back(std::move(name));
        }
        return names;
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
                             << "RebuildOnWiderRestBody=1\n\n"
                             << "; Diagnostic probe (needs Diagnostics Enabled=1): log when the live Body vertices change,\n"
                             << "; e.g. after RaceMenu/OBody morph edits. Interval in ms (100-60000); 0 = off. Log-only.\n"
                             << "[BodyChange]\n"
                             << "ProbeIntervalMs=1000\n"
                             << "; ConfirmWithoutNotify (0/1, default 1): confirm the initial Body by itself once its rest\n"
                             << "; baseline is validated. 0 = legacy: wait for HCBFNative.NotifyBodyUpdated from a MOD.\n"
                             << "ConfirmWithoutNotify=1\n\n"
                             << "; Experimental: also follow BHUNP, i.e. a body shape named \"BaseShape\". 3BA is used first when both are worn.\n"
                             << "; 0: only 3BA.\n"
                             << "[Body]\n"
                             << "BHUNP=1\n"
                             << "; Shapes: further body shape names separated by commas, for a body or outfit that is based on one of the supported bodies but\n"
                             << "; names it differently. See [HCBF][BODY] in the log for the name. A number at the end of a known name (\"3BA1\") needs no entry.\n"
                             << "Shapes=\n"
                             << "\n"
                             << "; Prototype: raise the hair collision to the outside of the worn armor, so that hair rests on it. Enabled=0 turns it off.\n"
                             << "; Limit: how far at most (0.5-10, game units; 1 is about 1.4 cm). Higher covers larger pauldrons, but hair may float.\n"
                             << "[Armor]\n"
                             << "Enabled=1\n"
                             << "Limit=4\n"
                             << "\n"
                             << "; Body collision meshes of the player's hair are found automatically (bones, FSMP XML, distance to the body).\n"
                             << "; AutoDetect=0: only HP2, HP2B, BDO, KS Hairdos SMP and the names in Include.\n"
                             << "; Include / Exclude: shape names separated by commas, e.g. Exclude=collision body. See [HCBF][DETECT] in the log.\n"
                             << "; FitToBody=1: a collision mesh built for another body shape is fitted to the unmorphed body in memory, so it need not\n"
                             << "; be rebuilt in BodySlide. 0: used as built, e.g. when it was made larger on purpose to keep hair off thick outfits.\n"
                             << "[Hair]\n"
                             << "AutoDetect=1\n"
                             << "FitToBody=1\n"
                             << "; Wigs=1: also examine wigs, i.e. equipment worn in the head, hair, long hair, circlet or ears slot. 0: only the hair\n"
                             << "; chosen in RaceMenu.\n"
                             << "Wigs=1\n"
                             << "Include=\n"
                             << "Exclude=\n"
                             << "\n"
                             << "; Followers near the player (female teammates with a supported body) are handled like the player.\n"
                             << "; Max: how many at once (0-20).\n"
                             << "[Followers]\n"
                             << "Enabled=1\n"
                             << "Max=4\n\n"
                             << "; After a body change the player's physics is rebuilt once. The body must stay unchanged this\n"
                             << "; long before that happens (ms, 0-5000), so one change made in several steps costs one rebuild.\n"
                             << "[FSMP]\n"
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
            bool inHairSection = false;
            bool inBodySection = false;
            bool inArmorSection = false;
            bool inFollowersSection = false;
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
                    inHairSection = section == "hair";
                    inBodySection = section == "body";
                    inArmorSection = section == "armor";
                    inFollowersSection = section == "followers";
                    continue;
                }
                if (!inDiagnosticsSection && !inMappingSection && !inBodyChangeSection && !inFsmpSection && !inHairSection && !inBodySection && !inArmorSection && !inFollowersSection)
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
                else if ((inMappingSection && key == "skipunchangedwriteback") ||
                         (inFsmpSection && key == "forcerebuildmode"))
                    continue;  // options of versions that used the FSMP fork
                else if (inBodyChangeSection && key == "confirmwithoutnotify")
                    g_runtimeOptions.confirmWithoutNotify = ParseBoolean(line.substr(equals + 1), true);
                else if (inBodySection && key == "bhunp")
                    g_runtimeOptions.supportBhunp = ParseBoolean(line.substr(equals + 1), true);
                else if (inFollowersSection && key == "enabled")
                    g_runtimeOptions.followFollowers = ParseBoolean(line.substr(equals + 1), true);
                else if (inFollowersSection && key == "max") {
                    try {
                        g_runtimeOptions.maxFollowers = static_cast<std::uint32_t>(std::min<unsigned long>(
                            std::stoul(Trim(StripInlineComment(line.substr(equals + 1)))), 20ul));
                    } catch (...) {
                        // keep the default
                    }
                }
                else if (inArmorSection && key == "enabled")
                    g_runtimeOptions.followArmor = ParseBoolean(line.substr(equals + 1), true);
                else if (inArmorSection && key == "limit") {
                    try {
                        const float limit = std::stof(Trim(StripInlineComment(line.substr(equals + 1))));
                        if (std::isfinite(limit))
                            g_runtimeOptions.armorLimit = std::clamp(limit, 0.5f, 10.0f);
                    } catch (...) {
                        // keep the default
                    }
                }
                else if (inBodySection && key == "shapes")
                    g_runtimeOptions.extraBodyShapes = ParseNameList(line.substr(equals + 1));
                else if (inHairSection && key == "autodetect")
                    g_runtimeOptions.autoDetectHair = ParseBoolean(line.substr(equals + 1), true);
                else if (inHairSection && key == "fittobody")
                    g_runtimeOptions.fitHairToBody = ParseBoolean(line.substr(equals + 1), true);
                else if (inHairSection && key == "wigs")
                    g_runtimeOptions.followWigs = ParseBoolean(line.substr(equals + 1), true);
                else if (inHairSection && key == "include")
                    g_runtimeOptions.includedHairShapes = ParseNameList(line.substr(equals + 1));
                else if (inHairSection && key == "exclude")
                    g_runtimeOptions.excludedHairShapes = ParseNameList(line.substr(equals + 1));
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
                                    inDiagnosticsSection ? "Diagnostics" : inMappingSection ? "Mapping" : inBodyChangeSection ? "BodyChange" : inHairSection ? "Hair" : inBodySection ? "Body" : inArmorSection ? "Armor" : inFollowersSection ? "Followers" : "FSMP");
                }
            }

            SKSE::log::info("[HCBF] diagnostics={} rebuildMappingOnWiderRestBody={} bodyChangeProbeIntervalMs={} confirmWithoutNotify={} bhunp={} extraBodyShapes={} wigs={} followers={} armor={} config='{}'",
                            g_runtimeOptions.diagnosticsEnabled ? "enabled" : "disabled",
                            g_runtimeOptions.rebuildMappingOnWiderRestBody,
                            g_runtimeOptions.bodyChangeProbeIntervalMs, g_runtimeOptions.confirmWithoutNotify, g_runtimeOptions.supportBhunp, g_runtimeOptions.extraBodyShapes.size(), g_runtimeOptions.followWigs,
                            g_runtimeOptions.followFollowers ? g_runtimeOptions.maxFollowers : 0u,
                            g_runtimeOptions.followArmor ? g_runtimeOptions.armorLimit : 0.0f,
                            g_configPath.string());
        } catch (const std::exception& e) {
            SKSE::log::warn("[HCBF] failed to load runtime options; diagnostics remain disabled: {}", e.what());
        }
    }

