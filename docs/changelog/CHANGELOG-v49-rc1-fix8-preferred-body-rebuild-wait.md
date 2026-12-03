# v0.2.16 RC1 Fix8 — preferred Body rebuild wait

- When a previously selected preferred `Body [*Ovl0*]` Geometry detaches during `NotifyBodyUpdated`, keep the preferred-source recovery window open instead of immediately promoting the `3BA` fallback.
- While the 2.5-second grace window is active, a non-preferred `3BA` candidate is retained but not selected. The existing FSMP-event-driven initial-scan bridge retries discovery at its existing 1-second rate; no polling loop or new worker is added.
- If a preferred Body alias reappears with a different Geometry pointer but identical vertex count and exact triangle topology, allow the detached baseline to transfer between preferred aliases. No detached game object is dereferenced.
- If no preferred Body returns within the grace period, the existing `3BA` fallback is allowed, preventing indefinite loss of Body tracking.
- A preferred Body selection or successful baseline restoration clears the recovery wait.
