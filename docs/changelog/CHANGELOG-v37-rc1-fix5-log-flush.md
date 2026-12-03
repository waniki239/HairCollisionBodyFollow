# WeightBodyVertexProbe v0.2.16 RC1 Fix5 – Log durability

## Changes

- Keep an owning reference to the plugin logger and add a no-throw `FlushLog()` helper.
- Preserve `flush_on(warn)`; routine INFO messages are not globally flushed on every call.
- Explicitly flush important lifecycle/update checkpoints:
  - logger initialization and plugin-load completion
  - `Body tracking reset`
  - Papyrus `NotifyBodyUpdated` receipt
  - Body update task begin and final state
  - selected Body Skin replacement
  - Transform diagnostic begin, each transform record / parent step, and end
- Register a C runtime `atexit` handler to perform a final best-effort flush during normal DLL/runtime teardown.

## Important limitation

The SKSE plugin ABI used by this project exposes `SKSEPlugin_Load` but does not define an `SKSEPluginUnload` callback. Therefore Fix5 does not add a fictitious unload export. The CRT exit handler is best-effort for normal teardown; it cannot guarantee a flush after a hard crash, forced termination, or power loss. Critical checkpoints are flushed during runtime to reduce that exposure.

## Scope

- No changes to Body tracking, Skin replacement, FSMP mapping, interpolation, Papyrus API, or event-driven scheduling.
- The existing `flush_on(warn)` threshold remains unchanged.

## Verification

- Source-level edits and ZIP contents checked.
- Windows/MSVC compilation and in-game verification have not been performed in this environment.
