# v0.2.17 RC1 Cleanup 1

## Scope

Conservative source hygiene only. No runtime logic, data structures, constants,
threading, mapping, writeback, diagnostics, or configuration behavior changed.

## Changes

- Removed unused direct includes from `src/main.cpp`:
  - `REL/Relocation.h` (the generated `Plugin.cpp` includes it directly)
  - `RE/N/NativeFunction.h`
  - `<cstdlib>`
  - `<new>`
- Removed one redundant explanatory comment in the exact FSMP target list.
- Updated build instructions to install this cleanup snapshot beside (not over) Fix17.

## Verification

- Reviewed direct symbol usage for the removed standard and CommonLib headers.
- Source diff is limited to four include removals and one comment removal.
- Windows/MSVC build and in-game test were not performed in this environment.
