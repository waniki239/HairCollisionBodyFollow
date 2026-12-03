# HCBF / FSMP runtime integration

## Compatibility

- Required FSMP fork: `waniki239/hdtSMP64-HCBF`, branch `hcbf-integration` (Plugin API 2.1.0). For diagnostics only: branch `hcbf-diagnostics` (Plugin API 2.2.0).
- Required Plugin API: major version 2, minor 1 or later for deformation. Final collision-geometry diagnostics require API 2.2.x (`hcbf-diagnostics` branch).
- Target FSMP body: one of the exact nine names `_HP2colWigFull`,
  `_HP2colWigMid`, `_HP2colWigMini`, `_HP2BcolWigFull`, `_HP2BcolWigMid`,
  `_HP2BcolWigMini`, `_BDO_colHFullBDO`, `_BDO_colHMidBDO`, or
  `_BDO_colHMiniBDO`, owned by the player FormID. No substring matching.
- No MOD cooperation is required: HCBF detects Body changes itself. `HCBFNative.NotifyBodyUpdated()` is an optional
  Papyrus native kept for compatibility.

Official FSMP or an older Plugin API does not expose the required pre-skinning
position access and cannot run this collision-deformation integration.

## Data flow

1. FSMP's `PreSkinningEvent` requests a throttled (250 ms after confirmation) UI-task check; the optional
   `HCBFNative.NotifyBodyUpdated()` sets an atomic request flag that is coalesced into the same kind of UI task.
2. The UI task compares the selected player Body's Skin/partition pointers, re-inspects the geometry if they changed
   and publishes an immutable deformation snapshot. There is no periodic Body polling loop.
3. FSMP's `PreSkinningEvent` identifies the target body and captures its final
   compacted skin-position baseline. The callback uses a fixed-size capture
   buffer and does not allocate, log, block, or call game-thread APIs.
4. A one-shot worker builds the mapping from each FSMP vertex to the closest
   Body triangle, storing the triangle index, barycentric coordinates, and
   surface distance.
5. Immediately before FSMP's normal bone-skinning pass, the callback writes
   `interpolated current Body surface position + retained collision offset`. It never accumulates
   offsets. Invalid per-vertex results restore that vertex to its captured
   baseline.

The mapping scans the full Body triangle list. This avoids misses from centroid
shortlists around long or narrow triangles. Mapping creation and snapshot
publication/reclamation occur outside the FSMP physics callback. Mapping workers
carry a Body-tracking epoch and publish only if that epoch is still current.

## Body topology

For the tested `_HP2colWigMid` mesh, `NiSkinPartition::triList` entries are
shape-wide indices. HCBF validates them against the shape-wide
`NiSkinPartition::vertexCount` and confirms membership in the current partition's
`vertexMap`. The raw shape-wide indices are then used directly with the Body
vertex arrays; `vertexMap` is not applied a second time.

## Current limitations

- The initial mapping surface is the unmorphed rest shape read from the worn armor NIFs (fallback: the live `3BA`
  vertex state after it stayed unchanged for 3 s).
- Body selection uses the exact Geometry name `3BA`; `Body [Ovl0]` and
  `Body [SOvl0]` are not fallback sources.
- The FSMP target is selected by exact matching against the nine-name hair
  collision-body allowlist and player owner FormID. All six HP2/HP2B names and
  BDO Full/Mid/Mini are writeback-enabled through the same processing path.
- Mapping is nearest-triangle projection. The plugin reports mapping distance
  statistics; it does not clamp far-from-surface vertices.
- HCBF retains one active FSMP baseline/mapping snapshot; simultaneous mappings
  for multiple FSMP bodies are not implemented.
- Save-load/new-game resets invalidate the Body snapshot, FSMP baseline, and
  mapping. A selected-Geometry detach invalidates only the live Body snapshot;
  the last FSMP mapping anchors/offsets are retained so they can be remapped onto
  the replacement Geometry. The next valid Body snapshot triggers that remap.
- The selected Body geometry is held by an owning `NiPointer`; before a Body
  refresh, HCBF verifies that the retained geometry is still in the player's
  current 3D tree. This check runs only on event-driven Body refreshes, not in a
  polling loop or the FSMP physics callback.

## Diagnostics

Set `[Diagnostics] Enabled=1` in
`Data/SKSE/Plugins/HairCollisionBodyFollow.ini` and restart the game to export
vertex, topology, partition, FSMP mapping, and (with FSMP API 2.2) final-collision
geometry CSVs. The default is `Enabled=0`; set it to `1` only when
diagnostic CSV exports are needed. When disabled, HCBF does not register
the FSMP post-skinning diagnostic listener, allowing FSMP to skip the entire
post-skinning notification path when no other plugin subscribes.

## Startup messaging

HCBF registers the default `SKSE` sender for `kPostPostLoad` and the explicit
`hdtsmp64` sender for FSMP's custom `MSG_STARTUP`. Keep both registrations;
the one-argument CommonLib listener overload only listens to the `SKSE` sender.


## Fix17 current-position path

The first FSMP mapping uses the first confirmed live Body baseline to establish each collision vertex's surface anchor and offset. On every pre-skinning event, HCBF interpolates the latest live Body vertex positions on the mapped triangle and writes `current Body surface point + stored FSMP offset`. It does not accumulate deltas. When Body topology/Geometry changes, HCBF remaps the previous surface anchors onto the new current Body surface and preserves the FSMP offsets; it does not transfer the old full Body baseline mesh.

The Fix17 writeback path uses absolute current Body coordinates, not a stored
growth amount: `current Body surface point + stored FSMP collision offset`.
The offset preserves the collision mesh's separation from the Body surface.


## Beta 2 final collision geometry diagnostics

- Requires the matching FSMP fork build with Plugin API 2.2.0 and the companion patch included with the HCBF source package. HCBF registers its post-skinning listener only when `[Diagnostics] Enabled=1`; with diagnostics disabled, HCBF does not subscribe.
- FSMP emits a read-only `PostSkinningEvent` after candidate bodies have updated final `m_vpos` and triangle collider AABBs/tree, and after any companion point-collider shapes required by triangle-vs-triangle pairs have also updated, immediately before BVH/narrowphase processing continues. For bodies using bone-sphere broadphase bounds, the event occurs after the broadphase has selected the body for exact collision processing. A triangle body's companion point colliders are included only when that companion shape was updated for the current candidate pairs.
- HCBF exports three CSVs per captured Body generation/revision: final collision vertices with expected-vs-actual transformed positions and error; point colliders with vertex indices/effective radius/AABB; and triangle colliders with vertex indices/effective margin/penetration/AABB.
- The capture uses fixed buffers in the physics callback; file I/O and statistics run later on the SKSE task thread. FSMP tracks the number of post-skinning listeners atomically and skips candidate-body notification traversal, event construction, and dispatch entirely when the count is zero. Collision processing is unchanged. It captures once for the initial mapping and again when the Body generation or revision changes, but only on frames where the target body is part of a broadphase-selected collision candidate pair.
- This measures the geometry supplied to FSMP's BVH/narrowphase, not contact results. Contact points/depths/manifolds are intentionally not instrumented.
