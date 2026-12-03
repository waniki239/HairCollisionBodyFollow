# WBVP v0.2.4 — event-assisted Body vertex monitoring (experimental)

## Changed

- Added a post-call hook for `BSTriShape_ApplyBodyMorphSkinned` using SafetyHook 0.7.0.
- The hook compares both source and target geometry pointers with the currently selected player Body geometry and sets an atomic pending flag only. The actual coordinate comparison filters false-positive notifications.
- Logs the first matched player Body hook event from the worker thread, not from inside the hook.
- Body sampling is requested by the worker and executed through the existing SKSE UI-task scan path; no mesh reads, logging, allocations, or game API calls occur inside the hook.
- Reduced periodic full-tree sampling from every 50 ms scan / 100 ms Body sample to a 500 ms fallback scan.
- Preserved the 50 ms worker cadence for FSMP integration work.
- Preserved partition replacement detection, coordinate comparison, Body snapshot publication, mapping construction, and FSMP deformation writes.
- Hook failure is non-fatal; the 500 ms fallback remains active.

## Limitations

- RaceMenu's public `IBodyMorphInterface::AddMorphShapeCallback` is a no-op in the inspected public source, so WBVP does not rely on it.
- The engine hook covers only `BSTriShape_ApplyBodyMorphSkinned`; RaceMenu's direct SkinPartition morph path and arbitrary third-party vertex writes are covered only by the 500 ms fallback.
- The hook relocation IDs are SE 1.5.97 = 74721 and AE = 76462, matching the inspected CreationEngineRaytracing implementation.

## Verification status

- Source-level edits and diff checks only.
- Windows/MSVC build, hook installation, and in-game behavior are not yet verified.
