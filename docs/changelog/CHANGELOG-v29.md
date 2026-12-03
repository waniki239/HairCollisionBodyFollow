# WBVP v0.2.13 — FSMP event gate diagnostics

## Purpose

The v0.2.12 log proves that Body and the `_HP2colWigMid` scene geometry are discovered, but it contains no evidence that the `PreSkinningEvent` listener receives a matching event. The listener previously returned silently when `bodyName` did not contain `colWigMid`, either accessor was null, or `ownerFormId` did not equal the cached player FormID. Those conditions could not be distinguished from the existing log.

## Changed

- Capture the first 16 `PreSkinningEvent` metadata records: `bodyId`, `bodyName`, `ownerFormId`, cached player FormID, vertex count, and accessor availability.
- Copy only bounded scalar/string metadata in the FSMP callback; emit log lines later from the existing SKSE integration task.
- Keep the existing capture and deformation gates unchanged. This build is diagnostic and does not claim to fix collision deformation.
- Updated project version to 0.2.13.

## Verification

- Source-level review confirms that all three silent early-return conditions can now be distinguished when the listener receives events.
- Windows/MSVC compilation and in-game testing are not available in this environment.
