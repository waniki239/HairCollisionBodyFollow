> **Release v0.2.17.** End-user install guide: `README-INSTALL.txt`; release notes: `RELEASE-NOTES.md`;
> release steps for the maintainer: `RELEASE-CHECKLIST-JP.md`. The rest of this file is the development history
> (the "Beta" sections describe earlier test builds).

# HairCollisionBodyFollow v0.2.17 Beta 4 (stage3a-diag13, renamed from WeightBodyVertexProbe)

## How HCBF works now (read this first)

- **No MOD cooperation is needed.** HCBF detects Body changes by itself. The weight-change MOD does not have to call
  anything. The initial Body is confirmed as soon as its unmorphed rest shape (read from the worn armor NIFs) is
  validated (`[BodyChange] ConfirmWithoutNotify=1`, default).
- **Detection is event-driven.** FSMP's `PreSkinningEvent` queues a throttled UI-task check (250 ms after the initial
  confirmation, 1 s before it). The check compares the selected Geometry's Skin / NiSkinPartition pointers; a change
  triggers re-inspection and a new snapshot/mapping. There is no polling thread or timer of HCBF's own.
- **Writeback** is `current Body surface point + stored offset`, written on each FSMP event. While FSMP still holds
  the previously written values, the full write is skipped (sample-vertex check, full write at least once a second;
  `[Mapping] SkipUnchangedWriteback=1`, default). Measured here: about 0.2-0.4 ms per second in total.
- `HCBFNative.NotifyBodyUpdated()` still exists as an **optional** Papyrus native for compatibility. Calling it just
  asks for an immediate refresh; nothing requires it. The Papyrus bridge files (`.pex`/`.psc`) are still shipped.
- Not verified yet: Body changes made through RaceMenu or OBody (they may rewrite buffers in place without a pointer
  change). `[BodyChange] ProbeIntervalMs` (diagnostics only, log-only) helps to check this.
- Sections below that talk about "the first `NotifyBodyUpdated()` confirms the Body" describe the older behavior and are
  kept as history; the list above is current.

## Release/version alignment

- Full HCBF package version: `v0.2.17` (`version.txt`; the log line `[HCBF] build tag:` is generated from the same file).
- CMake and vcpkg use numeric version `0.2.17` (the same as the package version).
- Final-collision diagnostics (introduced in Beta 2) require FSMP Plugin API `2.2.x`. The FSMP project itself stays at upstream version `4.1.1`.
- API `2.1.x` continues to support the existing HCBF deformation path, but not final-collision CSV diagnostics.

HCBF updates player-owned FSMP hair collision vertices from the **current live 3BA Body surface positions**. Each collision vertex keeps its mapped offset from the Body surface; the writeback is `current Body surface point + stored offset`.
The deformation source is restricted to the exact Geometry name `3BA`.
RaceMenu aliases such as `Body [Ovl0]` and `Body [SOvl0]` are ignored as
deformation sources, even if they appear earlier in the player scene tree.
The supported target set is an explicit nine-name allowlist: `_HP2colWigFull`,
`_HP2colWigMid`, `_HP2colWigMini`, `_HP2BcolWigFull`, `_HP2BcolWigMid`,
`_HP2BcolWigMini`, `_BDO_colHFullBDO`, `_BDO_colHMidBDO`, and
`_BDO_colHMiniBDO`. All enabled targets use the same ColWigMid-derived
writeback pipeline. BDO Full, Mid, and Mini are all writeback-enabled through
the same exact-name target registry and shared deformation path.
Fix17 replaces the baseline-plus-displacement writeback with current-Body-position writeback. It also removes the fixed `femalebody_0.nif` reference probe and replaces whole-mesh baseline projection across Geometry changes with per-FSMP-vertex surface-anchor remapping.

## Runtime requirements

- Skyrim Special Edition / Anniversary Edition with SKSE.
- The matching HCBF-enabled FSMP fork: `waniki239/hdtSMP64-HCBF`, branch
  `hcbf-integration` (Plugin API 2.1.0).
