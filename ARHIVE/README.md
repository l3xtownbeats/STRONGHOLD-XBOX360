# Owner-authorized Stronghold source archives

This folder retains 73 owner-supplied source RAR archives in five separately identified sets:

- `Assets DE.part01.rar` through `part08.rar` - 8 supplemental DE asset-source volumes. RAR5 CRC test and extraction pass (19 files / 558,169,577 bytes), but this is a partial DE installed-data subset.
- `resources.assets.part01.rar` through `part20.rar` - 20 DE texture-stream volumes (482,761,644 stored bytes). RAR5 CRC passes and the archive extracts to `resources.assets.resS` (1,141,102,800 bytes; SHA-256 `b1be1f22cf61a5a1e0a8b7c33d41ad0ab57dba5c5e54f8b1d29581dc3bec9b69`). UnityPy decoded all 19 main BC7 atlas payloads; Xenos conversion and pixel/GM1 semantic checks remain outstanding.
- `Resources.rar` - 1 supplemental Unity built-in resource archive (409,673 bytes); RAR5 CRC passes and it extracts two Unity built-in resource files totaling 5,251,980 bytes.
- `Stronghold HD.part01.rar` through `part23.rar` - 23 HD source volumes.
- `Stronghold HD VIDEO.part01.rar` through `part21.rar` - 21 HD video volumes.

The exact Git blob SHA-1, file mode and byte size of every source archive is pinned in the root `ARHIVE_LOCK.json`. CI verifies this metadata inventory without downloading or unpacking RAR payloads. A successful lock check confirms repository identity and continuity only; the separate DE resource audit validates RAR CRC, extraction, Unity objects and texture stream bounds.

The archives are source inputs for local inspection, reverse engineering and asset extraction. **They are not release assets** and must never be copied into JTAG, GOD/STFS, Aurora or XEX distribution packages. Extracted game assets are staged into a release only after individual selection and validation by the asset manifest.

The supplied `Assets DE` subset still lacks the separate campaign BGM and Russian speech/media depots; see `docs/SOURCE_RESOURCE_MATRIX.md`. The single-file Stronghold HD, Stronghold 2001 and Stronghold DE archives are also available in the user's ChatGPT Library folder `/Stronghold HD/`.
