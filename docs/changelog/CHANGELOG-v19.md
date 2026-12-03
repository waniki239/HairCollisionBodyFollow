# WBVP v0.2.3 — runtime diagnostics and log reduction

## Changed

- Added `Data/SKSE/Plugins/WeightBodyVertexProbe.ini` runtime configuration. `[Diagnostics] Enabled=0` is the default; set it to `1` to enable Body/colWigMid vertex CSVs, FSMP mapping CSVs, topology CSVs, vertex samples, partition details, and transform-chain logging.
- Kept essential runtime summaries in normal mode: plugin/API startup, watched Body/colWigMid discovery, BodyMorph difference summaries, Body topology changes, FSMP mapping distance statistics, invalid-data warnings, and deformation activation milestones.
- Restricted baseline/update/detach messages to the watched Body and colWigMid shapes instead of every skinned shape in the player tree.
- De-duplicated repeated partition-read warnings by shape and failure signature so the same invalid layout or mapping condition is reported only once per process. Routine scanning of unrelated shapes no longer emits these warnings in normal mode.
- Aggregated invalid topology-export item counts into a single summary warning instead of one warning per malformed triangle.
- Throttled FSMP deformation-pass logging to the first successful pass and then each 1,000-pass milestone instead of logging every worker tick.
- Changed the file logger to flush on warnings/errors and periodically every five seconds instead of every info message, avoiding frequent synchronous disk flushes while preserving recent logs.
- Preserved the vertex monitoring cadence, snapshot publication, closest-triangle mapping, barycentric interpolation, FSMP callback writes, and baseline-plus-displacement behavior.

## Configuration

The plugin reads `Data/SKSE/Plugins/WeightBodyVertexProbe.ini` relative to the running Skyrim executable. It creates the file with diagnostics disabled if it does not exist. The same file is included in the source archive as a ready-to-copy template. Changes take effect after restarting the game.

## Verification status

- Source-level inspection, delimiter-balance checks, and diff/whitespace checks completed.
- CMake configuration was attempted but could not proceed because the current environment does not have the CommonLibSSE package configuration installed. Windows/MSVC build and in-game regression testing remain to be done.