- FSMP Plugin API major version 2, minor 1 or later, for deformation; API 2.2.x is required for Beta 2 final collision-geometry diagnostics.
- The target FSMP body must be player-owned and its name must exactly match one
  of the nine allowlisted names above. Substring matches are not accepted.
  BDO Full/Mid/Mini are all writeback-enabled when using the required HCBF FSMP fork.
  Only one matching FSMP body can have an independent active mapping at a time.
- `_BDO_colHeadBDOH` and other BDO physics bodies are not deformation targets.
- No MOD notification is required. With the default `ConfirmWithoutNotify=1` the first discovered 3BA Geometry is
  confirmed from its validated rest baseline. If no rest baseline can be validated, the live Body is confirmed after
  its vertices stayed unchanged for 3 s. `ConfirmWithoutNotify=0` restores the legacy behavior (wait for
  `HCBFNative.NotifyBodyUpdated()` from a MOD).

Official FSMP or an older Plugin API does not provide the required pre-skinning
position access; collision deformation is therefore not enabled in that setup.

## Runtime behavior

1. Only the exact player Geometry name `3BA` is tracked as the deformation source.
   `Body [Ovl0]` and `Body [SOvl0]` are not fallback sources.
2. The currently active player `3BA` Geometry is the deformation source regardless
   of slot32 equipment state. HCBF does not prefer a naked-body mesh over an
   equipped-body mesh.
3. The first discovered 3BA Geometry is provisional. By default it is confirmed as soon as its unmorphed rest shape
   from the worn armor NIFs is validated (fallback: live vertices unchanged for 3 s; legacy
   `ConfirmWithoutNotify=0`: the first `HCBFNative.NotifyBodyUpdated()`). No FSMP mapping is published before that
   confirmation. This prevents a transient early Geometry from becoming the
   permanent initial reference. If the candidate detaches before confirmation,
   HCBF discards it and waits for a replacement live 3BA candidate.
4. The first confirmed live Body baseline is used only to establish the initial
   Body-to-FSMP surface correspondence. Later writeback uses the latest absolute
   live Body vertex positions, not a separately accumulated growth amount.
5. If the selected Geometry detaches, its Skin is replaced, or its topology changes,
   HCBF keeps the last FSMP surface anchors and per-vertex offsets. It remaps those
   anchors onto the replacement Geometry's current live surface and preserves the
   offsets. It never projects the entire old Body baseline mesh onto a new topology.
6. FSMP events request a throttled lifecycle check (at most once per 250 ms after initial confirmation, once per
   second before it).
   After initial confirmation, HCBF checks whether the selected Geometry remains
   attached and whether its Skin/partition identity changed. The common unchanged
   case does not copy Body vertices or inspect every skinned mesh. A full player-tree
   scan is reserved for initial discovery and selected-Geometry detach/recovery.
   The check runs on the UI task; there is no permanently polling worker. An optional
   `HCBFNative.NotifyBodyUpdated()` call also refreshes the confirmed Body promptly.
7. FSMP baseline capture is retained across Body-only replacement so the hair body
   can be remapped to the newly selected Body. Stale mapping workers are rejected by
   Body-generation validation.
8. FSMP's `PreSkinningEvent` supplies the compacted target collision body's
   skin-position baseline. Capture and mapping work are deferred out of the
   physics callback.
9. A background worker maps each FSMP vertex to the nearest Body triangle and
   stores barycentric weights plus its offset from the Body surface. On a Body
   Geometry generation change, the old surface anchor is remapped onto the new
   current Body surface while the offset is preserved.
10. Immediately before FSMP's normal skinning pass, the callback writes the
    barycentrically interpolated **current Body surface position + stored offset**.
    The callback does not accumulate deltas or depend on a transferred Body baseline.

The physics callback is deliberately kept short: it reads immutable snapshots,
performs bounded position access, and does not allocate, log, block, or call
main-thread game APIs. Snapshot publication and reclamation happen outside it.

## Fix17 current-position writeback

