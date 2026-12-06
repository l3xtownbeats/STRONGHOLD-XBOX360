# Owner-authorized Stronghold source archives

This folder intentionally retains 44 original source RAR volumes supplied by the project owner:

- `Stronghold HD.part01.rar` … `Stronghold HD.part23.rar` — 23 HD source volumes.
- `Stronghold HD VIDEO.part01.rar` … `Stronghold HD VIDEO.part21.rar` — 21 HD video volumes.

The exact Git blob SHA-1, file mode and byte size of every volume are pinned in the root `ARHIVE_LOCK.json`. CI verifies this inventory without downloading or unpacking the RAR payloads.

These files are source inputs for local inspection, reverse engineering and asset extraction. **They are not release assets** and must never be copied into JTAG, GOD/STFS, Aurora or XEX distribution packages. Extracted game assets are only staged into a release when explicitly selected and validated by the asset manifest.

The single-file Stronghold HD, Stronghold 2001 and Stronghold DE archives are also available in the user's ChatGPT Library folder `/Stronghold HD/`. See `docs/SOURCE_RESOURCE_MATRIX.md` for hashes, inventories, cross-edition comparisons and the Russian V3 runtime text resources.
