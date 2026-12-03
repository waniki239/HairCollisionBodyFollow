# WBVP v0.2.16 RC1 Fix16 Probe Fix8 — Pin CommonLibSSE-NG source

- Removed the `commonlibsse-ng-ae` vcpkg port dependency. The registry baseline selected CommonLibSSE 3.2.4, whose source lacks `RE/B/BSModelDB.h` and whose `find_path(FAST_CPP_CSV_PARSER_INCLUDE_DIRS "csv.h")` fails with the current fast-cpp-csv-parser include layout.
- Fetch CommonLibSSE-NG directly from the verified `v3.7.0` release tag. The release contains `include/RE/B/BSModelDB.h` and declares `BSModelDB::Demand` with the signature used by the probe.
- Use the upstream CommonLib source as a CMake subproject and link `CommonLibSSE::CommonLibSSE` directly. This avoids the stale Color-Glass vcpkg port and its broken CSV include discovery.
- Add only the CommonLib source-build dependencies to the WBVP vcpkg manifest: fmt, rapidcsv, and spdlog.
- Generate the SKSE plugin metadata translation unit locally, matching the metadata emitted by the upstream CommonLib CMake helper (version 0.2.16, Address Library runtime compatibility, StructCompatibility::Independent).
- Reference NIF loading and the existing diagnostic-only behavior are unchanged. This is a build-system/dependency correction only.
- `package.bat` is retained byte-for-byte from the Fix5 baseline.

## Verification status

- Verified upstream source tag `v3.7.0` contains `include/RE/B/BSModelDB.h` and the `BSModelDB::Demand` declaration.
- Verified its CMake project uses fmt, spdlog, and rapidcsv rather than fast-cpp-csv-parser.
- DLL compilation and in-game runtime verification have not been performed in this environment.
