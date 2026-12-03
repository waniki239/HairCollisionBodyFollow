# HCBF dependency triplet:
# - link vcpkg libraries statically so fmt.dll / spdlog.dll are not deployed
# - retain the dynamic MSVC CRT (/MD), matching the normal SKSE plugin build
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