The initial mapping uses the first confirmed live Body baseline only to find
each FSMP collision vertex's nearest Body surface point and calculate its
constant offset. During normal updates, the callback interpolates the latest
absolute Body positions using the stored triangle and barycentric weights, then
writes `current Body surface point + offset`. The offset is not a growth value
and is not accumulated.

When equipment changes the selected `3BA` Geometry or changes its topology,
the old Body baseline is not projected wholesale onto the new mesh. Instead,
HCBF takes each previously mapped Body surface anchor, finds its closest point
on the new Geometry's current live surface, and keeps the corresponding FSMP
offset. The next callback therefore uses the new Geometry's current absolute
positions directly. If no compatible previous mapping exists, HCBF falls back
to building an initial mapping against the newly selected Geometry's first-seen
baseline.

This remap is experimental and must be evaluated in game across equipped →
naked → equipped transitions and repeated body-weight changes. Mapping anchor
distance, stored offset statistics, Body deformation diagnostics, and the
FSMP setter/getter check are separate measurements; none alone proves final
Bullet collision accuracy.

## Topology interpretation

For the tested `_HP2colWigMid` mesh, runtime CSV evidence established that
`NiSkinPartition::triList` entries are shape-wide vertex indices. The v0.2.16
implementation validates each index against `NiSkinPartition::vertexCount`,
checks that the index belongs to the current partition's `vertexMap`, and copies
the shape-wide index directly. It does not apply `vertexMap` a second time.

The supplied in-game test showed all 1,702 triangles accepted across three
partitions, with no invalid triangle indices. This topology-copy behavior is
retained in Fix17; broader mesh compatibility remains a test target.

## Configuration and diagnostics

The plugin creates `Data/SKSE/Plugins/HairCollisionBodyFollow.ini` if it does not
exist. The source package ships with:

```ini
[Diagnostics]
Enabled=0

[Mapping]
RebuildOnWiderRestBody=1
SkipUnchangedWriteback=1

[BodyChange]
ProbeIntervalMs=1000
ConfirmWithoutNotify=1
```

Unknown keys are reported once in the log as `config: unknown key ... ignored`. The former test switches
`ApplyProbeChanges` and `IgnoreNotify` were removed; delete them from an old INI to silence that warning.

With `Enabled=0`, detailed vertex, topology, partition, and FSMP mapping CSVs
are not exported. The default is `Enabled=0`; set `Enabled=1` and restart the game to collect diagnostics.
Operational logs and important warnings remain available with diagnostics disabled.
For a normal distribution install ZIP, run `package.bat /release`; it writes an
install INI with `Enabled=0`. The default `package.bat` keeps diagnostics enabled
for development testing. Set `Enabled=1` and restart the game to collect diagnostic
CSVs, including:

- `HCBF_<shape>_triangles_raw.csv`
- `HCBF_<shape>_triangles.csv`
- `HCBF_<shape>_partition_vertices.csv`
- `HCBF_FSMP_mapping_<bodyName>_session<PID>_<tick>_body<bodyId>_capture<key>_epoch<epoch>_g<generation>_r<revision>_n<sequence>.csv`

When a previously mapped FSMP body temporarily cannot use its mapping because
its Body snapshot, tracking epoch, owner, or Body generation no longer matches,
`[HCBF][FSMP-GAP]` compares the raw pre-skinning positions with that mapping's
original FSMP baseline once. This is diagnostic only. It can identify possible
retained writeback positions when the prior mapping is still available; after a
full reset or when no prior mapping exists, there is no retained baseline to compare.

## BDO mapping-analysis build

For safe BDO compatibility testing, configure with `-DHCBF_ANALYSIS_ONLY=ON`.
This mode inventories player-owned FSMP bodies, captures the supported hair
collision body's pre-skinning positions, and builds/exports the same nearest-Body
triangle mapping used by the normal build. It deliberately never calls
`setSkinPosition`, so it cannot deform FSMP collision vertices. Set diagnostics
`Enabled=1` to export the mapping CSV. With `HCBF_ANALYSIS_ONLY=OFF`, the normal writeback path uses the same code
path for all nine enabled targets: the six HP2/HP2B names and BDO
`_BDO_colHFullBDO`, `_BDO_colHMidBDO`, and `_BDO_colHMiniBDO`.

