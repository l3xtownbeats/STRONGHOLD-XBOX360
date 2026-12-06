# Stronghold HD 1.11 — SHGetFolderPathA save-path contract

Date: 2026-12-06  
Source PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
Evidence: exact `.rdata` strings and CFG instruction blocks for `0x00464520` / `0x00464600`.

## Exact API call

The PE32 function `0x00464520` calls `SHGetFolderPathA` at `0x0046454F` with the five stdcall arguments:

- `hwndOwner = NULL`
- `nFolder = CSIDL_PERSONAL | CSIDL_FLAG_CREATE = 0x8005`
- `hToken = NULL`
- `dwFlags = 0`
- `pszPath = &local_path_buffer`

The API result is tested as a signed HRESULT. A negative HRESULT returns false from the wrapper; a nonnegative result proceeds to use the returned path. An adapter must therefore populate a valid, NUL-terminated guest ANSI path before returning success.

## Exact path suffixes in the PE

The string at VA `0x00558C64` is exactly `\\Stronghold\\`. Immediately following it in the same `.rdata` region are the strings:

- `Saves\\`
- `Maps\\`

The parent helper `0x00464600` requests CSIDL 5 (Personal / My Documents), then initializes the Stronghold directory object. The resulting path is used to construct the Stronghold data directory and its Saves/Maps children. This is not a generic temp-directory lookup.

## Xbox storage implication

Returning S_OK with an empty string, a fabricated Windows profile path, or a guessed `Hdd:\\` directory would be incorrect. The adapter needs a real Xbox 360 persistent-storage contract:

1. Select/resolve the user storage device and profile context.
2. Create or open a title-owned save container with the XDK content APIs (or a documented Freeboot filesystem path policy).
3. Return the resulting mounted guest-visible path in the PE32 buffer.
4. Ensure the caller's subsequent directory creation and file APIs operate on the same mount.
5. Preserve a deterministic fallback to USB only when the requested/default device is unavailable, without silently redirecting an existing save.

The project has not yet implemented this content-container lifecycle. Therefore `SHGetFolderPathA` remains unresolved rather than being bound to a false-success stub.

## Verification

The source executable was re-extracted from the exact pinned RAR5 archive and its SHA-256 rechecked as `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`. The string bytes at VA `0x00558C64` were read from the PE `.rdata` section; the call-site argument sequence and signed HRESULT branch were checked against the pinned PCRecomp CFG catalog.

No storage container was created and no Xbox filesystem path was runtime-tested.
