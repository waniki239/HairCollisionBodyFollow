# Fix11 - Win32 header ordering for CommonLib headers

- Corrected the Fix10 diagnosis: `NOMINMAX` only prevents the `min`/`max` macros. It does not prevent other Win32 macros such as `MAX_PATH` and `MEM_RELEASE`.
- Moved the direct `<Windows.h>` include in `src/main.cpp` after the CommonLib/SKSE/RE and FSMP headers. This prevents `MAX_PATH` and `MEM_RELEASE` from expanding inside `REX::W32::MAX_PATH` and `REX::W32::MEM_RELEASE` while preserving Win32 declarations needed by WBVP implementation code.
- Kept `NOMINMAX` and `WIN32_LEAN_AND_MEAN` definitions before Windows headers.
- No changes to reference NIF loading, vertex extraction, body tracking, FSMP behavior, or the analysis-only default.
- Retained the existing `package.bat` unchanged.

The user's Fix10 compiler output pinpoints the macro collisions at CommonLib `ScrapHeap.h:44` (`REX::W32::MEM_RELEASE`) and `TESFile.h:96-98` (`REX::W32::MAX_PATH`). This change addresses those exact expansions. DLL compilation and in-game behavior remain unverified until rebuilt by the user.
