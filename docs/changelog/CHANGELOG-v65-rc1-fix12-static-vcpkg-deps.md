# Fix12 — static vcpkg dependencies

- Added an overlay triplet `x64-windows-static-md`.
- vcpkg libraries are linked statically while retaining the dynamic MSVC CRT.
- This removes runtime deployment of `fmt.dll` and `spdlog.dll`; the plugin DLL remains the sole plugin binary.
- Added `BUILD-WINDOWS.md` with the required CMake reconfiguration command.
- No source-level WBVP tracking or reference-NIF behavior changed.
- `package.bat` retained unchanged from the preceding source package.
- Not compiled or runtime-tested in this environment; user-side configure/build is required to verify the toolchain integration.
