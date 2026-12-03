# v95 — v0.2.17-beta4-stage3a-diag9 (review fixes 1-3)

1. Skip-writeback slots are recycled. FSMP gives every rebuilt physics body a new id, so the 8 fixed
   slots used to fill up after about 8 weight changes and the skipping silently stopped for new bodies.
   A slot whose body has been silent for 5 s is now reused (`lastEventNs` is atomic for that check).
2. `TreeContains` is back to the downward-only walk (diag8's parent-chain fast path dereferenced
   parent pointers of a possibly detached geometry; the original code deliberately avoided that).
   The confirmed-state check interval stays at 250 ms.
3. ConfirmWithoutNotify no longer waits forever when no validated rest baseline exists: the live Body
   is confirmed after its vertices stayed unchanged for 3 s (WARN logged; its surface becomes the
   baseline, like the previous notification-based fallback). With a validated rest baseline the
   behaviour is unchanged (immediate confirmation).
