# WBVP v0.2.14 — event-driven initial Body discovery

## Root cause addressed

The v0.2.13 run showed that FSMP PreSkinningEvents were already arriving for the player while `g_playerFormId` was still zero. The event listener therefore rejected the target collision body at the owner check. The player FormID and Body geometry were only initialized later when the weight-change MOD called `WBVPNative.NotifyBodyUpdated()`. That explains why the collision mapping/writeback began working after a weight change.

## Changes

- Removed temporary first-16-event diagnostics and the diagnostic-only wakeup side effect.
- Added a separate pre-created Windows threadpool bridge for initial player Body discovery.
- On FSMP events, request the initial scan through a pre-created threadpool work item; the callback itself performs no game-object access.
- The deferred SKSE UI task checks whether player 3D exists and performs the initial tree scan when it does.
- Retry is event-driven when a later FSMP event arrives; there is no timer, periodic scan, or worker loop.
- Once the Body geometry is found, the initial scan is marked complete. Later body refreshes remain driven exclusively by `WBVPNative.NotifyBodyUpdated()`.
- A successful initial scan queues FSMP integration so a baseline capture already received can be mapped without waiting for a weight-change notification.

## Verification status

- Source-level control-flow review completed.
- The FSMP callback performs only atomic stores and `SubmitThreadpoolWork`; player/3D access and mesh traversal occur in the SKSE UI task.
- Windows/MSVC compilation and in-game verification have not been performed in this environment.
