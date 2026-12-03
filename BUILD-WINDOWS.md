# HCBF v0.2.17 Beta 4 — Windows build

## Version alignment

| Item | Version | Meaning |
|---|---:|---|
| HCBF package (`version.txt`) | `v0.2.17` | Full source/runtime package label |
| HCBF CMake project | `0.2.17` | Numeric project version; prerelease suffix is not represented here |
| vcpkg manifest | `0.2.17` | Numeric package version; intentionally matches the HCBF numeric version |
| FSMP Plugin API | `2.2.0` | Required for Beta 2 final collision-geometry diagnostics |
| FSMP CMake project | `4.1.1` | FSMP product/project version; unchanged by this API extension |

Do not treat FSMP Plugin API `2.2.0` as an FSMP product release version. They are separate version namespaces.

## Folder layout

Extract this ZIP so that its top-level `08-HCBF-v0.2.17-Beta4-Fix17-Diagnostic-Snapshot-Identity` folder sits beside the existing shared CommonLib package:

```text
HCBF-Work\
  CommonLibSSE-NG-install\
  08-HCBF-v0.2.17-Beta4-Fix17-Diagnostic-Snapshot-Identity\
    BUILD-HCBF.bat
    package.bat
    version.txt
    ...
```

Do not overwrite or remove the existing `CommonLibSSE-NG-install` folder. This project imports the already-installed CommonLibSSE-NG package and builds HCBF only.

## Build HCBF

Use Visual Studio x64 Native Tools Command Prompt, CMake 3.26+, and the existing vcpkg installation:

```bat
set "VCPKG_ROOT=C:\vcpkg"
cd /d <path-to-HCBF-work>\08-HCBF-v0.2.17-Beta4-Fix17-Diagnostic-Snapshot-Identity
BUILD-HCBF.bat
```

The build script configures HCBF with FSMP writeback enabled and imports the existing shared CommonLib package. It does not rebuild CommonLibSSE-NG.

After a successful Release build:

```bat
package.bat
```

The script validates `version.txt` and creates `HairCollisionBodyFollow-v0.2.17-beta4.zip`. Use `package.bat /release` to create an install ZIP with diagnostics disabled (`Enabled=0`). Plain `package.bat` packs the INI from the source folder, which also has diagnostics off (`Enabled=0`) by default.

Keep `package.bat`, `read-version.ps1`, and `version.txt` in the source folder. The runtime ZIP contains only the MOD DLL, optional INI, and required Papyrus PEX/PSC files.

## Beta 2 changes

- Retains the v0.2.17 Fix17 current-Body-position writeback behavior.
- Adds HCBF-side capture and CSV export for FSMP's final skinned collision vertices and active point/triangle collider primitives.
- Requires the companion FSMP Plugin API 2.2.0 source patch for the new final-geometry event. API 2.1.x retains deformation but cannot provide the new final-geometry diagnostics.
- Does not change the HCBF tracking/writeback algorithm or FSMP collision/solver behavior; the FSMP patch adds a read-only event at the post-update, pre-narrowphase boundary.

The FSMP project version remains `4.1.1`; only its Plugin API minor version is raised from `2.1.0` to `2.2.0`.

A successful compile is not evidence of in-game correctness. Validate normal tracking, equipped → unequipped → equipped transitions, repeated Body changes, load/new-game transitions, and the final-collision CSV error statistics.

## Verification status of this source package

- Source/package metadata and documentation alignment: checked.
- Windows/MSVC build: not run here.
- Skyrim in-game verification: not run here.

## Beta 3 diagnostic snapshot identity

When diagnostics are enabled, each published Body snapshot exports a matching baseline/current CSV pair. Filenames include process session, Body generation, snapshot revision, Geometry, Skin, and partition identities. The `Body deformation metrics` log carries the same identity fields. This allows the exact arrays used for each metric line to be compared without relying on the separately exported partition-local vertex CSV.

## Beta 4 diagnostic mapping history

- FSMP mapping CSVs are now unique per mapping build and include the same process-session token as BodySnapshot CSVs, body ID, capture key, tracking epoch, Body generation/revision, and export sequence.
- This preserves historical mappings for separate Body generations/revisions instead of retaining only the last CSV for an FSMP body ID.
- The change is diagnostic-only; it does not alter mapping or writeback calculations.
