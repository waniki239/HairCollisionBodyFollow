# v0.2.17-rc1-fix4 — anchor distance diagnostic fix

- Fixed variable shadowing in the nearest-triangle search in `BuildFsmpMapping`.
- The nearest-search result now updates the outer `bestDistanceSquared` used to populate `surfaceDistance` and anchor-distance diagnostics.
- This corrects diagnostic statistics and CSV values for initial mapping and cross-generation remapping.
- No writeback formula, mapping selection rule, or runtime tracking behavior is changed.
