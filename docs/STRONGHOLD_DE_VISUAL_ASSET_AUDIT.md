# Stronghold DE visual-source audit and Xbox 360 bake

## Source identity

- User-owned source: `Stronghold DE.rar`
- Archive bytes: 166,014,178
- Archive SHA-256: `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3`
- Extracted inventory: 794 files / 223,897,650 bytes
- Extracted source manifest SHA-256: `c70e71cd69dca69206e1783cec7fe8472ab518e542579f6905a1d5c71596b08a`
- No original archive or extracted source file was modified.

This supplied DE archive is a supplemental visual/help/map corpus, not a complete
replacement for the original HD runtime. It contains 173 MAP files, 212 PNG
files, 405 HTML files, 2 CSS files and 2 TTF files. It contains no executable or
DLL and no replacement for the HD GM1/TGX gameplay banks.

## Runtime-ready DE artwork

Five full-screen images were decoded from the original PNGs with FFmpeg 7.1.5,
downscaled with Lanczos to 1280x720, aspect ratio preserved, and letterboxed
only if needed. Each was encoded as the project's existing SHBE v1 RGBA8 format
(16-byte header + 8-byte dimensions + RGBA pixels), CRC-32 checked and kept
below the runtime's 8 MiB read limit.

| Source | Runtime file | Output bytes | SHA-256 |
|---|---|---:|---|
| `Images/CampaignMap.png` | `data/bake/de-campaign-map-720p.shbe` | 3,686,424 | `fe8ddfe8e982eb0d470972766497296f120f5c7bb4774c19ac133650f2a09c3d` |
| `Images/SiegeTrailMap.png` | `data/bake/de-siege-trail-map-720p.shbe` | 3,686,424 | `85a298f13c4a3aa3d5f17a4b7f0948e0c98b364a986bb0a6d1bc3ca3bbff470b` |
| `Images/SiegeTrailMap2.png` | `data/bake/de-siege-trail-map-2-720p.shbe` | 3,686,424 | `97bf0a348ed4c39e5d27e4ded64839f55c238c5fafd47debbbed937c8c753e89` |
| `Images/victory_banquet.png` | `data/bake/de-victory-banquet-720p.shbe` | 3,686,424 | `424b7ac0e2b15c66b876ac169e5698f97d3af3ec2220576b9fd1369b685530e4` |
| `Images/victory_military_small.png` | `data/bake/de-victory-military-720p.shbe` | 3,686,424 | `7bde5694b1eb09db3f68e356a254713fb219e7bae5149842982828902d88bd99` |

The startup image search order now prefers the optional
`game:/data/bake/de-campaign-map-720p.shbe`. If it is not staged, the
pre-existing Stronghold 1 SHBE fallback chain is unchanged. The other four
DE images are staged for later campaign-transition and victory-screen wiring;
they are not falsely described as active until those original UI states exist.

## Additional DE material retained for later integration

- `StrongholdDE_Logo.png` and `StrongholdSH_Logo.png`: native transparent
  logo art; retained as source PNG for a future composited menu/header layer.
- `RatBig.png`, `WolfBig.png`, `PigBig.png`, `SnakeBig.png`: 800x1200
  character portraits; useful for loading/briefing/character panels, not
  substitutes for animated in-game unit sprites.
- `credits1.png` through `credits8.png`: high-resolution packed sprite-like
  sheets. Retained as reference atlases only. No validated crop coordinates,
  animation frame metadata, or semantic mapping exists, so they are not bound
  to runtime units/buildings.
- 94 unique 256x256 Help illustrations: retained as reference material for a
  future in-game encyclopedia/help viewer.
- 173 DE MAP files: separate scenario corpus. The prior local MAP corpus probe
  validated the format sections/CRCs, but those maps are not silently mixed
  into the original HD campaign order.

## Xbox 360 constraints and honest status

- A single 1280x720 RGBA8 SHBE image is 3.52 MiB of pixel data; load only one
  full-screen DE background at a time and continue using the existing texture
  budget/cleanup path.
- These are presentation backdrops, not Xenos terrain textures, GM1/TGX
  building sprites, tactical maps, or proof of the original game UI.
- The five SHBE files are private user assets and are intentionally not
  committed to public Git. Copy the contents of the pack's `data/bake/`
  directory into the local game data staging tree. The main target will prefer
  the DE campaign backdrop when present.
- The current public distribution packager is binary-diagnostic-only and
  deliberately excludes proprietary game data. No JTAG/GOD or playable gate is
  closed by this visual bake.
