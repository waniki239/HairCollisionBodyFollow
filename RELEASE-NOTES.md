# HairCollisionBodyFollow (HCBF) v0.6.1

## Changes in v0.6.1
- Fixed a crash (v0.5.0 and v0.6.0): while no supported body was found, HCBF could read bones that no longer exist. Reported
  when opening the map with an overlay such as `Body [SOvl0]` in the crash log.
- Fixed a possible crash when an old `DynamicHDT.pex` overwrites the one of FSMP. HCBF now checks the script first.
- The log says in one plain line whether HCBF works, or why not. Search for `[HCBF][STATUS]`.
- The log shows how long Papyrus took to run the physics rebuild (`[HCBF][TIMING]`). In a script-heavy game it can wait.
- Checked in game: FSMP 4.2.0 beta 2, two followers at once, a helmet put on and taken off.

## Changes in v0.6.0
- SMP wigs are followed too: equipment in the head, hair, long hair, circlet or ears slot. `[Hair] Wigs=0` turns it off.
- Followers are handled like the player: female teammates near the player with a supported body, up to 4 at once. Other NPCs
  are not touched. `[Followers] Enabled=0` turns it off, `Max` sets the number.
- Works for followers with SMP wigs and for SMP hair baked into the face file.
- Checked in game with 3BA: KS Hairdos SMP wigs (player and follower), a follower whose SMP wig is part of her skin, and a face
  file made by SMP Hair Auto.
- Physics is rebuilt for one character at a time, the player first.
- The log shows the longest frame after each rebuild. Lines about a follower start with `<name>`.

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

## Upgrading from v0.4.x, v0.5.0 or v0.6.0
Replace `HairCollisionBodyFollow.dll`. The new INI entries are optional; without them wig, follower and BHUNP support are on.

## Upgrading from v0.3.0
Replace `HairCollisionBodyFollow.dll` and `.ini`. With the old INI the defaults are used (detection on).

## Upgrading from v0.2.x
- Replace `HairCollisionBodyFollow.dll` and `.ini` in `Data\SKSE\Plugins`.
- Reinstall official FSMP 4.1.1 in place of the HCBF build of FSMP. That build still works with newer HCBF versions, but it has no
  advantage any more and will not be updated.

## Requirements
- Skyrim SE / AE + SKSE + Address Library (tested on 1.6.1170, no VR), 3BA body (BHUNP experimental), official FSMP 4.1.1 (tested; 4.2.0 beta 2 works too).

## Known limitations
- Each body change rebuilds that character's SMP physics once, which can be a brief hitch depending on your setup.
- The hair collision follows about one second after the body change.
- FSMP 4.1.1 rebuilds only the first skeleton it finds for the player. If that is the first-person skeleton, the hair is
  not rebuilt. Not seen in testing; the FSMP 4.2.0 development source no longer has this limit.
- Hair without its own body collision mesh, or with head and body in one mesh, is not followed.
- Cuirass-only (partial) body meshes can leave some collision points far from the surface until the full body returns.
- Body edits made inside RaceMenu are unverified (changing the hair there works).
- Followers with their own framework may not be recognised, if the game does not mark them as teammates.
- Followers with a custom body may not work: the body must be based on 3BA and its shape must still be named "3BA" (BHUNP: "BaseShape").
- Hair baked into an NPC's face file may not follow poses such as sitting or bending.
- If DCMF also morphs the same hair collision, use only one of them (DCMF's SMP patch off, or `Exclude=` in HCBF).

## License
HCBF: GPL-3.0-only (`LICENSE`), source: https://github.com/waniki239/HairCollisionBodyFollow (exact commit in `SOURCE.txt`). Third-party notices:
`THIRD-PARTY-NOTICES.txt`. FSMP is not included.
