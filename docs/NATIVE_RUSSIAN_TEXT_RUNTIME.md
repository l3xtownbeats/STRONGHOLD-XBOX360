# Native Russian text intake — Xbox 360

**Status:** the native XEX has a bounded source reader for Stronghold TEX/MLB and renders diagnostic Cyrillic previews. This is a localization vertical slice, not a fully localized interface or a playable campaign.

## Authoritative runtime data

The selected target is the **Russian-localized Stronghold HD data layout**. Keep the original Stronghold 2001 files as translation/reference sources where needed; do not replace the HD runtime MLB with the smaller original MLB.

| Role | Resource | Bytes | SHA-256 | Verified content |
|---|---|---:|---|---|
| Russian UI source currently read by the probe | Original 2001 `data/sh.tex` | 205,026 | `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110` | 249 sections, 3,178 records, 2,825 records containing Cyrillic |
| HD MLB base | Stronghold HD `data/stronghold.mlb` | 86,206 | `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401` | 384-record HD layout before Russian overlay |
| Russian text reference | Original 2001 `data/stronghold.mlb` | 56,454 | `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114` | 359 physical records; 176 populated Russian strings |
| **Authoritative Russian HD runtime output** | **`data/stronghold.mlb`** | **80,842** | **`daa2951e04dc473d04e17e8f50c5493658c8acd083c70ec291e49bb7312222ed`** | **384 physical records; 209 populated Cyrillic records; 175 empty records; 16 bytes of HD padding** |

The localized HD output preserves the HD record order, IDs, runtime metadata, empty slots and padding. It transfers 176 Russian strings from the original database by record identity and adds translations for 33 HD-only populated entries. Every one of the 209 non-empty output records contains Cyrillic. The audit is recorded in the user's `MLB_LOCALIZATION_AUDIT.json`; the proprietary MLB files and extracted text are not committed to this public repository.

The original MLB remains a translation/reference source, not the selected runtime file. The HD English `sh.tex` is 201,000 bytes (`d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`) and contains no Cyrillic records; the currently probed Russian UI source is the original 2001 `sh.tex`. Before claiming final HD UI compatibility, every section/key used by the HD front-end and in-game screens still needs alignment validation.

## Native implementation

- `game/tex_reader.c`: indexes the 250 offset entries and 249 physical sections, validates bounds and UTF-16 surrogate pairs, and provides bounded UTF-8 conversion.
- `game/locale_runtime.c`: owns the loaded TEX buffer, keeps its validated section/record index resident, and provides allocation-free UTF-8 lookups.
- `game/mlb_reader.c`: derives physical record count from validated 18-byte record headers and UTF-16LE lengths. The first header word (1000) is treated as metadata/upper bound, not as the physical record count. Up to 17 trailing zero-padding bytes are accepted; the selected HD output has 16.
- `xbox360/asset_probe.c`: reads `game:/data/sh.tex` and `game:/data/stronghold.mlb` through bounded Xbox `Nt*` file I/O, counts Cyrillic records and selects the indexed Main Menu preview when it is Cyrillic.
- `xbox360/main.c`: displays the selected Russian UI and mission text previews and separate Cyrillic status indicators in the diagnostic overlay. This is not yet a call path for the complete menu, HUD, help, or gameplay UI.

The source readers explicitly decode little-endian bytes. They do not cast file buffers to host-endian `uint16_t` on the big-endian Xenon CPU.

## Verification boundary

- Host tests use synthetic data. The HD MLB boundary-profile test now mirrors the audited output shape: 384 records, 209 populated Cyrillic records, 175 empty records, 36,956 UTF-16 code units, 16 zero-padding bytes, and an 80,842-byte total. It is a structural regression fixture, not a byte-for-byte copy of the proprietary source.
- A green synthetic host test does not prove that the private output file is mounted or accepted by the XEX. The current private-source lock is still pending; a private source job must verify the exact SHA-256 values above and parse the actual files before a real-source runtime PASS can be claimed.
- The XEX preview does not prove the complete interface is localized or that all mission strings are connected to the correct campaign/game state.

## Remaining localization work

1. Mount the exact Russian HD MLB output as `game:/data/stronghold.mlb` in the source-locked private test and verify its hash, 384 physical boundaries, 209 populated Russian records and 16-byte tail.
2. Validate the original Russian `sh.tex` section/key mapping against the HD runtime UI. Classify all 353 records that do not currently contain Cyrillic; translate any player-visible English entries rather than treating record-count coverage as full localization.
3. Bind all verified strings to actual menu, HUD, building, unit-action, help, campaign briefing, objective, hint and mission progression states.
4. Check clipping, line wrapping, Cyrillic glyph coverage, focus labels and all controller-driven UI states at the target render resolutions.
5. Run a real-data Xenia test, then repeat the acceptance path on a physical Xbox 360 Freeboot/RGH console.

**Acceptance boundary:** this change establishes source-reader and diagnostic-preview plumbing only. It does not establish complete Russian localization, complete gameplay, all campaigns, save/load, physical-console acceptance, GOD packaging or v1.0 readiness.


The diagnostic startup overlay reads its displayed MLB text sample through `stronghold_mission_text_first_nonempty_record` + `stronghold_mission_text_get_utf8`. The sample is labelled `MLB TEXT`, not a mission objective: record-to-campaign semantics remain unproven until mapped against the original executable's consumers.


## Runtime-driven Stronghold main-menu string keys

- The XEX now looks up `sh.tex` section `STRONGHOLD_TEX_MAIN_MENU` (section ordinal 5) at physical string indices 5 and 15 through the retained locale runtime.
- Those two keys are explicitly used by the MIT Sourcehold reference's `MainMenu.cpp` / `MenuUtils.cpp`; their original bytes remain in the user-installed source file and are converted UTF-16LE → UTF-8 at startup.
- The diagnostic renderer displays the two exact keys as `MAIN MENU[5]` and `MAIN MENU[15]`. It does not invent or hardcode Russian strings.
- This is source-backed UI text lookup/rendering; it is not yet an interactive full front end or proof that every button/mission/HUD string is connected.


## Original campaign text resolver

- `game/campaign_text.c/h` maps all 21 military missions to the exact Stronghold `sh.tex` narrative/brief/objective/hint sections identified by the MIT Sourcehold TextSection reference.
- It maps all five economic missions to the shared economic brief section and their five separate hint sections. Unsupported/missing narrative or objective keys return false; no text is synthesized.
- The current XEX diagnostic overlay previews the first stored record of the original military mission 1 brief, objectives and hints using `stronghold_campaign_text_get_utf8`.
- Fast Track host tests cover all 21×4 military section selections, all 5×2 economic selections, unsupported keys, and locale section-count bounds.
- This proves resource-key resolution only. It does not implement mission progression, trigger state, objectives completion, AI, or playable campaigns.
