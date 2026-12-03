# v0.2.16 RC1 Fix5 — BDO hair analysis-only build

- Added the `WBVP_ANALYSIS_ONLY` CMake option, disabled by default.
- In analysis-only mode, the FSMP pre-skinning listener inventories every FSMP body
  whose `ownerFormId` matches the player FormID, rather than filtering for `colWigMid`.
- Each unique player-owned FSMP body is recorded once using a fixed 64-slot buffer.
  The physics callback performs bounded atomic operations and fixed-buffer copies only;
  logging is deferred to the normal SKSE task path.
- The analysis build does not read or write skin positions, build Body-to-FSMP mappings,
  or apply collision deformation.
- The default build path remains unchanged when `WBVP_ANALYSIS_ONLY=OFF`.
- This was an intermediate inventory-only experiment; the current Fix5 `package.bat` is preserved in the subsequent source package.
