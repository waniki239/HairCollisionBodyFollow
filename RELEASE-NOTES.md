# HairCollisionBodyFollow (HCBF) v0.6.0

## Changes in v0.6.0
- SMP wigs worn by the player are followed too: equipment in the head, hair, long hair, circlet or ears slot. Checked in game
  with KS Hairdos SMP wigs. `[Hair] Wigs=0` turns it off. Followers and other NPCs are still not handled.

## Changes in v0.5.0
- Experimental BHUNP support (body shape named `BaseShape`). It was checked against the BHUNP meshes, but the author uses 3BA
  and has not tested it in game. Please report how it works. `[Body] BHUNP=0` turns it off. 3BA is always used first.
- Fixed (3BA too): with outfits whose body mesh has several skin partitions, such as many bikini armors, the body was read in
  the wrong vertex order and the hair collision could be off by up to about 2 units.
- Hair collision built for another body is now also fitted when only a part, such as the breasts, does not match.
- The log names the torso shapes it found when no supported body is worn.

## Changes in v0.4.1
- Fixed: after changing to another hair, morphing the body and changing back, the collision mesh was attached to slightly wrong
  places of the body (hair could sink in) until the game was loaded again.
- A hair is no longer skipped when another hair with the same collision shape name and vertex count was rejected earlier in
  the same game session.
- A cached fit is reused only when the triangles match too. The `[HCBF][FIT]` log line shows the largest vertex move.

## Changes in v0.4.0
- Automatic detection for the SMP hair chosen in RaceMenu. Checked with Hair Pack 02 / BDO, KS Hairdos SMP, the
  Xing / Dint999 / Fuse00 RaceMenu hair pack and Koralina's hair. Works for hair stored as BSTriShape or BSDynamicTriShape.
- A collision mesh built for another body preset is fitted to your body in memory, so it need not be rebuilt.
  This is done once per hair and game session and takes up to a few seconds in the background.
- New INI section `[Hair]`: `AutoDetect`, `FitToBody`, `Include`, `Exclude`.

## Notes
- Best results: build the hair's collision mesh and the body in BodySlide with the same preset (zeroed sliders for OBody).
- If you made the collision mesh larger on purpose to keep hair off thick outfits, set `FitToBody=0`.

## Upgrading from v0.4.x or v0.5.0
Replace `HairCollisionBodyFollow.dll`. The new INI entries are optional; without them wig and BHUNP support are on.

## Upgrading from v0.3.0
Replace `HairCollisionBodyFollow.dll` and `.ini`. With the old INI the defaults are used (detection on).

## Upgrading from v0.2.x
- Replace `HairCollisionBodyFollow.dll` and `.ini` in `Data\SKSE\Plugins`.
- Reinstall official FSMP 4.1.1 in place of the HCBF build of FSMP. That build still works with newer HCBF versions, but it has no
  advantage any more and will not be updated.

## Requirements
- Skyrim SE / AE + SKSE + Address Library (tested on 1.6.1170, no VR), 3BA body (BHUNP experimental), official FSMP 4.1.1 (tested).

## Known limitations
- Each body change rebuilds the player's SMP physics once, which can be a brief hitch depending on your setup.
- The hair collision follows about one second after the body change.
- FSMP 4.1.1 rebuilds only the first skeleton it finds for the player. If that is the first-person skeleton, the hair is
  not rebuilt. Not seen in testing; the FSMP 4.2.0 development source no longer has this limit.
- Hair without its own body collision mesh, or with head and body in one mesh, is not followed.
- Cuirass-only (partial) body meshes can leave some collision points far from the surface until the full body returns.
- Body edits made inside RaceMenu are unverified (changing the hair there works). Only the player is handled.
- If DCMF also morphs the same hair collision, use only one of them (DCMF's SMP patch off, or `Exclude=` in HCBF).

## License
HCBF: GPL-3.0-only (`LICENSE`), source: https://github.com/waniki239/HairCollisionBodyFollow (exact commit in `SOURCE.txt`). Third-party notices:
`THIRD-PARTY-NOTICES.txt`. FSMP is not included.
