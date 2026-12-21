# v105 — v0.2.18 (developed as v0.2.17-fix1-log-flush)

- The log is now flushed on every INFO-or-higher line (`flush_on(info)`, was `flush_on(warn)`).
  When Skyrim quit, the `atexit` flush did not run, so every INFO line after the last
  warning or explicit flush was lost. A log copied after quitting ended in the middle of a line,
  exactly one 4096-byte buffer chunk after the last flushed line.
  The most important line lost this way was `selected Body identity changed`, which has
  no explicit flush after it.
- DEBUG/TRACE lines are still buffered. HCBF's INFO lines are written on events (Body
  discovery and changes, FSMP mapping), not every frame.
- This replaces the v37 (rc1-fix5) choice to keep `flush_on(warn)` and flush only at
  checkpoints: since the notify-free default, Body changes are found on a path that has no
  checkpoint flush, and the `atexit` flush is not reached on quit.
- Fixed the logger comment, which said INFO lines were flushed at checkpoints.
- No Body tracking, mapping, writeback or FSMP behavior changed.
