# v0.2.17-rc1-fix2 — Papyrus template definition include

## Build fix

- Explicitly include `RE/N/NativeFunction.h` from `PluginPCH.h`.
- `IVirtualMachine.h` declares the `RegisterFunction` member template, while its definition is provided by `NativeFunction.h`. Without the definition visible at the call site, MSVC emitted an unresolved external for the instantiated `RegisterFunction<void (*)(RE::StaticFunctionTag*)>` symbol.
- No Papyrus callback signature, registration behavior, runtime logic, or mapping behavior was changed.

## Validation

- Source-level include and package metadata checked.
- Windows/MSVC build and in-game behavior have not been run in this environment.
