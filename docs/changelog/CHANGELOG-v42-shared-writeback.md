# v0.2.16 RC1 Fix5 – shared ColWigMid / BDO Full writeback

- Unified `colWigMid` and `_BDO_colHFullBDO` under one runtime writeback-target predicate and the same production callback path.
- Removed the BDO Full-only `WBVP_BDO_WRITEBACK_TEST` CMake option and compile-time branch. BDO Full is now enabled in a normal writeback build.
- Kept `_BDO_colHMidBDO` and `_BDO_colHMiniBDO` available to the mapping-analysis path only; they are not writeback targets yet.
- Updated startup logging and README to describe the shared path and current target scope.
- Set the source-package diagnostics default to `Enabled=1` for development/testing builds. Existing user INI files are not overwritten by the plugin.
- Retained the Fix5 `package.bat` unchanged.

No deformation math, mapping algorithm, callback lifetime logic, or ColWigMid behavior was intentionally changed.
- Documented that capture/mapping state is currently single-slot; this change does not add simultaneous independent tracking for multiple matching FSMP bodies.
