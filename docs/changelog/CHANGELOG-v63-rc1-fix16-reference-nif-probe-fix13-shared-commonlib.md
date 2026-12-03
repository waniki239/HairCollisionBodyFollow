# Fix13 — shared CommonLibSSE-NG install

- Removed `FetchContent` from the WBVP project.
- WBVP now imports `CommonLibSSE::CommonLibSSE` from a shared installed package.
- Added a one-time install script that exports CommonLibSSE-NG from the already-built Fix12 build directory.
- Retained the `x64-windows-static-md` triplet so fmt/spdlog remain statically linked.
- No WBVP runtime or reference-NIF probe logic changes.
- No Windows build was performed in this environment.
