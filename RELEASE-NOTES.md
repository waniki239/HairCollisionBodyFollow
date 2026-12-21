# HairCollisionBodyFollow (HCBF) v0.2.18

Maintenance release. No change to Body tracking, mapping, writeback or FSMP behavior.

## Changes in v0.2.18
- The log is written out line by line. Before, the end of `HairCollisionBodyFollow.log` could be lost when
  the game quit, including the lines that show HCBF following a body change.
- The INI in the package now has every setting with its comments (`[Diagnostics]`, `[Mapping]`, `[BodyChange]`).
  The v0.2.17 package had only `[Diagnostics] Enabled=0`; the missing settings used the same defaults, so
  behavior was the same.

## Upgrading from v0.2.17
- Replace `HairCollisionBodyFollow.dll` and `HairCollisionBodyFollow.ini` in `Data\SKSE\Plugins`.
  Keep your FSMP fork build: v0.2.18 uses the same one.

## About v0.2.17
First public release (formerly developed as WeightBodyVertexProbe / WBVP).

## Highlights
- FSMP hair collision proxy meshes follow the player's 3BA body: morphs, weight changes, OBody preset changes and
  armor body-mesh swaps are detected by HCBF itself. No MOD cooperation is required.
- Quiet by default: diagnostics are off (`[Diagnostics] Enabled=0`), no CSV exports.
- Light: writeback of unchanged collision vertices is skipped; measured 0.01-0.4 ms per second of game time.
  Without HCBF installed the FSMP fork only performs one atomic read per body update (negligible).

## Requirements
- Skyrim SE + SKSE (tested on 1.6.1170), 3BA body.
- HCBF-enabled FSMP (FSMP 4.1.1 based, Plugin API 2.1.0), **downloaded separately**:
  https://github.com/waniki239/hdtSMP64-HCBF/releases/tag/v4.1.1-ci-hcbf-0.2.17-44d5340
  HCBF v0.2.18 uses the same FSMP build as v0.2.17; HCBF needs this build.

## Notes for upgraders (from WBVP / earlier test builds)
- Delete `WeightBodyVertexProbe.dll/.ini/.log` and `Scripts\WBVPNative.pex`; the INI is not migrated.
- Replace any older FSMP fork build: the fork's plugin API changed its vtable layout in this release
  (`addPreSkinningListener` / `addPostSkinningListener`); older fork DLLs are not compatible.

## Known limitations
- Cuirass-only (partial) body meshes can leave some collision points far from the surface until the full body returns.
- RaceMenu morph editing is unverified. Only the player is handled. Other runtimes than 1.6.1170 are untested.
- Official FSMP and other forks (e.g. GPU builds) do not provide the required API.

## Source
HCBF: this source package. FSMP fork: https://github.com/waniki239/hdtSMP64-HCBF (`hcbf-integration`,
`hcbf-diagnostics` for diagnostics builds). FSMP is GPL-3.0 with additional permissions (see its LICENSE / EXCEPTIONS).

## License
HCBF: GPL-3.0-only (`LICENSE`), source included in `Source\HairCollisionBodyFollow-source`. Third-party notices: `THIRD-PARTY-NOTICES.txt`. FSMP (distributed separately, see Requirements): GPL-3.0 with additional permissions; its release page carries the DLL, LICENSE / EXCEPTIONS and the corresponding source.
