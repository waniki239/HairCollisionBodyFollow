# HairCollisionBodyFollow (HCBF) v0.3.0

**HCBF now works with official FSMP.** The modified FSMP build is no longer needed.

## Changes in v0.3.0
- New method: HCBF moves the vertices of the player's hair-collision mesh and asks FSMP, through its public function
  `DynamicHDT.ResetPhysics`, to rebuild the player's physics once per body change. Before, a modified FSMP was required.
- No per-frame work any more. HCBF is active only when the body, the armor body mesh or the hair changes.
- New setting `[FSMP] RebuildDelayMs=400`. `[Mapping] SkipUnchangedWriteback` is no longer used and is ignored.

## Upgrading from v0.2.x
- Replace `HairCollisionBodyFollow.dll` and `.ini` in `Data\SKSE\Plugins`.
- Reinstall official FSMP 4.1.1 in place of the HCBF build of FSMP. That build still works with v0.3.0, but it has no
  advantage any more and will not be updated.

## Requirements
- Skyrim SE + SKSE (tested on 1.6.1170), 3BA body, official FSMP 4.1.1 (tested).

## Known limitations
- Each body change rebuilds the player's SMP physics once, which can be a brief hitch depending on your setup.
- The hair collision follows about one second after the body change.
- FSMP 4.1.1 rebuilds only the first skeleton it finds for the player. If that is the first-person skeleton, the hair is
  not rebuilt. Not seen in testing; the FSMP 4.2.0 development source no longer has this limit.
- Cuirass-only (partial) body meshes can leave some collision points far from the surface until the full body returns.
- Body edits made inside RaceMenu are unverified (changing the hair there works). Only the player is handled.

## License
HCBF: GPL-3.0-only (`LICENSE`), source: https://github.com/waniki239/HairCollisionBodyFollow (exact commit in `SOURCE.txt`). Third-party notices:
`THIRD-PARTY-NOTICES.txt`. FSMP is not included.
