# WBVP v0.2.16 RC1 Fix16 Probe Fix9 — alandtse CommonLibSSE-NG

- Switched the CommonLibSSE-NG source dependency from CharmedBaryon v3.7.0 to the maintained `alandtse/CommonLibSSE-NG` `ng` line.
- Pinned the dependency to commit `47fdd271887ae41b3e1d78ddbf1368c73a6070a9` (verified as the latest `ng` branch commit available on 2026-11-26) for reproducible builds.
- Added the maintained branch's required vcpkg dependencies: `directxmath` and `directxtk`; retained `fmt`, `rapidcsv`, and `spdlog` for the CommonLib CMake configuration.
- Link the plugin directly against the upstream `CommonLibSSE::CommonLibSSE` target. Keep the explicit local `SKSEPluginInfo` translation unit to preserve the probe's existing Address Library and StructCompatibility metadata without depending on the upstream helper's version parsing.
- Use the upstream defaults for SE/AE/VR support, which keeps the CommonLib runtime-layout definitions consistent with the maintained branch's default multi-runtime build.
- Enable upstream patch-safety diagnostics and disable CommonLib unit tests for this dependency build.
- Keep Fix16 diagnostic-only by default (`WBVP_ANALYSIS_ONLY=ON`), so the reference NIF probe and mapping diagnostics do not write FSMP positions.
- The fixed reference NIF path remains `meshes\\actors\\character\\character assets\\femalebody_0.nif`; reference loading continues through `RE::BSModelDB::Demand()`.
- `package.bat` is retained unchanged from the Fix8 package, which carries the established Fix5 baseline script.

## Verification status

- Verified the selected upstream commit exposes `include/RE/B/BSModelDB.h`, `BSModelDB::DBTraits::ArgsType`, and `BSModelDB::Demand()`.
- Verified the selected upstream CMake requires `spdlog`, `rapidcsv`, and `directxtk`; DirectXTK itself depends on DirectXMath.
- Verified the selected upstream source enables patch-safety support by default and uses C++23.
- Source ZIP created and inspected. DLL compilation and in-game runtime verification have not been performed in this environment.
