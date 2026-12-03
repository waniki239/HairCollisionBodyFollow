# Fix5 packaging correction — vcpkg directxtk dependency

The Fix5 manifest now includes `directxtk` again. Although WBVP does not directly use DirectXTK, the installed `CommonLibSSEConfig.cmake` calls `find_dependency(directxtk)`. vcpkg must therefore provide the package while CMake configures WBVP against the shared CommonLibSSE-NG installation.

This is a build-environment dependency correction only. It does not change WBVP runtime code, tracking behavior, diagnostics, or the packaging version (`v0.2.17-rc1-fix5`).
