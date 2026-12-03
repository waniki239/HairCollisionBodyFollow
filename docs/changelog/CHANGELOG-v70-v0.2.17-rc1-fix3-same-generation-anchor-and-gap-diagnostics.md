# v0.2.17-rc1-fix3 — same-generation anchor reuse and FSMP gap diagnostics

## Mapping correction

- When a previous mapping belongs to the same Body generation and tracking epoch, retain its triangle indices, barycentric coordinates, and authored offsets directly.
- Recompute each live anchor point from the retained triangle and barycentric coordinates. Do not nearest-project a potentially stale `closestBodyPoint` onto a deformed live Body surface.
- Cross-generation remapping continues to use the refreshed old-live anchors and the existing nearest-surface projection path.
- The same-generation path still requires matching owner/body name, vertex count, and captured FSMP baseline positions, as in the existing reusable-anchor validation.

## Diagnostic addition

- During a same-FSMP-body generation mismatch, sample `getSkinPosition` before WBVP can write with the old mapping and compare the raw pre-skinning positions against the last captured baseline.
- Log one deferred `[WBVP][FSMP-GAP]` summary per diagnostic event record, including mean/max delta and threshold counts.
- This checks whether the FSMP pre-skinning buffer appears to retain the previous WBVP output while writeback is gated. It does not measure the final Bullet collision shape.
- Existing one-shot writeback setter/getter verification remains unchanged; it still only verifies immediate readback before FSMP bone skinning.

## Other

- Normalize `package.bat` line spacing while preserving its commands and CRLF line endings.
- No change to the one-second scan behavior, generation-transition writeback gate, Papyrus API, or FSMP target allowlist.

## Validation

- Source-level review and static consistency checks only. Windows/MSVC build and in-game behavior have not been run in this environment.
