# v0.2.17 RC1 Fix17 — current Body position writeback

## Goal

Use the current live 3BA Body vertex positions directly when updating FSMP hair
collision vertices. Avoid carrying a complete Body baseline mesh across an
outfit-driven Geometry/topology change.

## Runtime changes

- Remove the `femalebody_0.nif` / `BSModelDB` diagnostic probe. The live in-game
  `3BA` Geometry is the only Body source.
- Keep the first confirmed live Body baseline only for the initial FSMP-to-Body
  surface mapping.
- Store each mapped FSMP vertex's Body triangle, barycentric weights, closest
  Body surface anchor, and constant collision offset.
- On every FSMP pre-skinning callback, interpolate the latest absolute live Body
  vertex positions and write `current Body surface point + stored offset`.
  No delta accumulation is performed.
- When the selected Body Geometry/Skin/topology changes, keep the last FSMP
  mapping snapshot. Reproject each old surface anchor onto the new Geometry's
  current live surface and preserve the corresponding collision offset.
- Preserve the previous mapping across Body-only detach/replacement. Full
  save-load/new-game tracking reset still clears the mapping and FSMP capture.
- Reuse a previous mapping across FSMP body IDs only when owner, exact body name,
  vertex count, and captured FSMP positions match. This is needed for the observed
  `_BDO_colHMidBDO` body IDs whose captured positions were identical in diag16.
- Add Body snapshot revisions so a background remap is published only if the
  exact live-position snapshot used by the worker is still current.
- Log remap mode, Body generation/revision, anchor-distance statistics, and
  retained offset statistics separately.

## Build and packaging

- Project/plugin version: `0.2.17`.
- `WBVP_ANALYSIS_ONLY` defaults to `OFF`; `BUILD-WBVP.bat` explicitly sets it
  to `OFF` so FSMP writeback is enabled.
- Import the existing shared CommonLibSSE-NG installation from the parent
  directory. Do not rebuild or copy CommonLib.
- `package.bat` reads `version.txt` and creates
  `WeightBodyVertexProbe-<version>.zip`.
- Include `package.bat`, `read-version.ps1`, and `version.txt` in the source ZIP.

## Verification status

- Source-level consistency checks: performed.
- Windows/MSVC build: not performed in this environment.
- In-game FSMP writeback and Bullet collision behavior: not yet tested.

## Required in-game checks

1. Confirm FSMP API 2.1 startup and first mapping.
2. Change weight/body shape while equipped and observe collision following.
3. Switch equipped → naked → equipped; confirm the log reports
   `mode=remap-preserved-anchor` on Geometry changes.
4. Compare anchor-distance and offset metrics across each transition.
5. Repeat weight changes in both Geometry states and verify no cumulative drift.
6. Inspect actual hair collision behavior; setter/getter verification alone is
   not evidence of final Bullet collision accuracy.
