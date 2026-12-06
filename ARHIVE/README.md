# Owner-authorized Stronghold source archives

This folder retains 72 owner-supplied source RAR volumes in four separately identified sets:

- `Assets DE.part01.rar` through `part08.rar` - 8 supplemental DE asset-source volumes. RAR5 CRC test and extraction pass (19 files / 558,169,577 bytes), but this is a partial DE installed-data subset.
- `resources.assets.part01.rar` through `part20.rar` - 20 candidate DE texture-stream volumes (482,761,644 stored bytes; all part numbers 01-20 present). The set is newly registered; RAR CRC and extraction are pending. Its expected purpose is to supply the Unity sidecar required by the main DE BC7 atlases, but the extracted filename/content is not yet confirmed.
- `Stronghold HD.part01.rar` through `part23.rar` - 23 HD source volumes.
- `Stronghold HD VIDEO.part01.rar` through `part21.rar` - 21 HD video volumes.

The exact Git blob SHA-1, file mode and byte size of every volume are pinned in the root `ARHIVE_LOCK.json`. CI verifies this metadata inventory without downloading or unpacking the RAR payloads. A successful lock check confirms repository identity and continuity only; it does not certify RAR CRCs, extraction, formats or game compatibility.

The archives are source inputs for local inspection, reverse engineering and asset extraction. **They are not release assets** and must never be copied into JTAG, GOD/STFS, Aurora or XEX distribution packages. Extracted game assets are staged into a release only after individual selection and validation by the asset manifest.

The `Assets DE` subset is not a complete DE installation and does not contain the full main atlas sidecar or campaign BGM/Russian speech libraries; see `docs/SOURCE_RESOURCE_MATRIX.md` for verified missing-source paths and the pending texture-stream intake. The single-file Stronghold HD, Stronghold 2001 and Stronghold DE archives are also available in the user's ChatGPT Library folder `/Stronghold HD/`.
