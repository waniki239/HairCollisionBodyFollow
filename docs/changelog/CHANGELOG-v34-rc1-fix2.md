# WeightBodyVertexProbe v0.2.16 RC1 Fix2

## Lifetime and reset safety

- Added a Body-tracking epoch sampled at FSMP callback entry. Captures that
  overlap a save-load/new-game or detached-geometry reset are discarded, and
  pre-skinning events from an obsolete epoch do not apply a published mapping.
- Reset now clears the FSMP baseline, invalidates a ready capture, clears the
  last capture-attempt key and initial-scan retry timestamp, and invalidates the
  published Body/mapping snapshots.
- Mapping workers carry the epoch they started with. A lifecycle mutex
  serializes their final publication against reset, preventing an old worker
  from publishing a stale mapping after a reset.
- Protected the shared FSMP baseline pointer with a mutex because integration
  and UI reset tasks may execute on different task queues.

## Adopted review improvements

- Retain the selected Body geometry with an owning `NiPointer` and verify it
  remains attached to the player's current 3D on event-driven Body refreshes.
- Use `std::size_t` when walking the node's child array.
- Wrap `NiSkinInstance::lock` in an RAII guard.
- Catch exceptions in the mapping worker and handle thread-creation failure;
  always release the mapping-build in-progress flag.
- Avoid re-queueing integration tasks in a tight loop while a mapping worker is
  still running. The worker or the post-task race check schedules the follow-up
  once the in-progress flag is clear.
- Rate-limit initial player-tree scan retries to one per second.
- Suppress repeated topology-accepted INFO messages unless diagnostics are on
  or the accepted triangle count changes.
- Extend `package.bat` to include `scripts\WBVPNative.pex` when present.

## Intentionally not adopted

- INFO-level log flushing was not enabled. WARN and ERROR remain promptly
  flushed to avoid unnecessary routine disk I/O.
- The FSMP callback's deformation formula, event-driven update path, Papyrus
  native API, shape-wide topology interpretation, vertex mapping algorithm,
  and barycentric interpolation were not changed.

## Verification

- Source-level review and ZIP integrity checks: completed.
- Windows/MSVC compilation: not run in this environment.
- In-game regression test of save/load and 3D rebuild behavior: pending.


## Packaging follow-up

- Added the supplied compiled `WBVPNative.pex` to `scripts/`.
- Moved `WBVPNative.psc` to `scripts/source/`.
- Updated `package.bat` to require and package both Papyrus files: the PEX to
  `Scripts/` and the PSC source to `Scripts/Source/`.
- Removed `VanillaWeightSMPTest.psc` from the source package; it is not included
  in the generated runtime package.
