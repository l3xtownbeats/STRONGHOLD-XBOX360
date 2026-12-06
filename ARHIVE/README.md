# Owner-authorized Stronghold source archives

This folder retains 52 owner-supplied source RAR volumes in three separately identified sets:

- `Assets DE.part01.rar` … `Assets DE.part08.rar` — 8 supplemental DE asset-source volumes. RAR5 CRC test and extraction pass (19 files / 558,169,577 bytes), but this is a partial DE installed-data subset: the 1.06 GiB `resources.assets.resS`, full Music folder and DE WebM media are absent.
- `Stronghold HD.part01.rar` … `Stronghold HD.part23.rar` — 23 HD source volumes.
- `Stronghold HD VIDEO.part01.rar` … `Stronghold HD VIDEO.part21.rar` — 21 HD video volumes.

The exact Git blob SHA-1, file mode and byte size of every volume are pinned in the root `ARHIVE_LOCK.json`. CI verifies this metadata inventory without downloading or unpacking the RAR payloads. A successful lock check confirms repository identity and continuity only; it does not certify RAR CRCs, extraction, formats or game compatibility.

The `Assets DE` subset is not a complete DE installation and cannot yet provide the main atlas pixels or full BGM/voice libraries; see `docs/SOURCE_RESOURCE_MATRIX.md` for the exact missing owner-source paths. The archives are source inputs for local inspection, reverse engineering and asset extraction. **They are not release assets** and must never be copied into JTAG, GOD/STFS, Aurora or XEX distribution packages. Extracted game assets are staged into a release only after individual selection and validation by the asset manifest.

The single-file Stronghold HD, Stronghold 2001 and Stronghold DE archives are also available in the user's ChatGPT Library folder `/Stronghold HD/`. See `docs/SOURCE_RESOURCE_MATRIX.md` for verified source hashes, inventories, cross-edition comparisons and the Russian V3 runtime text resources.
