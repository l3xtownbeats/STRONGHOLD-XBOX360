# Quality add-ons intake and compatibility ledger

Purpose: keep optional community content separate from the complete Stronghold 2001 base. No add-on is included in D1/D2 until its source, malware scan, SHA-256 manifest, format compatibility and non-destructive overlay behavior are verified.

## Candidate: Stronghold HD Winter Mod 1.1

- User-library source: Stronghold HD Winter Mod 1.1.zip.
- Size: 135,280,446 bytes.
- SHA-256: `7de562e6335b068563abd7663bc0b7235236223497d42f2929dd023795dc1874`.
- Container integrity: Python ZIP `testzip()` PASS; 1,391 entries; 254,150,804 bytes uncompressed; 1,024 TGX and 360 GM1 resources.
- Included layout: separate `Backup files/` and `Winter mod files/` trees, each with `gm/` and `gfx/` payloads. The archive README explicitly instructs replacing those folders in a Stronghold HD installation.
- Upstream identification: Steam Community labels this item “Stronghold HD - Winter Mod v1.1” and its installation instructions replace the game's GM/GFX folders. Stronghold HD is the enhanced 2012 version; it is not the original 2001 executable/runtime.
- Malware scan: NOT PERFORMED in the current local runtime. The archive was inspected as a ZIP and not extracted into a game tree or used in a bake.
- Stronghold 2001 compatibility: NOT PROVEN. Matching GM1/TGX file extensions alone do not prove compatibility of all image types, animation registries, offsets, palette tables or EXE consumers.
- Q2 disposition: NOT INCLUDED. The supplied mod is a replacement package, not an add-only overlay, and its own readme targets Stronghold HD. It must not replace original Stronghold 2001 assets or be added to D1/D2 until every changed resource is independently checked and the implementation can load it as an optional overlay while retaining the original resource.

References:
- Steam Community mod description and installation instructions: https://steamcommunity.com/sharedfiles/filedetails/?id=3119748965
- PCGamingWiki version distinction (Stronghold HD is the 2012 enhanced version): https://www.pcgamingwiki.com/wiki/Stronghold_%282001%29
- RTS Museum's GM1/TGX format notes for Stronghold and Stronghold Crusader HD: https://www.rtsmuseum.com/docs/en/stronghold-formats

## Candidate: Streaming Assets.rar

- User-library source: Streaming Assets.rar.
- Size: 8,254,261 bytes.
- SHA-256: `35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4`.
- Container identification: RAR5.
- Malware scan, archive integrity, member inventory, license and game-version provenance: NOT PERFORMED.
- Q2 disposition: PENDING; not extracted, not baked, not included.

## Inclusion contract

1. Source is tied to a named author/version/source URL or an immutable owner-provided source commit.
2. A SHA-256 manifest is verified before any member is used; downloaded archives and extracted files are malware-scanned before extraction/use.
3. The add-on is stored separately from the original base and cannot overwrite required original files.
4. Every GM1/TGX/MAP/BIN/BINK/audio member is type-checked against the current decoder and a complete manifest. Format extension alone is not compatibility evidence.
5. Original game behavior, campaign content, balances, AI, audio and videos remain available and unchanged when the add-on is disabled.
6. The add-on is enabled only through an explicit optional content profile; the default v1.0 profile remains original Stronghold 2001.

Current state: 0 add-ons approved for v1.0. The winter pack is a Stronghold HD replacement candidate, not an accepted Stronghold 2001 additive mod.