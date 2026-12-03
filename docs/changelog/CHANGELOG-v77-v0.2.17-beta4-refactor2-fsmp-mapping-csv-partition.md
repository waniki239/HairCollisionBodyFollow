# v0.2.17 Beta 4 — Refactor 2: FSMP mapping CSV partition

- Move the FSMP mapping CSV export block out of the mapping-build function into `DumpFsmpMappingCsv` in `src/detail/diagnostics.inl`.
- Keep the export call at the original point after the mapping-complete diagnostic log and before the successful return.
- Preserve the CSV header, field order, precision, filename identity fields, sequence generation, file-open/write checks, and log messages.
- Keep the existing mapping-build algorithm and FSMP writeback path unchanged.
- Update `package.bat` so the generated distribution archive is named with the `-refactor2` suffix; `version.txt` remains the product version source.
- Static source checks and archive validation are required. Windows/MSVC build and Skyrim in-game testing are not performed in this environment.
