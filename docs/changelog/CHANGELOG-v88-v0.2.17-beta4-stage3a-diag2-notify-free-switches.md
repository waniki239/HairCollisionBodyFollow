# v0.2.17-beta4-stage3a-diag2 — experimental switches to test running without NotifyBodyUpdated
All default OFF (behavior identical to diag1 unless enabled). Under `[BodyChange]` in the ini:
- `ApplyProbeChanges=1`: a change found by the body-change probe queues the same Body refresh a NotifyBodyUpdated would (needs Diagnostics Enabled=1 because the probe runs only then).
- `ConfirmWithoutNotify=1`: the initial Body is confirmed as soon as its baseline is the validated NIF rest shape; no notification needed. (Not used if the baseline is the live-surface fallback.)
- `IgnoreNotify=1`: WBVPNative.NotifyBodyUpdated is logged and its timestamp kept (for the probe's msSinceLastNotifyBodyUpdated), but it triggers nothing.
Together (all three = 1) the plugin tracks body changes with no help from the weight MOD.
