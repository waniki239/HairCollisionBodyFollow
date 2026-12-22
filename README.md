# HairCollisionBodyFollow (HCBF)

An SKSE plugin that makes the hair-collision proxy meshes of [FSMP](https://github.com/DaymareOn/hdtSMP64) follow the
player's **3BA body**, so hair keeps colliding with the body after weight changes, OBody presets or body-mesh swaps.
No MOD cooperation is needed: HCBF detects body changes by itself.

- Targets (player only): `_HP2colWigFull/Mid/Mini`, `_HP2BcolWigFull/Mid/Mini`, `_BDO_colHFull/Mid/MiniBDO`
- Light: unchanged vertices are not rewritten (measured about 0.01-0.4 ms per second of game time). Diagnostics are off by default.

## Requirements

- Skyrim SE / AE with SKSE (tested on 1.6.1170), 3BA body.
- **The HCBF-enabled FSMP fork** [`waniki239/hdtSMP64-HCBF`](https://github.com/waniki239/hdtSMP64-HCBF)
  (FSMP 4.1.1 based, branch `hcbf-integration`, Plugin API 2.1.0). Download `hdtSMP64.dll` from its
  [release page](https://github.com/waniki239/hdtSMP64-HCBF/releases/tag/v4.1.1-ci-hcbf-0.2.17-44d5340) (source included there). HCBF needs this FSMP fork build (HCBF v0.2.18 uses the same build as v0.2.17).
  Official FSMP and other forks (e.g. GPU builds) do not provide the required pre-skinning API.

## Install

Download the release ZIP and follow `README-INSTALL.txt` (English / Japanese). It contains HCBF and the Papyrus bridge; the matching FSMP DLL is downloaded separately (see above).
Upgrading from WBVP: see `RELEASE-NOTES.md`.

## Configuration

`Data/SKSE/Plugins/HairCollisionBodyFollow.ini` (defaults shown):

```ini
[Diagnostics]
Enabled=0                  ; 1 = detailed CSV exports and probes (restart the game)
[Mapping]
RebuildOnWiderRestBody=1
SkipUnchangedWriteback=1
[BodyChange]
ProbeIntervalMs=1000       ; diagnostics only
ConfirmWithoutNotify=1
```

Log: `HairCollisionBodyFollow.log`.

## Build

Windows, MSVC, CMake, vcpkg (CommonLibSSE-NG). See `BUILD-WINDOWS.md`; run `BUILD-HCBF.bat`, then `package.bat /release` to make the install ZIP.
Maintainer release steps: `RELEASE-CHECKLIST-JP.md`.

## Known limitations

- Cuirass-only body meshes can leave some collision points far from the surface until the full body returns.
- RaceMenu morph editing is unverified; only the player is handled.

## Other MODs' files

HCBF does not modify or include any files from hair MODs. It only adjusts the collision vertices in memory while the game
is running. HCBF is unofficial and not affiliated with the hair MOD authors; please report issues here, not to them.

## Documentation

- FSMP integration and ABI notes: `HCBF-FSMP-INTEGRATION.md`, `HCBF-FSMP-API-BASE.md`
- Development history and older design notes: `docs/DEVELOPMENT-HISTORY.md`, `docs/changelog/`

## License

GPL-3.0-only (`LICENSE`). Third-party notices: `THIRD-PARTY-NOTICES.txt`. FSMP is GPL-3.0 with additional permissions (`fsmp-license/`).
