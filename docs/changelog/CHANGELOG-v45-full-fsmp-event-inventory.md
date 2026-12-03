# v0.2.16 RC1 Fix5 – Full FSMP Event Inventory Diagnostics

- Expanded passive FSMP pre-skinning event diagnostics to record every event, regardless of body name or owner FormID.
- Increased the fixed diagnostic record capacity from 256 to 1024 distinct body identities.
- Callback work remains bounded and allocation-free: fixed-size name copy, atomic record publication, and counters only; formatting and logging remain deferred to the SKSE task.
- Existing target allowlist, mapping, deformation, and vertex writeback behavior are unchanged.
- Diagnostics remain controlled by `[Diagnostics] Enabled=1`.
- This build is intended to determine whether HP2B Mini is reported under another body name or whether no corresponding FSMP event is emitted.
