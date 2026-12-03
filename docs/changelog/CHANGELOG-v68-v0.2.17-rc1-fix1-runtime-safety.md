# v0.2.17 RC1 Fix1 — mapping and lifecycle safety

## Scope

Address the two high-priority mapping issues and the load-boundary epoch race identified in the external source review. The one-second full player-tree scan behavior is intentionally unchanged in this fix to keep performance optimization separate from correctness changes.

## Changes

- Mapping publication now requires the same Body generation, owner, and tracking epoch, but no longer requires an identical vertex revision. Vertex revision remains recorded for diagnostics. This prevents continuous morph updates from starving a valid same-topology mapping build.
- Before a selected Body Geometry/Skin/topology is replaced or detached, the retained FSMP anchors are recalculated from the latest old Body positions using each mapping's triangle and barycentric coordinates. The next mapping build may reuse those anchors only when the complete refresh succeeded.
- Body and mapping snapshots now carry the tracking epoch. Mapping construction and FSMP writeback validate that epoch.
- `kPreLoadGame` and `kNewGame` advance the epoch immediately on message receipt; the existing UI-task reset still performs the actual game-object and snapshot cleanup.
- Emit a warning when a mapping must fall back to the initial Body baseline because no reusable previous anchors are available. The mapping algorithm itself is unchanged in that case.
- Update the vcpkg manifest version to 0.2.17 and correct the stale CommonLib setup script reference from Fix12 to Fix17.

## Intentionally deferred

- Reducing the throttled one-second full player-tree scan. This needs a separate detection design and equipment/3D replacement tests.
- Holding prior FSMP output across a Body generation transition. The current generation gate remains; no old-topology writeback is introduced.
- Rotating collision offsets with local surface orientation.

## Verification

- Source-level checks: performed.
- Diagnostic-log review: based on `diag17-2.zip`; no new runtime evidence is available for this source change.
- Windows/MSVC build: not performed in this environment.
- In-game FSMP and Bullet collision behavior: not tested.
