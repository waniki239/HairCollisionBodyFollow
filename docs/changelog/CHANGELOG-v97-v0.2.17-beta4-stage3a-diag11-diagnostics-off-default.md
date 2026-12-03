# v97 — v0.2.17-beta4-stage3a-diag11-diagnostics-off-default

- `[Diagnostics] Enabled` now defaults to 0: shipped `WeightBodyVertexProbe.ini` and the INI written when none exists.
  (The C++ fallback was already off.) With diagnostics off there are no CSV exports, no diagnostic probe and no
  `[WRITEBACK]` statistics; normal operation, warnings and errors are logged as before.
- `package.bat` messages and README / BUILD-WINDOWS / WBVP-FSMP-INTEGRATION text updated accordingly.
- No tracking, mapping, writeback or skip logic changed. Set `Enabled=1` and restart the game to collect diagnostics.
