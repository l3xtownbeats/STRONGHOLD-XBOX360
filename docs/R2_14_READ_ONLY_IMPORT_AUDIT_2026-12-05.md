# R2.14 — Read-only unresolved PE import audit (2026-12-05)

Added `stronghold_win32_audit_pe_imports`, a non-mutating import-table audit. It validates descriptor structure, enumerates every unresolved named or ordinal import, copies descriptors into a caller-owned bounded array, and reports the required count. If the caller's buffer is too small it returns `STRONGHOLD_WIN32_IMPORT_FULL` while still reporting the complete required count. It never writes guest IAT memory.

Regression coverage verifies a complete unresolved descriptor is returned, a zero-capacity output buffer reports the required count, and the existing transactional binder still refuses to patch any IAT slot when imports are unresolved.

This provides a reusable diagnostic primitive for the locked PE32 image; it does not itself claim that the executable's full import list has been audited or resolved.
