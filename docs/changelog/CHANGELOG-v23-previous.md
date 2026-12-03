# WBVP v0.2.7 — Papyrus-driven Body update notification

## Changed

- Added the global native Papyrus function `WBVPNative.NotifyBodyUpdated()`.
- The native entrypoint only increments a diagnostic counter and sets an atomic pending flag. It does not access actors, scene graph objects, geometry, FSMP, or the task interface.
- The existing worker transfers the pending request to the existing SKSE UI-task sampling path, where Body geometry is inspected.
- Retained the 500 ms full-tree fallback for Body changes that occur outside the user's Papyrus update flow.
- Removed the RaceMenu `IBodyMorphInterface::AddMorphShapeCallback` registration and callback path; it was not firing in the observed runtime and the inspected public implementation is a no-op.
- Added an updated `VanillaWeightSMPTest-WBVP.psc` that calls `WBVPNative.NotifyBodyUpdated()` once at the end of `ApplyGrowthVisuals()`, after `ApplyPlayerHeight()`.

## Threading

The Papyrus native call is notification-only. The worker thread consumes the atomic flag and requests a scan. All scene graph traversal and Body sampling continue to run inside the existing SKSE UI task. FSMP deformation processing and its callback path are unchanged.

## Papyrus installation

Compile both `scripts/WBVPNative.psc` and `scripts/VanillaWeightSMPTest-WBVP.psc` with the user's Papyrus compiler and install the resulting `.pex` files to `Data/Scripts`. The updated quest script replaces the existing `VanillaWeightSMPTest.pex`; retain the original script filename when compiling/installing if your compiler uses the source filename as the output name.

## Verification status

- Source-level edits and structural checks only.
- Windows/MSVC build and in-game validation are still required.
- Papyrus compilation is not performed in this environment.
