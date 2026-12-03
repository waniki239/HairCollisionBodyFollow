# WBVP v0.2.16 RC1 Fix7 — Geometry identity and shared Skin handling

- Key tracked scene shapes by `BSGeometry*`, not `NiSkinInstance*`. Distinct Geometry objects that share one Skin now retain independent ShapeState records.
- Track the selected Body Geometry separately from its selected `NiSkinInstance`.
- Detect Skin replacement on an already-known Geometry explicitly. If the selected Geometry receives a replacement Skin with identical vertex count and triangle topology, retain its baseline. If topology differs, invalidate the Body snapshot and FSMP mapping and establish a fresh baseline.
- If a non-selected preferred Body Geometry previously shared the selected Skin and then receives its own replacement Skin, promote that Geometry as the active source. This preserves the observed RaceMenu alias transition without conflating the two Geometry states.
- Detached-body recovery now looks up the selected Geometry state rather than a Skin-keyed entry.
- Keep the Fix6 CPU-only detached recovery candidate and existing `package.bat` unchanged.

## Validation

- Reviewed Geometry-keyed discovery, same-Geometry Skin replacement, shared-Skin alias promotion, detach cleanup, fallback selection, and snapshot publication paths.
- Runtime build/game verification remains required; this environment does not provide the Windows/MSVC CommonLibSSE build toolchain.
