# How HCBF works

1. **Notice a body change.** FSMP's `PreStepEvent` is used only as a heartbeat. At most every 250 ms HCBF compares the
   identity of the 3BA mesh data of the player and of each follower, and checks that the collision mesh still holds what HCBF wrote. Nothing is recalculated while both are unchanged.
2. **Map the collision to the body.** Each collision vertex is tied once to the closest point of the unmorphed 3BA
   body (triangle + barycentric weights + offset). This runs on a worker thread.
3. **Move the vertices.** New position = current body surface point + stored offset. The result is written to the
   player's own mesh. A plain `BSTriShape` can share its vertices with NPCs, so HCBF makes a private copy first.
4. **Ask FSMP to read it.** `DynamicHDT.ResetPhysics(actor, false)` rebuilds that character's physics from the mesh and
   keeps the current bone poses. FSMP 4.1.1 may pick the player's first-person skeleton; HCBF notices that nothing was
   rebuilt and runs `smp reset` instead.

## Finding the collision mesh

Hair MODs name this mesh differently, so HCBF looks at the shapes on the player's face node and picks the one that
(1) hangs on body bones (at least 80 %), (2) is a `per-triangle-shape` in the hair's FSMP XML, and (3) lies on the
unmorphed body (at least 90 % of the vertices within 6 units, or 3 with `FitToBody=0`). Each shape is judged once. Measured values:

| Shape | Body bones | Within 3 units | Median distance |
|---|---|---|---|
| `_HP2colWigMid` (Hair Pack 02) | 28 of 29 | 98 % | 0.084 |
| `VirtualHairCollision_2` (KS Hairdos SMP) | 18 of 18 | 100 % | 0.000 |
| `collision body` (Xing) | 47 of 47 | 100 % | 0.051 |
| closest non-match, a hair strand mesh | 0 of 20 | 93 % | 1.151 |

HP2, HP2B, BDO and KS Hairdos SMP names are accepted without the tests.

## Wigs

A wig is equipment, so HCBF also looks at what is worn in the head, hair, long hair, circlet and ears slots, except the armor
addon that is worn on the body. A wig's collision can be a separate armor addon: KS Hairdos SMP uses the shape `VirtualBody`
in slot 41. The same three tests apply; in addition the XML must exist and the shape must be invisible (no shader, or alpha 0),
so that hoods and helmets are left alone.
RaceMenu can morph a wig's collision mesh itself when the wig has a `.tri`, but FSMP does not read the mesh again. HCBF takes the
unmorphed positions from the wig's NIF, so the morph is not applied twice, and requests the rebuild.

## Followers

Everything HCBF remembers belongs to one character (`actor_track.inl`), so the steps above are the same for the player and for
followers. Once a second HCBF looks for living female teammates within 4096 units (`followers.inl`). The player always comes
first, and a follower's rebuild waits at least one second after the previous one.

SMP hair can also be baked into an NPC's face file. Two things differ from hair chosen in RaceMenu:
- The XML is named at the root of the face file, so HCBF reads that file (Skyrim SE or LE format).
- The collision mesh can be authored relative to the head and hang on the upper spine only. A bone that it shares with the body
  tells the way between the two coordinate systems; the result is written back in the mesh's own. Because of that single bone the
  mesh does not follow poses, only the body shape.

| Baked mesh | Offset to the body | Median distance after conversion |
|---|---|---|
| `SMPA_VirtualHairCollision_2` (SMP Hair Auto) | (0, -1.55, 120.34) | 0.0002 |

## Fitting a mesh built for another body shape

HCBF moves the collision mesh by the same amount as the body, so a mesh built with another preset would keep its error
(floating or clipping hair). If the median distance to the unmorphed body is above 0.3, the mesh is fitted first
(`collision_fit.inl`): every vertex is pulled to the closest body surface that faces the same way, while neighbours are
kept moving together, and that coupling is relaxed over 12 steps. The result is only kept in memory.
Offline test: KS Hairdos SMP built with a preset, median distance 0.557 to 0.052 (0.17 from the true zeroed build);
Koralina's mesh, 0.93 to 0.15 with no flipped triangle. A correctly built mesh is left alone.

## Safety

HCBF never writes to FSMP's internal data and changes no files. On a reset or load, the original mesh data is put back.

## FSMP interface

`include/FSMP/PluginAPI.h` is the unmodified header of official FSMP 4.1.1 (Plugin API 2.0). HCBF calls only
`getVersionInfo` and `addListener(IPreStepListener*)`. Do not add overloads of `addListener` / `removeListener` to this
header: MSVC groups overloaded virtual functions in the vtable, so the slots would no longer match FSMP.

## Verification

With the prototype `v0.3.0-proto5` and the FSMP fork, which can report the vertices FSMP holds, all 860 of 860 vertices
matched the written positions after each of 11 rebuilds. That check needs the fork and lives in the branch `fsmp-fork-4.1.1`.
