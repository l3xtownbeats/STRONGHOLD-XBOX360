# R2.15 — Runtime PE load orchestration and unresolved-import audit (2026-12-05)

The composed HLE runtime now exposes two top-level PE workflows:

- `stronghold_win32_hle_runtime_load_image` maps/reserves a PE32 image through the existing bounded loader and binds it against the runtime's 33 explicit exports. If imports are unresolved, the loader's documented staged behavior retains the mapped image and reservation so the caller can inspect and retry without remapping.
- `stronghold_win32_hle_runtime_audit_image_imports` collects the mapped image's bounded import directory, audits every import against the runtime table, returns every unresolved descriptor into caller-owned storage, and reports the required count when the output buffer is too small. Temporary import storage is freed on every exit path.

The runtime test also verifies that the current export table reports unresolved USER32 named imports and Kernel32 ordinal imports distinctly. The existing import-audit unit tests cover multi-result output and undersized buffers.

This is orchestration and diagnostics only. The actual Stronghold HD executable has not yet been demonstrated to load: the real executable's complete import table, TLS/SEH setup, Win32 subsystems, x86 instruction coverage, and game startup remain outstanding.
