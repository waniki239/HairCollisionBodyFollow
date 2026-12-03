# WBVP v0.2.1 — FSMP startup message listener fix

## Fixed

- Register a separate SKSE messaging listener for the FSMP sender `hdtsmp64`.
- Keep the default CommonLib listener for the `SKSE` sender so `kPostPostLoad` still starts the diagnostic worker.
- Log whether both message subscriptions were registered successfully.

## Why

CommonLibSSE-NG implements `RegisterListener(EventCallback*)` by forwarding to `RegisterListener("SKSE", callback)`. The previous v16 build used only that overload, so it could receive SKSE lifecycle events but not the FSMP `MSG_STARTUP` message. Consequently, the v16 runtime log showed the integration build banner but no FSMP API connection, FSMP baseline capture, or deformation callback passes.

FSMP's CMake project name / SKSE plugin name is `hdtsmp64`, so v17 subscribes to that sender explicitly.

## Not yet verified

- Windows/MSVC build of this v17 source.
- Runtime receipt of the FSMP `MSG_STARTUP` message.
- FSMP baseline capture, mapping CSV generation, and actual collision deformation.
