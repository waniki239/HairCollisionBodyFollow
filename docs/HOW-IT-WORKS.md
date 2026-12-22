# How HCBF works

1. **Notice a body change.** FSMP's `PreStepEvent` is used only as a heartbeat. At most every 250 ms HCBF compares the
   identity of the player's 3BA mesh data. Nothing is copied while it is unchanged.
2. **Map the collision to the body.** Each collision vertex is tied once to the closest point of the unmorphed 3BA
   body (triangle + barycentric weights + offset). This runs on a worker thread.
3. **Move the vertices.** New position = current body surface point + stored offset. The result is written to the
   player's own mesh. A plain `BSTriShape` can share its vertices with NPCs, so HCBF makes a private copy first.
4. **Ask FSMP to read it.** `DynamicHDT.ResetPhysics(player, false)` rebuilds the player's physics from the mesh and
   keeps the current bone poses.

HCBF never writes to FSMP's internal data and changes no files. On a reset or load, the original mesh data is put back.

## FSMP interface

`include/FSMP/PluginAPI.h` is the unmodified header of official FSMP 4.1.1 (Plugin API 2.0). HCBF calls only
`getVersionInfo` and `addListener(IPreStepListener*)`. Do not add overloads of `addListener` / `removeListener` to this
header: MSVC groups overloaded virtual functions in the vtable, so the slots would no longer match FSMP.

## Verification

With the prototype `v0.3.0-proto5` and the FSMP fork, which can report the vertices FSMP holds, all 860 of 860 vertices
matched the written positions after each of 11 rebuilds. That check needs the fork and lives in the branch `fsmp-fork-4.1.1`.
