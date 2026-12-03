# v0.2.16 RC1 Fix6 — detached Body baseline recovery

- Retain an immutable CPU-side recovery candidate when the selected Body Geometry is temporarily detached from the player's 3D during an equipment/appearance rebuild.
- The candidate contains only the Geometry address as an identity token, the selected shape name, copied baseline vertices, copied triangle topology, and the previous Body generation. It does not retain or dereference detached Geometry/Skin objects.
- When the same Geometry identity reappears with the same shape name, vertex count, and exact triangle topology, restore the previous baseline and Body generation. This covers both direct re-acquisition after a full tracking reset and preferred-Body promotion after a tree-scan fallback.
- If the same Geometry identity reappears with incompatible shape/topology, reject the candidate and retain the safe fresh-baseline behavior. A different Geometry identity does not consume the candidate, allowing a temporary fallback Body to be selected first.
- Save/new-game resets clear the candidate; only a selected-Body detach reset preserves it.
- Existing FSMP capture/mapping is still invalidated on detach and rebuilt after the Body is reacquired. This change preserves the Body baseline; it does not attempt to preserve stale FSMP body IDs or mappings.

## Validation

- Source-level control-flow review completed for `RunBodyUpdateTask` detach reset, `ScanPlayerMeshes` detach removal, new-Skin discovery, and preferred-upgrade paths.
- Runtime validation is required to confirm the `restored detached Body baseline` log appears during the equipment-change reproduction and that the Body displacement/mapping remains continuous.
- Windows/MSVC compilation and in-game validation were not available in this environment.