## Shared exact-name target registry

The ColWigMid-derived processing path is selected through one exact-name
registry. It contains only the nine names listed above; names that merely
contain `colWigMid` or `BDO` are rejected. The registry separately records
whether writeback is enabled, so new target types can first be mapped and
validated without changing the deformation algorithm.

All nine exact-name targets use the same normal writeback path, including
`_BDO_colHFullBDO`, `_BDO_colHMidBDO`, and `_BDO_colHMiniBDO`. The BDO Mid/Mini
entries were promoted from analysis-only to writeback-enabled; no separate
mapping or deformation algorithm was introduced.

Fix17 imports the already-installed shared CommonLibSSE-NG package from the
parent directory (`..\CommonLibSSE-NG-install`). It does not FetchContent or
rebuild CommonLib. The build script explicitly sets `HCBF_ANALYSIS_ONLY=OFF`
so the normal FSMP writeback path is compiled.

Configure a normal writeback build with:

```powershell
cmake -S . -B build -DHCBF_ANALYSIS_ONLY=OFF -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
```

The analysis-only build remains separate and never calls `setSkinPosition`.

## Packaging

Run `package.bat` from the project directory after a successful Release build.
Use `package.bat /release` for an install ZIP with diagnostics disabled by default;
plain `package.bat` retains the development diagnostic INI. It reads the single-line
`version.txt` and creates
`HairCollisionBodyFollow-<version>.zip`. Missing, empty, multi-line, or unsafe
version values are rejected. `package.bat`, `read-version.ps1`, and `version.txt`
are source-package files; only the runtime MOD files are placed in the install ZIP.
It packages `build\Release\HairCollisionBodyFollow.dll` (with a single-config
fallback to `build\HairCollisionBodyFollow.dll`), includes
`HairCollisionBodyFollow.ini` when present, and requires both
`scripts\HCBFNative.pex` and `scripts\source\HCBFNative.psc`. The compiled
PEX is placed in `Data\Scripts`, and the Papyrus source is placed in
`Data\Scripts\Source`. Packaging stops with an error if either Papyrus file
is missing. The unrelated `VanillaWeightSMPTest.psc` is not part of this source
package or runtime package. The Papyrus PEX and PSC are both required and validated before packaging.

### RC1 Fix10 — cross-topology 3BA baseline recovery

A complete 3BA Geometry rebuild can change both vertex count and triangle
connectivity. When that happens after a selected 3BA detach, exact topology
matching is not sufficient to carry the old rest state forward. Fix10 retains
the detached CPU-side baseline surface and projects the rebuilt 3BA vertices
onto it using a triangle BVH. Those projected points form the rebuilt mesh's
baseline, while the difference between the rebuilt current vertices and the
projected points becomes its displacement field. The rebuilt mesh's own
triangles are retained and FSMP mappings are rebuilt for its new generation.

This transfer is accepted only when all projection results are finite and the
mean, median, p95, and maximum projection distances are within conservative
limits. A rejected transfer falls back to a fresh baseline rather than applying
an unreliable displacement field. The projection is performed from copied CPU
arrays; detached game objects are never dereferenced. This path requires
in-game verification because successful mapping/writeback does not by itself
prove the final Bullet collision vertices changed.

### RC1 Fix13 — provisional initial Body baseline confirmation (historical; superseded by notify-free confirmation)

The first 3BA Geometry discovered from FSMP startup events is now treated as a
provisional candidate. It is tracked for detach/replacement, but its Body snapshot
is not published and FSMP-to-Body mapping is not started until the first
`HCBFNative.NotifyBodyUpdated()` arrives. On that UI task, HCBF samples the
currently selected live Geometry and uses its current vertices as the formal
initial baseline. If the candidate detached before the notification, the current
live 3BA candidate is rediscovered first. The post-confirmation deformation and
writeback algorithms are unchanged.

