# WBVP v0.2.5 — event/fallback path diagnostics

## Changed

- Added 30-second monitor statistics for matched engine-hook events, event notifications consumed by the worker, periodic fallback requests, and UI scan execution modes.
- Counted UI scans as event-only, fallback-only, or combined. This distinguishes a working hook path from updates that are detected only by the 500 ms full-tree fallback.
- Kept the hook callback minimal: it still only compares pointers and updates atomics. No logging, allocation, mesh access, or game API calls were added inside the hook.
- No deformation, mapping, or FSMP write logic changed.

## Interpretation

- `hookMatched > 0`: the engine hook matched the selected Body geometry at least once.
- `eventConsumed > 0`: the worker consumed at least one matching hook notification.
- `eventOnly > 0`: a UI scan was requested by the event path without a simultaneous fallback request.
- `fallbackOnly > 0`: a UI scan was requested by the periodic fallback alone.
- `combined > 0`: event and fallback requests were coalesced into one UI scan.
- If Body CSV updates occur while `hookMatched=0`, those updates were detected by the fallback path, not by this engine hook.

## Verification status

- Source instrumentation and textual checks only.
- Windows/MSVC build and in-game verification are required.
