# Russian HD text runtime integration — Xenon branch

**Date:** 2026-12-05  
**Branch:** `integration/gamepad-native-v6`  
**Scope:** integrate the already-reviewed Russian HD text readers into the active Xbox 360 CMake/XEX target. This is an incremental port milestone, not a claim that the complete Stronghold game is playable.

## Verified runtime inputs

| File | Bytes | SHA-256 |
|---|---:|---|
| HD `data/sh.tex` | 201,000 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` |
| Russian HD-layout `data/stronghold.mlb` | 81,526 | `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55` |

The selected `sh.tex` contains 249 physical sections and 2,874 records (2,861 non-empty); the validated parser detects 2,759 Cyrillic records under the source's CP1251-widened/UTF-16LE representation. The selected `stronghold.mlb` contains 384 physical records, including 209 non-empty Cyrillic records and 175 empty records. The resource payloads remain in the private asset staging flow and are not copied into this public source tree.

## Code now linked into the Xenon title target

The following portable C modules are in `xbox360/CMakeLists.txt`:

- `game/mlb_reader.c` and `game/mission_text_runtime.c` — bounded MLB record parsing and UTF-8 lookup.
- `game/text_encoding.c` — explicit encoding conversions.
- `game/tex_reader.c`, `game/tex_sections.h`, `game/locale_runtime.c` — bounded TEX section/record indexing and Cyrillic-aware UTF-8 lookup.
- `game/campaign_text.c`, `game/main_menu_text.c`, `game/dialog_text.c` — semantic section/index bindings.

At XEX startup, `xbox360/main.c` attempts to open the actual `game:/data/sh.tex` and `game:/data/stronghold.mlb` files, builds a small Russian main-menu label preview and one mission-text sample, logs exact record/Cyrillic counts, and adds the samples to the existing diagnostic render overlay. Owned buffers are released on normal shutdown. Failed opens leave the caller responsible for freeing the buffer.

## Regression coverage

Fast Track now compiles/runs host tests for:

- MLB reader and mission-text runtime;
- TEX reader and locale runtime;
- campaign section bindings;
- main-menu text bindings;
- dialog text bindings.

These host tests verify parsers, bounds checks, record counts, encoding and key lookups. They do **not** prove that all gameplay/UI text is rendered in the original interactive game menu.

## Remaining release blockers

1. The current production XEX remains the native Xenos asset/MAP diagnostic renderer. The original PC PE32/i386 game is not yet bootstrapped through a complete x86-to-PowerPC execution layer.
2. The Russian text runtime is loaded and sampled by the native title, but campaign, briefing, help, building, unit, tooltip and dialog drawing still need connection to actual gameplay UI states.
3. Controller-driven RTS actions must be connected to recovered game/world operations; the present viewer controls are not proof of full playable controller support.
4. The complete target still needs successful Fast Track/XEX2, Xenia runtime and physical RGH/JTAG console acceptance. 1080p and 60 FPS remain performance targets, not verified capabilities.

## Provenance

The portable text/section reference modules are covered by the MIT Sourcehold attribution in `THIRD_PARTY_NOTICES.md`. The proprietary runtime files are user-supplied game assets; no proprietary resource bytes are committed here.