This deliberately means that initial hair writeback remains inactive until the
first body-update notification. The morph/body MOD must issue that notification
after its initial body visual setup, after subsequent morph updates, and again
following each load/new-game reset once the new Body visuals are ready.

## RC1 verification checklist (historical)

- [ ] Build with Windows/MSVC in Release configuration.
- [ ] Confirm FSMP API 2.2.0 startup handshake for final collision-geometry diagnostics (API 2.1 remains sufficient for deformation only).
- [ ] Confirm first baseline capture and mapping creation.
- [ ] Change body weight several times, including a full 3BA Geometry rebuild, and confirm hair/collision follows.
- [ ] Test equipped → naked → equipped Geometry transitions, then repeat weight changes in both states.
- [ ] Confirm no deformation accumulation or stale offset after repeated changes.
- [ ] Test a longer play session and review warnings/errors.

## RC1 follow-up hardening

- Selected Body geometry is retained with an owning `NiPointer` and checked
  against the player's current 3D before reuse.
- Save-load/new-game resets invalidate the FSMP baseline, pending capture, and
  mapping snapshots through a tracking epoch. A Body-only detach preserves the
  last mapping anchors/offsets for remapping onto the replacement Geometry.
- Mapping workers verify that epoch while publishing, so an old worker cannot
  publish a mapping after a reset.
- Mapping worker exceptions and thread-creation failures are caught; the
  in-progress flag is released on every worker exit path.
- Skin partition access uses an RAII critical-section guard.
- Initial player-tree scan retries are rate-limited to once per second.
- Routine INFO logging is not flushed on every message; WARN and ERROR remain
  promptly flushed.

The shape-wide topology interpretation, nearest-triangle mapping algorithm,
barycentric interpolation, and Papyrus native API remain unchanged. The writeback
formula is changed in Fix17 to use current absolute Body positions plus retained
FSMP offsets. (Historical note: detailed diagnostic exports were enabled by default
in the supplied INI at that time; the default is now `Enabled=0`.)

Historical implementation notes are retained in `docs/changelog/CHANGELOG-v16.md` through
`docs/changelog/CHANGELOG-v34-rc1-fix2.md`.

## Current multi-target limitation

The current capture and mapping publication state is single-slot rather than
maintaining independent snapshots per FSMP body. The shared path therefore
supports either target as the active mapped body, but simultaneous independent
writeback for multiple matching bodies is not yet implemented. Do not interpret
the shared target predicate as multi-body concurrency support.

## HP2B Mini FSMP event diagnostics

The HP2B Mini investigation build records relevant FSMP pre-skinning events when
`[Diagnostics] Enabled=1`. The callback stores only bounded, fixed-size records;
log formatting and flushing are deferred to the normal SKSE task. The diagnostic
records include body ID/name, owner FormID, vertex count, bounding-sphere flag,
exact-target/writeback eligibility, availability of the position callbacks,
event count, and the last processing stage.

Look for `[HCBF][FSMP-EVENT]` entries in the plugin log. In particular:

- `owner-form-mismatch` means FSMP reported a body whose owner did not match the
  player FormID known to HCBF.
- `name-not-in-exact-target-list` means the event reached the player-owner gate
  but its body name did not exactly match one of the nine configured names.
- `writeback-disabled-for-target` means the name is recognized, but writeback is
  intentionally disabled for that target. No currently allowlisted target is
  configured this way in the BDO Mid/Mini-enabled build.
- `missing-position-callback` means the target was recognized but the required
  FSMP position callback(s) were unavailable.
- `passed-target-gate`, `baseline-captured`, and `mapped-writeback` show progress
  through the capture/mapping/writeback path.
- If no event record appears for `_HP2BcolWigMini` while other player-owned FSMP
  bodies are recorded, HCBF did not observe a matching pre-skinning event during
  that session; it does not by itself prove why FSMP did not emit one.

Build this diagnostic package with `HCBF_ANALYSIS_ONLY=OFF` and `Release`. The
existing deformation, mapping, target eligibility, and writeback algorithms are
not changed by this diagnostic instrumentation.


## Full FSMP event inventory diagnostic build (v45)

