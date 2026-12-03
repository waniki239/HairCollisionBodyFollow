# v0.2.16 RC1 Fix5 — BDO collision mapping analysis

- Based on the actual v0.2.16 RC1 Fix5 source archive and its current `package.bat`.
- Added exact target recognition for `_BDO_colHFullBDO`, `_BDO_colHMidBDO`, and `_BDO_colHMiniBDO`; retained `colWigMid` support.
- Kept `_BDO_colHeadBDOH` and other BDO physics bodies out of the deformation target set.
- `WBVP_ANALYSIS_ONLY=ON` inventories all player-owned FSMP bodies, captures the selected hair collision body's pre-skinning positions, and runs the production Body-to-FSMP mapping builder.
- Analysis-only mode exports mapping diagnostics but compiles out the FSMP `setSkinPosition` writeback path. It therefore cannot deform collision vertices.
- Generalized mapping CSV names to include the captured FSMP body name and body ID.
- Production mode uses the same existing mapping and deformation algorithm for the newly recognized BDO collision bodies; no alternate deformation algorithm was introduced.
- Preserved the Fix5 `package.bat` byte-for-byte.

## Validation status

- Source-level guard review and archive checks performed.
- Windows/MSVC compilation and in-game mapping validation remain required before enabling BDO writeback in a normal build.
