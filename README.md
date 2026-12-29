# HairCollisionBodyFollow (HCBF)

An SKSE plugin that makes the hair-collision meshes of [FSMP](https://github.com/DaymareOn/hdtSMP64) follow the
**3BA body** of the player and of followers, so hair keeps colliding with the body after weight changes, OBody presets or body-mesh swaps.
It works with **official FSMP**; no modified FSMP and no MOD cooperation is needed.

**Download:** [Nexus Mods](https://www.nexusmods.com/skyrimspecialedition/mods/204649) or
[GitHub Releases](https://github.com/waniki239/HairCollisionBodyFollow/releases)

- Player: the SMP hair chosen in RaceMenu and SMP wigs (equipment).
- Followers: female teammates near the player, with SMP wigs or with SMP hair baked into their face file. Other NPCs are not touched.
- The hair's body collision mesh is found automatically.
  Checked with dint999's Hair Pack 02 and BDO hair, KS Hairdos SMP, the Xing / Dint999 / Fuse00 RaceMenu
  hair pack and Koralina's hair. Wigs were checked with KS Hairdos SMP.
- The collision is recalculated only when the body changes. In between, HCBF makes a short check about four times a second.

## Requirements

- Skyrim SE / AE with SKSE and Address Library. Tested on 1.6.1170. Users reported that it runs on 1.5.97 and 1.7.99;
  other SE / AE versions should work but are untested.
  VR is not supported.
- 3BA body. BHUNP is experimental: checked against its meshes, not tested in game by the author. Plain CBBE and male bodies are
  not supported.
- UBE 2.0 is supported experimentally: checked in game with two dint999 hairs and one outfit. Its body uses the name of BHUNP
  (`BaseShape`), so `BHUNP=0` turns both off.
- GT SOFTBODY (152103) is supported experimentally. The hair collides with the shape the body has after presets, weight or outfit
  changes, as it does with 3BA. Jiggle and dents of the soft body are not followed.
- Official FSMP 4.1.1 with its scripts (tested). 4.2.0 beta 2 works too.
- Best results: build the hair's body collision mesh and the body in BodySlide with the same preset (zeroed sliders
  for OBody). A collision mesh made for another body shape is fitted to your body automatically (`FitToBody=1`), so it can work
  without rebuilding it.

## Install

Install the release ZIP with your MOD manager, next to FSMP. Details: `README-INSTALL.txt` (English / Japanese).
If you used HCBF v0.2.x, you no longer need its special FSMP build; see `RELEASE-NOTES.md`.

## How it works

When the body shape of the player or a follower changes, HCBF moves the vertices of that character's hair-collision mesh in memory and calls FSMP's
public function `DynamicHDT.ResetPhysics`, which makes FSMP read the mesh again and rebuild that character's physics once.
More: `docs/HOW-IT-WORKS.md`.

## Configuration

`Data/SKSE/Plugins/HairCollisionBodyFollow.ini` (defaults shown):

```ini
[Diagnostics]
Enabled=0                  ; 1 = detailed logs and CSV exports (restart the game)
[Mapping]
RebuildOnWiderRestBody=1
[Body]
BHUNP=1                    ; experimental; 0 = without "BaseShape"
Shapes=                    ; further body shape names, separated by commas
[BodyChange]
ProbeIntervalMs=1000       ; diagnostics only
ConfirmWithoutNotify=1
[Hair]
AutoDetect=1               ; 0 = only the known hair packs and the names in Include
FitToBody=1                ; 0 = keep a collision mesh that was made larger on purpose (e.g. for thick outfits)
Wigs=1                     ; 0 = only the hair chosen in RaceMenu
Include=                   ; extra collision shape names, separated by commas
Exclude=                   ; shape names HCBF must not touch
[Followers]
Enabled=1                  ; 0 = only the player
Max=4                      ; followers handled at once (0-20)
[FSMP]
RebuildDelayMs=400         ; how long the body must stay unchanged before the one rebuild
```

Log: `HairCollisionBodyFollow.log`. Search for `[HCBF][STATUS]`: it says in one line whether HCBF works, or why not. Lines with `[HCBF][DETECT]` show which shapes were examined and why.
Lines about a follower start with `<name>`.

## Known limitations

- Each body change rebuilds that character's SMP physics once, one character at a time. Depending on your setup this can be a brief hitch.
- The hair collision follows about one second after the body change.
- FSMP 4.1.1 rebuilds only the first skeleton it finds for the player. If that is the first-person skeleton, HCBF
  runs `smp reset` instead, which resets the SMP physics of everybody nearby once. FSMP 4.2.0 no longer has this limit.
- Wigs must use the head, hair, long hair, circlet or ears slot. A wig collision mesh that is visible in game is skipped;
  add its name to `Include` to use it anyway.
- Followers: a character counts when the game marks her as the player's teammate. Followers with their own framework may not be.
- Followers with a custom body may not work: the body must be based on 3BA and its shape must be named "3BA" (BHUNP: "BaseShape", GT SOFTBODY: "Softbody" or "GTC"), with or without a number at the end, or be listed in `[Body] Shapes`.
- Hair baked into an NPC's face file may not follow poses such as sitting or bending.
- Hair without its own body collision mesh, or with head and body in one mesh, is not followed.
- Cuirass-only body meshes can leave some collision points far from the surface until the full body returns.
- Body edits made inside RaceMenu are unverified (changing the hair there works).
- DCMF can also morph hair collision meshes that have a `.tri`. Let only one MOD handle a hair: turn off DCMF's SMP patch,
  or add the shape name to `Exclude`.

## Other MODs' files

HCBF does not modify or include any files from hair MODs. It only adjusts the collision vertices in memory while the game
is running. HCBF is unofficial and not affiliated with the hair MOD authors; please report issues here, not to them.

## Build

Windows, MSVC, CMake, vcpkg (CommonLibSSE-NG). See `BUILD-WINDOWS.md`. Release steps: `RELEASE-CHECKLIST-JP.md`.

The variant for the FSMP fork (v0.2.x method, collision updated inside FSMP) is kept in the branch `fsmp-fork-4.1.1`.
It is no longer developed. Older notes: `docs/DEVELOPMENT-HISTORY.md`, `docs/changelog/`.

## Use of AI

Most of the code and documentation was written with Claude (Anthropic's AI). The author decides what is built and tests it in game. Anything not tested is marked as such.

## License

GPL-3.0-only (`LICENSE`). Third-party notices: `THIRD-PARTY-NOTICES.txt`. FSMP is GPL-3.0 with additional permissions (`fsmp-license/`).
