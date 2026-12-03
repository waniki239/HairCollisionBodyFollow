# WBVP v0.2.16 RC1 Fix16 Reference NIF Probe — Fix7

## Purpose
Resolve the missing `RE/B/BSModelDB.h` compile error by moving the custom
Color-Glass vcpkg registry baseline forward from the baseline that resolved
`commonlibsse-ng-ae` to 3.5.3.

## Changes
- Updated the Color-Glass vcpkg registry baseline:
  - Previous: `9eae9f03f03e0ca96fce5031f44f4e64cd6debdc`
  - New: `1a1a3c1ff3fc853cf7adf8c3475109763011d906`
- No source-code changes.
- Kept the `BSModelDB::Demand()` reference-NIF loading implementation.
- Kept the standard `femalebody_0.nif` path.
- Kept existing Body tracking and FSMP behavior unchanged.
- Preserved the existing `package.bat`.

## Important
The new registry baseline is intended to resolve a newer CommonLibSSE-NG
port than 3.5.3. The actual resolved version must be checked after vcpkg
configuration. This source ZIP has not been built with MSVC in this environment.

After extracting, remove the old build directory and reconfigure so vcpkg
does not reuse the existing installed 3.5.3 package.
