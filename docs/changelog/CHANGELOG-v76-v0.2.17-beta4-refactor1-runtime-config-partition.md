# v0.2.17 Beta 4 — Refactor 1: runtime configuration partition

- Move `Trim`, `ParseBoolean`, `GetPluginDirectory`, and `LoadRuntimeOptions` from `src/main.cpp` into `src/detail/runtime_config.inl`.
- Include the new partition at the original definition point, preserving translation-unit scope and declaration/definition order.
- Function bodies are moved verbatim; no configuration parsing, defaults, logging, runtime state, or call sites are changed.
- Static reconstruction check confirms that replacing the new include with the moved block reproduces the original `main.cpp` byte-for-byte.
- Archive validation passed. Windows/MSVC build and Skyrim in-game testing were not performed.
