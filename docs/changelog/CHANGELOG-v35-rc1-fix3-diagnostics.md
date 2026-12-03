# WeightBodyVertexProbe v0.2.16 RC1 Fix3 Diagnostics

## Diagnostic-only changes

- Log each Papyrus `WBVPNative.NotifyBodyUpdated` native entry with a monotonic
  request number and the currently selected Body Geometry pointer.
- Log the beginning and resulting Body/mapping state of each UI-thread Body
  update task, including selected Skin, Body generation, mapping generation,
  and whether the published mapping matches the Body snapshot.
- Log newly observed Body Skin instances and whether they were selected,
  including whether the incoming Geometry is the currently selected Geometry.

## Behavior

- No Body selection, snapshot publication, mapping, interpolation, or FSMP
  callback behavior was changed. These logs are intended to determine whether
  a Skin instance replacement on the same Geometry leaves WBVP tracking the
  previous Skin.
- This package is for diagnostic testing only; it does not claim to fix the
  collision deformation issue.

## Verification

- Source-level patch and ZIP contents checked.
- Windows/MSVC compilation and in-game verification have not been run here.
