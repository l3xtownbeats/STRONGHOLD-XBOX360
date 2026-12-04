# Native Russian text intake — Xbox 360

**Status:** the native XEX has bounded readers for Stronghold TEX/MLB and a diagnostic Cyrillic preview path. This is a localization vertical slice, not a fully localized interface or a playable campaign.

## Authoritative runtime source selection

The selected target is the **Stronghold HD data layout**. The original 2001 edition remains a comparison and translation-reference source where needed; it does not replace HD runtime files.

| Role | Resource | Bytes | SHA-256 | Verified content |
|---|---|---:|---|---|
| **Selected HD UI text source** | **HD `data/sh.tex`** | **201,000** | **`d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`** | **249 sections; 2,874 records; 2,861 populated; 13 empty; 2,759 CP1251-widened Russian records across 204 sections** |
| Original UI text reference | Original 2001 `data/sh.tex` | 205,026 | `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110` | 249 sections; 3,178 records; 2,825 records containing native Cyrillic |
| HD MLB base | Stronghold HD `data/stronghold.mlb` | 86,206 | `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401` | 384-record HD layout before Russian overlay |
| Russian MLB translation donor | Original 2001 `data/stronghold.mlb` | 56,454 | `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114` | Reference only; 359 physical records, 176 populated Russian strings |
| **Latest audited Russian HD MLB candidate** | **HD-layout `data/stronghold.mlb` overlay** | **81,526** | **`704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`** | **384 physical records; 209 populated Cyrillic records; 175 empty records; 16 bytes of zero padding; 37,298 UTF-16 code units** |

**Correction (2026-12-05):** an earlier note incorrectly described HD `sh.tex` as English and selected the original edition's `sh.tex` for runtime. The actual user-supplied HD file was checked byte-for-byte: its SHA-256 matches the value above. Its strings are CP1251 bytes widened into 16-bit little-endian words, not ordinary Unicode Cyrillic code points. Independent parsing found 2,874 records, 2,861 populated records, 13 empty records, 2,759 records containing CP1251-decoded Cyrillic and 74,707 Cyrillic code units in 204 sections. Sample values decode as `ßíâ` → `Янв`, `Ôåâ` → `Фев`, and `Òèïû ðåñóðñîâ` → `Типы ресурсов`.

The HD Russian MLB value above is the **latest audited private candidate**, not yet a source-locked CI or physical-console acceptance result. A previous, separately audited 80,842-byte candidate (`daa2951e04dc473d04e17e8f50c5493658c8acd083c70ec291e49bb7312222ed`) is historical and must not silently replace the newer candidate. The 33 HD-only descriptions in the latest candidate still require Russian editorial proofreading and context checks. The private MLB payload itself is not committed to the public repository.

## Native implementation

- `game/tex_reader.c`: indexes the 250 offsets and all 249 physical sections, validates bounds and UTF-16 surrogate pairs, handles the legacy single-NUL ending found in 15 HD sections, detects native UTF-16LE versus CP1251-widened text, and converts lookup results to bounded UTF-8.
- The encoding detector uses a conservative whole-file profile: at least eight records and 32 CP1251 Cyrillic code units, with the CP1251 record count more than four times the native-Unicode Cyrillic count. Native UTF-16 Russian files therefore remain in native UTF-16LE mode.
- `game/locale_runtime.c`: owns the loaded TEX buffer, retains the record index and selected text encoding, and provides allocation-free UTF-8 lookups.
- `game/mlb_reader.c`: derives physical record count from validated 18-byte record headers and UTF-16LE lengths. The first header word (1000) is treated as metadata/upper bound, not as the physical record count. Up to 17 trailing zero-padding bytes are accepted.
- `xbox360/asset_probe.c`: reads `game:/data/sh.tex` and `game:/data/stronghold.mlb` through bounded Xbox `Nt*` file I/O, counts Cyrillic records using the detected HD text encoding, and selects the indexed Main Menu preview when it is Cyrillic.
- `xbox360/main.c`: displays selected UI and mission-text previews and separate Cyrillic status indicators in the diagnostic overlay. This is not yet a call path for the complete menu, HUD, help, or gameplay UI.

