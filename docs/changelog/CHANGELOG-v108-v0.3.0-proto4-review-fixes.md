# v108 (v0.3.0-proto4-review-fixes)
- FSMP detection now fails safe: the pre-skinning path is used only when the DLL is proven to be a build of the
  hdtSMP64-HCBF repository. Any other or unknown build uses rebuild mode. (Before, unknown builds counted as the fork.)
  The GitHub release of the fork is recognized. A fork DLL built in a folder with another name falls back to rebuild mode.
- Vertex data is read, written and restored under one common lock (BSDynamicTriShape lock or skin lock).
- If DynamicHDT.ResetPhysics cannot be called, the request is retried instead of being lost.
- Correction to v107: proto2 was confirmed with the HCBF fork and ForceRebuildMode=1 only. Official FSMP is untested.