This diagnostic variant records all FSMP pre-skinning events without filtering by body name or owner FormID. It is intended for short, controlled captures when investigating a body that appears in the scene graph but is absent from the filtered event list. The event callback still performs only bounded fixed-size recording; logging is deferred. No target eligibility, mapping, or writeback behavior is changed.

### RC1 Fix6 — temporary Body detach recovery

Historical behavior: earlier builds retained a detached Body baseline when a Geometry/Skin was replaced. This was superseded by Fix12, which treats every selected live Body Geometry/Skin replacement as a new baseline and never transfers old Body displacement across equipment-driven mesh changes.


### RC1 Fix7 — Geometry identity and shared Skin handling (historical)

Tracked scene shapes are keyed by `BSGeometry*`, not `NiSkinInstance*`, because distinct Geometry objects can temporarily share one Skin instance. Fix12 retains this identity model but supersedes the earlier baseline-preservation behavior: any selected live Body Skin replacement now establishes a fresh baseline and invalidates the old mapping.


### RC1 Fix9 — strict 3BA source selection

diag12 showed that the initial player-tree scan still selected `Body [Ovl0]`
as the preferred source before it encountered the separate `3BA` Geometry.
The previous preferred-source predicate explicitly recognized `Body [*Ovl0*]`,
so the Fix8 detach-recovery grace period could not correct the initial choice.

Fix9 restricts both Body recognition and preferred-source selection to the exact
Geometry name `3BA`. `Body [Ovl0]` and `Body [SOvl0]` are ignored as deformation
sources and are logged as rejected aliases when diagnostics are enabled. The
FSMP capture, nearest-triangle mapping, displacement interpolation, and
writeback implementation are otherwise unchanged.

## Source layout (refactor-only baseline)

The source is partitioned into focused implementation units under `src/detail/`.
These `.inl` files are intentionally included by `src/main.cpp` inside the
plugin's existing private namespace. This first structural pass preserves the
single-translation-unit model and all existing symbol visibility, global state,
thread ownership, and initialization order; it does not change runtime behavior.

- `fsmp_runtime.inl`: FSMP event diagnostics, listener, capture and integration work.
- `diagnostics.inl`: diagnostic CSV export helpers.
- `body_tracking.inl`: Geometry/Skin tracking, Body selection and live-mesh baseline replacement.
- `body_scan.inl`: player scene-tree traversal and mesh discovery.
- `body_lifecycle.inl`: throttled scan scheduling, reset, attachment checks, update tasks and Papyrus notification.

Keeping these partitions in one translation unit is deliberate for this pass:
several routines share private state and have ordering-sensitive dependencies.
A later pass can introduce explicit state/context interfaces and separate
translation units after behavior-preserving boundaries are verified.

### RC1 Fix12 — live Body Geometry lifecycle

HCBF now uses whichever exact `3BA` Geometry is currently active, whether slot32 is equipped or not. A selected Geometry detach, Skin replacement, or topology/vertex-layout rebuild invalidates the old Body snapshot and FSMP spatial mapping. The replacement mesh's current vertices become a fresh baseline; no cross-topology projection or old Body displacement is carried across the transition. Throttled FSMP events request a UI-task scene-tree refresh (maximum one scan per second), allowing equipment-driven replacements to be noticed without a persistent polling worker. The FSMP hair baseline capture is retained across Body-only replacement and remapped to the new Body generation.


### RC1 Fix15 — deferred mapping with preserved Body rest surface

Fix15 retains Fix13's rule that the initial Body snapshot and FSMP mapping remain unpublished until the morph owner calls `HCBFNative.NotifyBodyUpdated()` after initial body setup. Unlike Fix13, that notification confirms readiness without rebasing the Body to its already-morphed current vertices. The first-seen rest surface is retained, and when the selected Geometry is replaced, the baseline is restored by exact topology match or transferred to the new topology by bounded nearest-surface projection. The projection result is diagnostic and can be rejected; inspect the `Body baseline transfer` log before interpreting the resulting tracking metrics.

