# Runtime GM1 terrain asset loading — 2026-12-05

## What changed

The normal Xbox title now enumerates original `.gm1` files in `game:/data/gm` using the existing xboxkrnl `NtQueryDirectoryFile` platform layer. The visitor rejects directories and non-GM1 names, converts the NT UTF-16 filename to bounded ASCII, and passes a full game path to a caller-supplied decoder callback.

The title's startup atlas loader now:
1. Tries each GM1 file in the original `data/gm` directory.
2. Uses the bounded GM1 parser to accept only type-3 terrain tile files.
3. Decodes the original 30×16 RGB555 diamond tiles.
4. Packs them into a 32-column RGBA atlas (maximum 2,048 tiles / 960×1,024).
5. Uploads the result through the existing budget-accounted Xenos texture path.
6. Falls back to the existing offline SHBE atlas only when no valid runtime GM1 terrain set can be loaded.

This is a real runtime asset path; the SHBE bake is no longer the only way to display terrain tile artwork.

## Safety and memory

- Whole-file reads are capped at the existing 8 MiB platform read limit.
- GM1 parser validates entry count, entry offsets/sizes and type before decoding.
- Runtime tile count is capped at 2,048.
- Atlas dimensions are fixed by the 32-column layout and remain below Xenos texture limits.
- CPU source buffers and decoded tile buffers are released after upload.
- Xenos texture allocation continues through the existing runtime texture budget.

## Validation

The host regression suite includes a synthetic one-entry GM1 type-3 fixture verifying the diamond row mask, RGB555 conversion and opaque alpha. This validates the parser contract, not the contents of a user's installation. Physical console validation still requires the original Stronghold 1 files in `game:/data/g`.

## Explicit remaining boundary

The loaded atlas is an asset diagnostic/viewer path. MAP section semantics and the authoritative MAP tile-ID → GM1 file/entry mapping are still unresolved. The current map preview does not use this atlas to paint the 80,400 map positions. Do not treat the atlas display as a completed terrain/gameplay renderer.
