# REV.76 — Streaming Assets help/localization intake

**Date:** 2026-12-04  
**Source:** user-provided `Streaming Assets.rar`  
**Archive SHA-256:** `35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4`  
**Archive size:** `8,254,261` bytes

## Extraction

RAR5 archive inspection and extraction completed with no read or size errors:

- 374 archive entries; 368 files.
- 9,106,084 uncompressed bytes.
- 270 HTML pages: 135 Russian + 135 English, paired by identical filenames.
- 96 PNG records, including one duplicate `contents01_contents.png` present at two paths with identical SHA-256.
- One CSS stylesheet and one Junicode Two Beta Medium TTF font.

## Normalized private help pack

The private source root now has `reference/help/`:

- `ru/`: 135 Russian pages.
- `en/`: 135 English pages.
- `shared/Images/`: 98 PNGs (95 unique supplied images plus three restored credit images decoded from already-present original TGX resources).
- `shared/style/`: original help CSS and Junicode font.
- `help_catalog.json`: paired titles, extracted text, page links, image references, and source/normalized HTML SHA-256 values.
- `INTAKE_REPORT.json`: machine-readable validation results.

Three image references absent from the supplied PNG folder were rebuilt offline from existing TGX inputs using the pinned MIT TGX reference token rules:
`front_firefly_logo.tgx`, `Bink256.tgx`, and `miles.tgx`. This was a host-side reference export only; no game binary or source TGX was changed.

## Link and provenance audit

- All normalized Russian and English local page links resolve.
- All normalized HTML image references resolve.
- CSS font reference resolves.
- One broken English page link (`st25_tunnelers_guild.html`) was corrected to the existing `st25_tunnellers_guild.html`.
- Nine unique image filenames with case/spacing differences were normalized.
- 93 of 95 supplied help PNGs have a corresponding TGX filename cross-reference (92 normalized stem matches plus one known `ST50_Tunnel_Entrance` / `ST50_Tunnel_Enterance` spelling alias). This is filename evidence only, not a pixel-differential claim. `patrolling_units.png` and `waypoint_units.png` have no direct TGX stem match.
- Font licensing was not established from the supplied archive; all help source files remain private.

## Integration boundary

This is supplemental, paired Russian/English help and localization content. The current XEX repository has no verified HTML help renderer, so these pages are **not yet wired into the Xbox runtime** and no in-game Help UI is claimed. The catalog is prepared for a later native help-panel/content integration. No original game assets or archives were added to this public evidence branch.

## Updated private-source manifest

- Entries: `1,211`
- SHA-256: `fd268bdb0ba8252c0207dca64b9e5cc94e8712ca67472ec12ac25a766060a3b6`
- Private source bundle V2 SHA-256: `752bba22cf8c8e9a95affe750dd31747012a874afa24d3a4323fa040cd637579`