Evaluate Fix15 against two independent acceptance criteria: (1) initial FSMP mapping distance statistics and (2) post-morph Body displacement / FSMP writeback behavior. Mapping distance alone is not a measure of final hair or Bullet collision accuracy.


## Fix16 reference-NIF probe (historical; removed in Fix17)

Fix16 tested loading `femalebody_0.nif` through `BSModelDB`, but the in-game
log showed that the loaded model contained no `BSTriShape`. The reference mesh
was diagnostic-only and never drove production tracking. Fix17 removes this
path: the live in-game 3BA Geometry is the only Body source.

## Fix17 build mode

The default build has FSMP writeback enabled (`HCBF_ANALYSIS_ONLY=OFF`). To
build a non-writing mapping diagnostic variant manually, configure with
`-DHCBF_ANALYSIS_ONLY=ON`. The supplied `BUILD-HCBF.bat` always explicitly
selects the writeback-enabled mode.

### Fix11 Win32 header order

The direct `Windows.h` include is intentionally placed after CommonLib/SKSE/RE headers. `NOMINMAX` prevents only the `min`/`max` macros; it does not prevent `MAX_PATH` and `MEM_RELEASE`, which collide with namespaced `REX::W32` declarations if Windows.h is included first.

## Beta 2 final collision-geometry diagnostics

Beta 2 adds a read-only FSMP post-skinning event. It captures the final skinned collision vertices and the active point/triangle collider primitives with their effective margins and AABBs. The event is placed after FSMP updates the collision geometry for a broadphase-selected candidate body pair and immediately before its BVH/narrowphase checks. If the target body is not selected for a collision pair in that frame, no event is emitted because its exact shape is not consumed by narrowphase.

To enable this diagnostic path, build and install FSMP from the `hcbf-diagnostics` branch of `waniki239/hdtSMP64-HCBF` (Plugin API 2.2.0). With the product branch `hcbf-integration` (API 2.1.0), HCBF retains its full deformation behavior, but final collision-geometry CSVs are not available.

When the target body is processed as a collision candidate, the plugin exports vertex, point-collider, and triangle-collider CSVs to the SKSE log directory when its mapping first becomes available and when its Body generation/revision changes. For a triangle body, companion point-collider data is included only when FSMP updated that companion shape for the current candidate pairs. Contact points, contact depths, manifolds, and other C-stage contact-result diagnostics are intentionally not implemented.


## Beta 3 diagnostic snapshot identity

Beta 3 adds generation/revision-scoped exports for the exact Body arrays used by `PublishBodySnapshot()`. For every published diagnostic snapshot, HCBF writes separate `baseline` and `current` CSV files. Both files carry the same generation, revision, Geometry, Skin, and NiSkinPartition identities, plus the shape-wide vertex index and XYZ coordinates. The filenames also include a process-session token and all object identities, preventing exports from different updates, Geometry replacements, or game launches from silently overwriting each other.

The `Body deformation metrics` log now includes the same generation/revision and Geometry/Skin/partition identities. This makes it possible to pair a metrics line with the exact baseline/current CSV pair that produced it. These exports are diagnostic-only and occur only when `[Diagnostics] Enabled=1`.

No Body selection, baseline policy, mapping, remapping, writeback, FSMP callback, or physics behavior is changed. The new CSVs are snapshots of the exact `ShapeState::baselineVertices` and `ShapeState::vertices` arrays copied into the published snapshot; they are not reconstructed from partition-local diagnostic exports.


## Beta 4 diagnostic mapping history

Beta 4 retains each successfully built FSMP-to-Body mapping CSV instead of overwriting one file per FSMP body ID. The filename and every CSV row include the shared process-session token (also used by BodySnapshot CSVs), FSMP body ID, capture key, tracking epoch, Body generation, Body snapshot revision, and export sequence. This lets each mapping be paired with the exact Body baseline/current snapshot for that generation/revision and prevents repeated builds of the same identity from truncating earlier evidence. The mapping CSV remains diagnostic-only; mapping selection, triangle/barycentric calculations, offsets, writeback, callbacks, and physics behavior are unchanged.
