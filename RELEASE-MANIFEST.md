# HCBF / FSMP Beta 4 release manifest

| Component | Version / ref | Role |
|---|---|---|
| HCBF | `v0.2.17` | Plugin source and runtime package (release) |
| HCBF CMake | `0.2.17` | Numeric project version |
| HCBF vcpkg | `0.2.17` | Numeric manifest version |
| FSMP | `4.1.1` | FSMP project version (upstream base; unchanged by HCBF) |
| FSMP Plugin API | `2.1.0` (hcbf-integration) / `2.2.0` (hcbf-diagnostics) | Product / diagnostics |
| FSMP repository / branches | `waniki239/hdtSMP64-HCBF`: `hcbf-integration`, `hcbf-diagnostics` | Build sources |
| FSMP upstream base | `2215ec3ba09adf0843a3291ed0437a6ca6d385e2` (FSMP 4.1.1; code identical to `e52ad96`) | Common base of both branches |

The HCBF and FSMP product versions are not the same namespace as the FSMP Plugin API version. Do not change the FSMP CMake project version to 2.2.0.

## Build order

1. Build FSMP from branch `hcbf-integration` (product, API 2.1.0), or from `hcbf-diagnostics` (API 2.2.0) when diagnostics are needed.
2. Build HCBF from this source package using the user's existing CommonLibSSE-NG installation.
3. Install both matching DLLs and perform in-game diagnostics.

HCBF source compilation and Skyrim testing are intentionally left to the user. This package has not been compiled with Windows/MSVC here.

## Beta 3 scope

- Adds per-published-snapshot Body baseline/current CSV pairs with generation, revision, Geometry, Skin, partition, and process-session identity.
- Adds matching identity fields to Body deformation metrics logs.
- No tracking, mapping, writeback, FSMP, or physics behavior changes.
- Windows/MSVC compilation and in-game verification remain required.


## Beta 4 scope

- Keeps every diagnostic FSMP mapping CSV with session, capture, epoch, Body generation/revision, and export-sequence identity.
- Adds the same identity to each mapping CSV row and export log.
- Diagnostic export only; no tracking, mapping math, writeback, FSMP callback, or physics behavior changes.
- Windows/MSVC compilation and Skyrim in-game verification remain required.
