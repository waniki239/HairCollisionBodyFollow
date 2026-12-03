# v0.2.16 RC1 Fix5 – HP2B Mini FSMP Event Diagnostics

- Added passive diagnostics for relevant FSMP pre-skinning events.
- Records are fixed-size and bounded; no formatting, logging, allocation, or blocking is added to the FSMP callback.
- Deferred log entries identify body ID/name, owner/player FormIDs, vertex count, exact-target and writeback eligibility, callback availability, event count, and the last processing stage.
- The instrumentation is controlled by the existing `[Diagnostics] Enabled=1` setting.
- No changes to target eligibility, Body mapping, deformation calculation, or vertex writeback behavior.
- `WBVP_ANALYSIS_ONLY` remains OFF by default; build the normal Release configuration for this test.
