# WBVP v0.2.16 RC1 Fix16 Reference NIF Probe Fix6

- Corrected CMake target creation order.
- `target_link_libraries(${PROJECT_NAME} ...)` now runs after `add_commonlibsse_plugin()` creates the plugin target.
- No runtime source, reference NIF path, or tracking behavior changed.
- Retains the existing `package.bat`.
