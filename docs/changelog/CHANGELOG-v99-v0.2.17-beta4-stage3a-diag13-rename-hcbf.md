# v99 — v0.2.17-beta4-stage3a-diag13-rename-hcbf

Project renamed: WeightBodyVertexProbe (WBVP) -> HairCollisionBodyFollow (HCBF). No behavior change.

- Plugin/DLL/CMake project: `HairCollisionBodyFollow` (SKSE plugin name, `HairCollisionBodyFollow.dll`);
  vcpkg manifest name `hair-collision-body-follow`.
- Config and log: `HairCollisionBodyFollow.ini`, `HairCollisionBodyFollow.log`. The old INI is NOT migrated;
  a new default INI (`Enabled=0`) is written on the first start.
- Log prefix `[HCBF]`, diagnostic CSV prefix `HCBF_`, macros `HCBF_ANALYSIS_ONLY` / `HCBF_BUILD_TAG` /
  CMake variable `HCBF_COMMONLIB_PREFIX`, generated header `hcbf_build_tag.h`.
- Papyrus: script `HCBFNative` (was `WBVPNative`); `NotifyBodyUpdated` unchanged. `scripts/HCBFNative.pex` is the old PEX
  with only its script-name string replaced (same length, so no offsets changed); it was not recompiled.
- Files: `BUILD-HCBF.bat`, `HCBF-FSMP-API-BASE.md`, `HCBF-FSMP-INTEGRATION.md`.
- The FSMP patch keeps the FSMP fork's existing member names `m_wbvpBodyId` / `m_wbvpOwnerFormId`: the
  patch only uses them (they are declared in the fork), so renaming them there must be done in the fork first.
- Unchanged on purpose: older CHANGELOG-v*.md / README-v1*-notes.txt (history) and the external names of the FSMP fork
  (`waniki239/hdtSMP64-WBVP`, branch `wbvp-integration`).
- Delete the old build folder before building, and remove the old DLL/INI/PEX from the game folder
  (two DLLs would both register with FSMP).
