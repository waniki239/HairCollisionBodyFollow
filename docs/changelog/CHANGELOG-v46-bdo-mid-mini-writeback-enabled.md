# v0.2.16 RC1 Fix5 — BDO Mid/Mini writeback enabled

- Enabled normal writeback for the exact FSMP body names `_BDO_colHMidBDO` and `_BDO_colHMiniBDO`.
- BDO Full/Mid/Mini now share the same existing capture, Body-to-FSMP mapping, snapshot validation, barycentric displacement, and `setSkinPosition` callback used by the HP2/HP2B targets.
- No alternate mapping algorithm, deformation formula, callback behavior, or multi-body tracking was introduced.
- The exact nine-name allowlist remains unchanged; unrelated BDO physics bodies remain excluded.
- The existing single-active-mapping limitation remains: simultaneous independent writeback for multiple matching FSMP bodies is not supported.
- Preserved the Fix5 `package.bat` unchanged.

## Validation status

- Source-level target-gate and shared-writeback-path review completed.
- Windows/MSVC Release compilation and in-game validation for BDO Mid and Mini remain required.
