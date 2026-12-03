# WeightBodyVertexProbe v0.2.16 RC1 Fix4

## Selected Body Skin replacement

- When a new `NiSkinInstance` is observed on the already-selected Body Geometry,
  promote the new Skin instance to the active Body source even when its shape
  name has the same preferred priority as the previous source.
- If the old and new Skin states have the same vertex count and identical
  triangles, carry forward the previous Body baseline and generation. This keeps
  existing deformation deltas and the FSMP barycentric mapping valid across a
  Skin-instance-only replacement.
- If the topology is incompatible or the previous selected state is unavailable,
  invalidate the published Body snapshot and FSMP mapping before publishing the
  replacement Body baseline, forcing mapping reconstruction.
- The selected Geometry pointer is retained/refreshed through the existing
  `SetSelectedBodyGeometry` path.

## Scope

- No changes to FSMP callback interpolation, the Papyrus API, event-driven
  notification model, topology interpretation, or vertex mapping algorithm.
- The change is limited to selecting a replacement Skin instance on the same
  already-selected Body Geometry and preserving compatible baseline state.

## Verification

- Source-level inspection and ZIP integrity checks: completed.
- Windows/MSVC compilation and in-game verification: not performed here;
  please build and test in the game environment.
