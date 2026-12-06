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

The string at VA `0x00558C64` is exactly `\\Stronghold\\`. Immediately following it in the same `.rdata` region are:

- `Saves\\`
- `Maps\\`

The parent helper `0x00464600` requests CSIDL 5 (Personal / My Documents), then initializes the Stronghold directory object. The returned base is combined with the Stronghold suffix and used for the Saves/Maps children. This is not a generic temp-directory lookup.

## Implemented Freeboot storage policy

The HLE now supports the exact observed request (`0x8005`, all other flags/handles zero) and maps it to:

`Game:\\userdata`

The handler:
1. Requires the exact CSIDL/argument shape; unsupported requests return `E_INVALIDARG`.
2. Checks the XDK-backed `path_exists` callback.
3. If absent, calls the configured `create_directory` callback.
4. Returns S_OK and writes the NUL-terminated guest path only after the directory exists or was created.
5. Converts directory-creation failures to HRESULT_FROM_WIN32; it never reports success for a read-only/unavailable mount.

`Game:\\` resolves to the currently mounted title root on the Freeboot launch device. Therefore, when the title is installed on HDD, the save directory follows that HDD mount; when installed on USB, it follows that USB mount. The original code then appends `\\Stronghold\\`, yielding `Game:\\userdata\\Stronghold\\`, with Saves/Maps below it. Existing Win32 file and directory adapters already restrict title writes to safe `Game:\\` paths.

## Deliberate limitation

This is title-local, per-install storage, **not** an Xbox profile-bound XContent save container. It does not claim per-profile isolation, cloud/profile migration, or a separately selected storage device. The Freeboot HDD/USB behavior depends on the mounted `Game:\\` alias and remains subject to physical-console verification. If the mount is read-only, the HLE returns an HRESULT failure rather than redirecting to another drive or fabricating a path.

## Verification

The exact PE32 executable was re-extracted from the pinned RAR5 archive and SHA-256 rechecked as `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`. The string bytes at VA `0x00558C64`, the call-site argument sequence and signed HRESULT branch were checked against the pinned PCRecomp CFG catalog.

Host tests exercise successful directory creation, reuse of an existing directory, correct guest path bytes/stdcall cleanup, and an access-denied mount failure that leaves the output buffer untouched. These tests do not replace a Freeboot console write/read test.
