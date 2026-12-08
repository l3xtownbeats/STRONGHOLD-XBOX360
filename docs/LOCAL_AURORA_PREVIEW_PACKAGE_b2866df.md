# Local Aurora preview package — b2866df

**Built:** 2026-12-08  
**Source branch/HEAD:** `integration/gamepad-native-v6` / `b2866df01f0863e7ae1ee240044f21aba9200783`

This record describes a local, user-downloadable package assembled from a pinned CI XEX artifact and the user's private Library source archive. The proprietary data package was **not** committed to the public repository or uploaded to GitHub Actions.

## Package identity

| Artifact | Size | SHA-256 |
|---|---:|---|
| `StrongholdHD_Aurora_Preview_RU_b2866df.zip` | 171,894,841 bytes | `1be8a7cb8d6bf1bf249ae672f592e782be7f58194853086a6acc5596e5cbbbb3` |
| `StrongholdHD_Aurora_Data_RU_V3.zip` | 171,562,368 bytes | `861928a877f809f1706ab0315c5132f832e977c8ccc02e5b57392c8a84cf25e4` |
| `StrongholdHD.xex` | 811,008 bytes | `cb8d68ea14dbb8525908b191aa9a51058dd02485cb2939e752eb592e6885653e` |

The combined ZIP has 908 entries and passes `unzip -t`. It contains exactly one `.xex`, includes `data/maps/mission1.map`, and has no PC `.exe` or `.dll` payloads.

## Input verification

- Original `Stronghold HD.rar`: 132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`; archive extraction completed with 918 files and zero errors.
- Mission 1 MAP: 685,750 bytes, SHA-256 `a8bcd312d6ad8ae2f500a1bab1e0f23d3dd1ae81ebe6495112ac8e3c436d3738`.
- Russian V3 `sh.tex`: 201,022 bytes, SHA-256 `f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae`; validator PASS.
- Russian V3 `stronghold.mlb`: 81,526 bytes, SHA-256 `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`; validator PASS.

## Installation layout

Extract the ZIP contents into one Aurora game folder, for example `Hdd1:\\Games\\StrongholdHD\\`. The folder must contain `StrongholdHD.xex` and a sibling `data\\` folder. Add/scan the folder in Aurora and launch `StrongholdHD.xex`. This is a folder install, not a GOD/Container package.

## Acceptance boundary

- CI GATE-A on HEAD `b2866df`: XEX2 build and structural/retail check PASS.
- CI Xenia Canary exact-XEX run: `TITLE_START` observed for the same XEX SHA; the CI run had no private game data mounted, so the guest log recorded `MISSION1_MAP_ROUTE=UNAVAILABLE`.
- The local combined ZIP includes the exact Mission 1 MAP and validated Russian text resources, but **this exact XEX + data combination has not yet been executed in Xenia or on a physical Xbox 360**.
- The production CMake target remains a native Mission 1 map/text preview scaffold. It does not execute the original PC PE32 engine or a complete native RTS simulation.
- The source archive has no complete `fx` folder or BINK video set. The package does not invent these files; the asset probe's complete-core readiness condition therefore remains unmet.
- Gamepad focus/camera preview controls are implemented, but unit selection, placement, economy, AI, combat, campaign flow, saves, complete sound/video and physical 1080p/60 acceptance remain open.

This artifact is suitable for an RGH/JTAG/Aurora **preview test**, not as a completed or final playable game release.