All resource bytes are decoded explicitly as little-endian values; the code never casts file buffers to host-endian `uint16_t` on the big-endian Xenon CPU.

## Verification boundary

- The actual HD `sh.tex` was independently checked by SHA-256 and parsed from the user-provided file. Counts and CP1251-decoded samples are recorded above. This byte-level audit is not a GitHub Actions private-source run.
- Host tests use synthetic data. The HD MLB structural regression fixture now models the latest 81,526-byte profile: 384 records, 209 populated Cyrillic records, 175 empty records, 37,298 UTF-16 code units and 16 zero-padding bytes. It is not a byte-for-byte copy of the proprietary source.
- The latest HD MLB candidate's exact bytes still need to be mounted and verified in a source-locked private test. A green synthetic host test does not prove that the private output is mounted or accepted by the XEX.
- The XEX preview does not prove the complete interface is localized or that all mission strings are connected to the correct campaign/game state.

## Remaining localization work

1. Confirm and source-lock the exact 81,526-byte Russian HD MLB candidate; proofread its 33 new HD-only translations against their mission/map context.
2. Validate all HD `sh.tex` section/key mappings against the HD front end and in-game UI. The original 2001 `sh.tex` remains a reference, not the runtime substitute.
3. Bind verified strings to actual menus, HUD, buildings, unit actions, help, campaign briefings, objectives, hints and mission progression; audit every player-facing code literal for untranslated English.
4. Check clipping, line wrapping, Cyrillic glyph coverage and every controller-driven UI state at the target render resolutions.
5. Stage all referenced help illustrations/style/font assets, inspect text baked into image resources, and integrate the native help viewer.
6. Prove voice, subtitles, dialogue and Bink resources separately; do not claim localized speech where no Russian audio exists.
7. Run a real-data Xenia test and then repeat the acceptance path on a physical Xbox 360 Freeboot/RGH console.

**Acceptance boundary:** this change establishes source parsing, CP1251-widened HD UI decoding and diagnostic preview plumbing only. It does not establish complete Russian localization, complete gameplay, all campaigns, save/load, physical-console acceptance, GOD packaging or v1.0 readiness.

The diagnostic startup overlay's sample from `stronghold.mlb` remains labelled `MLB TEXT`, not a mission objective: record-to-campaign semantics remain unproven until mapped against the game code's consumers.

## Runtime-driven Stronghold main-menu text bindings

- The eight front-end button labels are mapped in `game/main_menu_text.c/.h` using the `MAIN_MENU` lookup table in Sourcehold's MIT-licensed `src/GUI/MainMenu.cpp` at revision `779cc325103148eb85f1ae16790c196d50d5059e`.
- The semantic keys cover Exit, Credits, Tutorial, Combat, Economy, Map Editor, Load Game and Settings. Their section/index pairs are recorded in `docs/MAIN_MENU_TEXT_BINDINGS.md`; no proprietary source strings are stored in the repository.
- The XEX resolves all eight labels from the selected HD `game:/data/sh.tex` through the retained locale runtime and passes the resolved UTF-8 values to the existing text renderer.
- Host tests verify all eight source keys, invalid IDs and lookup routing through synthetic UTF-16LE fixture records.
- This remains diagnostic label rendering. It does not implement the original TGX/GM1 menu art, hit regions, animated button states, controller focus, action handlers, dialogs or menu transitions.

## Campaign text resolver

- `game/campaign_text.c/h` maps all 21 military missions to Stronghold `sh.tex` narrative/brief/objective/hint sections identified by the MIT Sourcehold TextSection reference.
- It maps all five economic missions to the shared economic brief section and their five separate hint sections. Unsupported/missing narrative or objective keys return false; no text is synthesized.
- The current XEX diagnostic overlay previews the first stored record of the military mission 1 brief, objectives and hints through `stronghold_campaign_text_get_utf8`.
- Fast Track host tests cover all 21×4 military section selections, all 5×2 economic selections, unsupported keys and locale section-count bounds.
- This proves resource-key resolution only. It does not implement mission progression, trigger state, objective completion, AI or playable campaigns.
