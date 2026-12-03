# v102 — v0.2.17-beta4-stage3a-diag16-fsmp-abi-fix

Fixes a crash / no-deformation regression when HCBF runs against the API 2.1.0 FSMP (`hcbf-integration`).

- Cause: `PluginInterface::addListener` / `removeListener` were overloaded for four event types in HCBF's header
  (API 2.2 layout), but the API 2.1.0 FSMP declares only three. MSVC places overloads of one name as a group, so the
  vtable slots differ: HCBF's PreSkinning listener was registered on the PostStep dispatcher, never received a
  `PreSkinningEvent` (no capture, no deformation) and, with diagnostics enabled, dereferenced `bodyName` of a
  `PostStepEvent` (`timeStep` = 1/60 as pointer bits) and crashed in `HairCollisionBodyFollow.dll`.
  It was never seen before because earlier tests used the API 2.2.0 FSMP, whose layout matched the header.
- Fix: unique names appended after the overload group: `addPreSkinningListener` / `removePreSkinningListener` (2.1),
  `addPostSkinningListener` / `removePostSkinningListener` (2.2). `include/FSMP/PluginAPI.h` and
  `fsmp_integration.inl` updated. FSMP branches `hcbf-integration` (a07d9b2) and `hcbf-diagnostics` (636652c)
  carry the same change.
- IMPORTANT: this is a binary-incompatible change of the fork's API. Use HCBF diag16 only together with FSMP builds
  of `hcbf-integration` >= a07d9b2 / `hcbf-diagnostics` >= 636652c (older fork builds, including the ones used up
  to diag15, are not compatible). Rebuild FSMP and replace both DLLs together.
