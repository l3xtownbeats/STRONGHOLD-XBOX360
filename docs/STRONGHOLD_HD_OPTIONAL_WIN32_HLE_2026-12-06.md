# Stronghold HD 1.11 — optional Win32 service fallback audit

Date: 2026-12-06  
Source PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
Evidence: exact PE32 IAT references, `.rdata` strings, and PCRecomp CFG instruction blocks.

## Common Dialog — explicit cancel mode

The PE calls `GetOpenFileNameA` from four wrapper functions:
- `0x0045F920` → IAT call at `0x0045F94A`
- `0x0045F960` → IAT call at `0x0045F98A`
- `0x0045F9E0` → IAT call at `0x0045FA0A`

It calls `GetSaveFileNameA` from `0x0045F9A0` at `0x0045F9CA`. Each wrapper passes an OPENFILENAME-like guest structure and normalizes the BOOL return to a C-style 0/1 result. The Xbox fallback returns FALSE, representing a cancelled/unavailable file picker. It does not fabricate a path or write a selected filename.

## ADVAPI32 — optional GameSpy Arcade install lookup

Function `0x0046AF10` calls:
- `RegOpenKeyExA` at `0x0046AF3E` with `HKEY_CURRENT_USER` (`0x80000001`), subkey VA `0x00559408`, options 0, access mask `0x20019`, and an output HKEY pointer.
- The exact subkey string at `0x00559408` is `Software\\GameSpy\\GameSpy Arcade`.
- The exact value name at `0x00559400` is `InstDir`.
- If open succeeds, the code calls `RegQueryValueExA` at `0x0046AF6A`, then `RegCloseKey` at `0x0046AF77`.

The RegOpenKeyExA return is tested immediately; any nonzero status exits the helper. Therefore returning `ERROR_FILE_NOT_FOUND` (2) and clearing the output HKEY follows the observed optional-feature failure branch. The adapter does not invent an install directory. Defensive query calls also return `ERROR_FILE_NOT_FOUND` and clear output metadata; close reports `ERROR_INVALID_HANDLE` (6).

## ShellExecuteA — no external process launch

The PE has a late ShellExecuteA call at `0x005311C1` from the shutdown/error path. The adapter returns `SE_ERR_FNF` (2), a documented failure result, and never starts a host process or browser. The caller does not branch on the return value in this block.

## CoUninitialize — balanced COM count

The executable calls a wrapper at `0x004587E0`, which tail-jumps to `CoUninitialize` through IAT VA `0x00552310`. The existing offline `CoInitialize` adapter maintains a per-thread initialization count and returns S_OK/S_FALSE. The new `CoUninitialize` adapter decrements that count when nonzero and preserves stdcall stack cleanup.

## Validation scope

All seven decorated/imported names are bound to explicit no-dialog/no-registry/no-shell/COM-balance handlers. Host tests verify:
- both Common Dialog APIs return FALSE with correct stdcall cleanup;
- RegOpenKeyExA returns ERROR_FILE_NOT_FOUND and clears the output HKEY;
- RegQueryValueExA clears type/size outputs and returns ERROR_FILE_NOT_FOUND;
- RegCloseKey reports ERROR_INVALID_HANDLE;
- ShellExecuteA returns SE_ERR_FNF;
- CoUninitialize decrements the per-thread COM count and returns with the correct stack state.

These are host ABI tests, not evidence that the full original WinMain path executes. The remaining unresolved original imports are `KERNEL32!RaiseException`, `KERNEL32!RtlUnwind`, and `SHFOLDER!SHGetFolderPathA`. The latter requires a real XDK title/user storage path and remains unbound.
