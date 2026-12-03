# v0.2.17 Beta 3 — diagnostic snapshot identity

- Export the exact `ShapeState::baselineVertices` and `ShapeState::vertices` arrays copied into each published Body snapshot.
- Write separate baseline/current CSVs keyed by process session, Body generation, snapshot revision, Geometry identity, Skin identity, and NiSkinPartition identity.
- Include generation, revision, Geometry, Skin, and partition identity in each CSV row and in the Body deformation metrics log.
- Prevent collisions between diagnostic exports from different snapshots, Geometry replacements, and game sessions.
- Diagnostic-only change: no Body tracking, baseline selection, mapping, remapping, FSMP writeback, callback, or physics behavior changes.
- Static source/archive validation only; Windows/MSVC build and Skyrim in-game testing are not performed in this environment.
