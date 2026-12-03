# HCBF v0.2.17 Beta 2 / FSMP API integration baseline

## Version matrix

- HCBF source/runtime package: `v0.2.17-beta2` (`version.txt`)
- HCBF CMake/vcpkg numeric version: `0.2.17` (the prerelease suffix is carried by `version.txt`)
- FSMP repository: `waniki239/hdtSMP64-HCBF`
- FSMP branches: `hcbf-integration` (API 2.1.0, product), `hcbf-diagnostics` (API 2.2.0, diagnostics)
- FSMP project version: `4.1.1` (upstream base, unchanged by HCBF)
- FSMP Plugin API baseline: `2.1.0`
- FSMP Plugin API for Beta 2 final-collision diagnostics: `2.2.0`
- Upstream base commit of both branches: `2215ec3ba09adf0843a3291ed0437a6ca6d385e2` (FSMP 4.1.1; code identical to `dev` `e52ad96`)

The Plugin API version is independent of the FSMP project version. Beta 2 appends the post-skinning listener methods to the existing API 2.1 interface; it does not change the FSMP CMake project version.

## Compatibility

HCBF accepts FSMP Plugin API major version `2` with minor version `1` or later. API 2.1.x provides the existing pre-skinning deformation path. API 2.2.x additionally provides the read-only post-skinning collision-geometry event required by Beta 2 CSV diagnostics. Other major versions are not accepted by the current compatibility check.

The `include/FSMP/PluginAPI.h` file in this HCBF source package must stay synchronized with the matching FSMP `src/PluginAPI.h`. The `hcbf-diagnostics` branch updates the FSMP implementation and public API together.

## ABI rule (since diag16)

Virtual functions added to `hdt::PluginInterface` after API 2.0 must not be overloads of `addListener` /
`removeListener`. MSVC groups overloaded virtual functions of one name in the vtable, so the overload count in the
plugin's header decides the slot of each function and has to match the running FSMP exactly. With diag15 the HCBF
header declared four overload pairs while the API 2.1.0 FSMP had three: HCBF's pre-skinning registration landed on
the PostStep dispatcher and the listener crashed on a `PostStepEvent`. The functions are now
`addPreSkinningListener` / `removePreSkinningListener` (2.1) and `addPostSkinningListener` /
`removePostSkinningListener` (2.2), appended after the PreStep/PostStep overload group.
