# v91 — v0.2.17-beta4-stage3a-diag5

- `[BodyChange] ConfirmWithoutNotify` now defaults to 1: the initial Body is confirmed as soon as its
  rest baseline (read from the worn armor NIF) is validated, so the weight MOD no longer has to call
  `WBVPNative.NotifyBodyUpdated`. If no validated rest baseline exists, WBVP still waits for the
  notification as before.
- Later Body changes (weight change, armor swap) are detected by the existing throttled, FSMP
  PreSkinningEvent-driven pointer check (at most once per second, only while FSMP is simulating);
  no new periodic processing was added. NotifyBodyUpdated is still honored when a MOD sends it.
- ApplyProbeChanges / IgnoreNotify remain experimental, default 0. `[Diagnostics] Enabled=1` kept.
