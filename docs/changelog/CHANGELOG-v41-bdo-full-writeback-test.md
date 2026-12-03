# v0.2.16 RC1 Fix5 — restricted BDO Full writeback test

- Added the opt-in CMake option `WBVP_BDO_WRITEBACK_TEST` (default OFF).
- When enabled in a non-analysis build, writeback is permitted for the exact
  `_BDO_colHFullBDO` collision body only; the existing `colWigMid` path is unchanged.
- `_BDO_colHMidBDO` and `_BDO_colHMiniBDO` remain excluded from writeback in this
  first test build. Analysis-only mode continues to inventory/map supported BDO
  collision bodies without calling `setSkinPosition`.
- Added startup logging that states whether the restricted BDO writeback test is enabled.
- Retained Fix5 `package.bat` unchanged.
- This source package is not a Windows/MSVC build result; compile with the explicit
  CMake options documented in README.md before packaging/testing.
