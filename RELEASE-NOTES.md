# HairCollisionBodyFollow (HCBF) v0.7.0

## Changes in v0.7.0
- Experimental: the body of GT SOFTBODY is followed like 3BA (shapes `Softbody` and `GTC`), so SMP hair made for 3BA collides with
  the current body shape. Jiggle and dents of the soft body are not followed. Checked in game with its CBBE version only.
- Experimental: UBE 2.0. Its naked body was not found, because the game renames a body that is the only shape of its file; now HCBF
  reads the name from the file. Checked in game with two dint999 hairs and one outfit. `[Body] BHUNP=0` turns it off too.
- Outfits whose body is named with a number at the end, such as `3BA1` or `BaseShape1`, are followed too. Until now the hair
  collision did not follow the body while such an outfit was worn.
- New INI entry `[Body] Shapes=`: further body shape names, for bodies and outfits that use another name.
- The log warns (`[HCBF][CHECK]`) when a hair collision is on the character but not followed, and lists the shapes of the hair when
  none can be used. `[HCBF][BODY]` lists the largest shapes of an unsupported body or outfit; since v0.6.1 it could be missing.
- Checked in game on 1.6.1170 with FSMP 4.2.0 beta 2: body and outfit changes, numbered bodies, auto-detected hair, loading a save.
- Documentation corrected and use of AI stated in the README. The NIF reader and the calculations are now tested automatically.

## Changes in v0.6.4
- Fixed hair chosen in RaceMenu that could stretch more and more, freeze and then snap back. HCBF could mistake an
  already deformed copy of the collision mesh for the original and deform it again (reported with FSMP 4.2.2 beta).
- Outfits can leave out the part of the body they cover, for example the middle of each breast under a bikini armour. After
  changing into such an outfit, the hair collision there was pulled to the rim of the hole. It now keeps its shape and moves as
  estimated from the body around the hole. The shape is also the same after loading a save as after putting the outfit on.
- Hair that was judged as too far from one body is judged again after another body is worn or a save is loaded. Until now this could
  need a restart of the game.
- Followers without a supported body no longer keep others out when more followers are near than `[Followers] Max`.
- Checked in game on 1.6.1170 with 3BA: body changes, outfit changes, hair changes, SMP wigs, cell changes and two followers.

## Changes in v0.6.3
- Fixed a bug where the hair collision could stop following the body after changing outfits. It happened without any error; the log
  said `NOT WORKING: the SMP hair or wig has no body collision mesh`. The bug has been there since v0.3.0.
- Checked in game on 1.6.1170: the same outfit change and body change fail with v0.6.2 and work with this version.

## Changes in v0.6.2
- Fixed: on Skyrim 1.5.97, HCBF did nothing (`failed to register the FSMP message listener` in the log), because SKSE 2.0.x loads
  its DLL before the one of FSMP. The load order no longer matters. Thanks to the user who reported the cause and the solution.
  **If you renamed the DLL as a workaround (for example `zzz_HairCollisionBodyFollow.dll`), delete the renamed file**, or HCBF is loaded twice.
- With FSMP 4.1.1, the player's hair collision could stay in the old body shape after a body change. HCBF now checks whether
  FSMP really rebuilt the player's physics, and runs FSMP's `smp reset` if it did not (at most every 10 seconds).
- Checked in game on 1.6.1170. The 1.5.97 fix and the automatic `smp reset` have not been seen in action by the author yet.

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

## Upgrading from v0.4.x, v0.5.0 or v0.6.x
Replace `HairCollisionBodyFollow.dll`. The new INI entries are optional; without them wig, follower and BHUNP support are on.

## Upgrading from v0.3.0
Replace `HairCollisionBodyFollow.dll` and `.ini`. With the old INI the defaults are used (detection on).

## Upgrading from v0.2.x
- Replace `HairCollisionBodyFollow.dll` and `.ini` in `Data\SKSE\Plugins`.
- Reinstall official FSMP 4.1.1 in place of the HCBF build of FSMP. That build still works with newer HCBF versions, but it has no
  advantage any more and will not be updated.

## Requirements
- Skyrim SE / AE + SKSE + Address Library (tested on 1.6.1170; 1.5.97 and 1.7.99 reported working; no VR), 3BA body (BHUNP, UBE 2.0 and GT SOFTBODY experimental), official FSMP 4.1.1 (tested; 4.2.0 beta 2 works too).

## Known limitations
- Each body change rebuilds that character's SMP physics once, which can be a brief hitch depending on your setup.
- The hair collision follows about one second after the body change.
- FSMP 4.1.1 rebuilds only the first skeleton it finds for the player. If that is the first-person skeleton, HCBF runs
  `smp reset` instead, which resets the SMP physics of everybody nearby once. FSMP 4.2.0 no longer has this limit.
- Hair without its own body collision mesh, or with head and body in one mesh, is not followed.
- Cuirass-only (partial) body meshes can leave some collision points far from the surface until the full body returns.
- Body edits made inside RaceMenu are unverified (changing the hair there works).
- Followers with their own framework may not be recognised, if the game does not mark them as teammates.
- Followers with a custom body may not work: the body must be based on 3BA and its shape must be named "3BA" (BHUNP and UBE: "BaseShape",
  GT SOFTBODY: "Softbody" or "GTC"), with or without a number at the end, or be listed in `[Body] Shapes`.
- Hair baked into an NPC's face file by SMP Hair Auto: the collision follows the body shape, but is tied to one bone (Spine2). It does
  not follow the arms or the waist, so hair can sink in there when the NPC moves.
- The hair collision follows the body, not the outfit. Hair can sink into armour that stands off the skin, such as a thick breastplate.
- If DCMF also morphs the same hair collision, use only one of them (DCMF's SMP patch off, or `Exclude=` in HCBF).

## License
HCBF: GPL-3.0-only (`LICENSE`), source: https://github.com/waniki239/HairCollisionBodyFollow (exact commit in `SOURCE.txt`). Third-party notices:
`THIRD-PARTY-NOTICES.txt`. FSMP is not included.
