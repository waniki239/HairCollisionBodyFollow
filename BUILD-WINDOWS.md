# Building HCBF (Windows / MSVC)

GitHub Actions (`.github/workflows/build.yml`) builds every push to `feature/**` and `ci/**`; the artifact is an
installable MOD zip. To build on your own PC:

1. Put the source folder next to an installed CommonLibSSE-NG (`CommonLibSSE-NG-install`, see `INSTALL-COMMONLIB-ONCE.bat`).
2. Open the Visual Studio x64 Native Tools Command Prompt.
3. Run:

   ```bat
   set "VCPKG_ROOT=C:\vcpkg"
   cd /d <source folder>
   BUILD-HCBF.bat
   package.bat /release
   ```

`version.txt` is the version label used in the log and the ZIP name; run `BUILD-HCBF.bat` again after changing it.
`CMakeLists.txt` and `vcpkg.json` hold the numeric part.
