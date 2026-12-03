# WBVP v0.2.6 — RaceMenu MorphShapeCallback diagnostics

## Changed

- Fixed the initial v22 source omission: implemented `TryRegisterRaceMenuMorphCallback`, the SKEE interface-exchange request, and the RaceMenu morph callback body.

- Added a minimal ABI declaration for RaceMenu/SKEE `IBodyMorphInterface` and interface exchange.
- Attempts interface exchange with the `skee` plugin at SKSE PostPostLoad and DataLoaded until the BodyMorph interface is available.
- Registers `AddMorphShapeCallback` only when `IBodyMorphInterface::GetVersion() >= 5`.
- Callback filters to the player and counts total, Body-like, and preferred `Body [*Ovl0]` geometry callbacks. It only sets an atomic notification; it does not read vertices or call FSMP.
- A Body callback requests the existing UI-thread Body scan. The 500 ms full-tree fallback remains unchanged and authoritative.
- Removes the v21 `BSTriShape_ApplyBodyMorphSkinned` SafetyHook dependency; RaceMenu callback diagnostics replace that experimental hook, reducing runtime DLL dependencies.

## Important timing note

RaceMenu documents this callback as occurring after it alters the geometry vertex buffer, but before copying to other SkinPartitions and before GPU upload. WBVP therefore only uses it as a notification and samples the scene graph later on its existing UI task.

## Verification status

- Source changes and ABI declaration were checked against the public `expired6978/SKSE64Plugins` interface declaration.
- Windows/MSVC compilation and in-game validation are still required.
- Do not disable the fallback based on callback counts alone. Confirm that Body changes are detected and FSMP deformation remains correct first.


## v22.2 diagnostic refinement

- Count all MorphShapeCallback invocations before player/geometry filtering.
- Count callbacks received for non-player references separately.
- Keep the existing player, Body, and primary Body counters.
- This distinguishes a callback that never fires from callbacks that fire only for other references; no sampling or deformation behavior changed.
