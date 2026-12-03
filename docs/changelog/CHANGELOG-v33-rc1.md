# WeightBodyVertexProbe v0.2.16 RC1

## Purpose

Prepare the in-game-tested v0.2.16 implementation as a release candidate without
changing its runtime behavior.

## Cleanup

- Removed a duplicate unreachable `return` statement in `IsWatchedShape`.
- Corrected stale topology-diagnostic comments to describe the current
  shape-wide `triList` interpretation.
- Replaced outdated README and integration notes that still described periodic
  Body polling with the current Papyrus-notification / event-driven workflow.
- Set the packaged diagnostic INI to `Enabled=0`; detailed CSV exports remain
  available by opting in and restarting the game.
- Included the user-provided `package.bat` at the project root of the source ZIP.

## Runtime behavior

No changes to FSMP callback behavior, event scheduling, Papyrus notification,
Body baseline capture, shape-wide triangle interpretation, vertex mapping,
barycentric interpolation, or deformation output.

## Verification

- Source review and archive-content checks: completed.
- Windows/MSVC compilation: not run in this environment.
- RC1 in-game regression test: not run as part of this cleanup.


## RC1 follow-up fix

- Reset the FSMP capture-ready threadpool bridge's coalescing flag before
  queueing the SKSE integration task. This prevents a capture-ready notification
  arriving after a fast task's final ready-state check from being suppressed by
  a bridge flag that has not yet been released. The SKSE task queue retains its
  own coalescing flag and post-run capture-state check.
- This changes only the ordering in the deferred notification bridge; FSMP
  callback work, capture data, mapping, and deformation calculations are unchanged.
