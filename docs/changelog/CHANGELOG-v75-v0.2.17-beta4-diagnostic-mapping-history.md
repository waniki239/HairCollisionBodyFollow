# v0.2.17 Beta 4 — diagnostic mapping history

- Preserve every successfully built FSMP mapping CSV instead of overwriting the prior export for the same FSMP body ID.
- Share one process-session token between Body snapshot and FSMP mapping exports.
- Add process-session, FSMP body ID, capture key, tracking epoch, Body generation, Body snapshot revision, and export sequence to filenames and every CSV row.
- Add an identity-rich export log line and explicit open/write failure warnings.
- Diagnostic-only change: mapping selection, triangle/barycentric calculations, offsets, writeback, callbacks, and physics behavior are unchanged.
- Static source/archive validation only; Windows/MSVC build and Skyrim in-game testing are not performed in this environment.
