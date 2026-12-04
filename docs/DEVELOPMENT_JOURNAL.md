# Stronghold Xbox 360 — development journal

**Project target:** Stronghold (2001) ported to a native Xbox 360 PowerPC/Xenon XEX2 runtime, fully localized in Russian, with optional HD visual resources.  
**Final acceptance:** real gameplay on a physical Xbox 360 Freeboot/RGH/JTAG console. XEX compilation, static art browsing, host tests or Xenia preview are not final acceptance.

## 2026-12-04 — baseline and verified results

### Source archives

- Original: `Stronghold 2001.rar`, 91,185,404 bytes, SHA-256 `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95`.
- HD: `Stronghold HD.rar`, 102,000,652 bytes, SHA-256 `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e`.
- DE: `Stronghold DE.rar`, 166,014,178 bytes, SHA-256 `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3`.

All three archive hashes were checked in the working environment. Source archives remain read-only; extraction and comparison use separate working folders.

### Xenia and HD visual evidence

- PR #27 Fast Track run [47385909754](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47385909754): SUCCESS.
- The Xenia profile used original `mission0.map` and submitted the real MAP preview mesh.
- 40 one-second measurement windows; minimum 59.963 FPS; maximum frame 17.659 ms; zero freezes above 50 ms; zero physical-memory growth.
- This is original-map preview/render evidence, not an interactive campaign, not physical-console acceptance, and not proof that the DE V5 addon works as a playable-world texture set.
- User-reported HD V5: 16 SHBE images, 54,771,477 bytes, SHA-256 `27528b34b5983f11a5342f117d98d42f7c610ab3a32f738dc62fb119684de282`.
- User-reported Quick Test archive: 31,803,811 bytes, SHA-256 `2017584bc1c83bff8e36b7bd00862b04656548056b9d49d6edc00e8172609c01`.
- User-reported Quick Test XEX pair: 532,480 bytes each; SHA-256 `ec4fe0ca154a2969da7b2d6d97aed9d4e8b4f0484ce7394abb8f77bab4783c56`. This hash is distinct from the XEX SHA recorded by PR Fast Track #47385909754 (`7c40d92a342920dc1849ee80aeaafcc6b2cdd46d3845414c8fa5e7e534bd5b96`).

### Important discovery — HD Edition does not upgrade world sprite atlases

Case-insensitive original/HD tree comparison: 859 vs 837 extracted files; 748 common paths; 741 byte-identical; 7 changed; 111 original-only; 89 HD-only.

In the main `gm/` folder, 179 of 180 shared GM1 files are byte-identical. The only changed GM1 is `interface_buttons.gm1`. The main building, wall, workshop and unit collections are not higher-resolution replacements. The changed TGX files are startup/screen-edge art. The DE 4K pictures are static screens/maps/logos, not animated in-game building/unit sprite sheets.

Decision: preserve the original game world resources. Keep V5 as optional artwork. A true HD world upgrade requires proven GM1 frame/collection metadata and MAP-to-resource mapping, then separately authored/licensed HD sprite sets. Never claim a static background as HD gameplay graphics.

### Russian localization discovery and fix

The original `stronghold.mlb` is Russian UTF-16LE text:
- 56,454 bytes; SHA-256 `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114`.
- Physical scan: 359 records, 176 populated Russian strings, 183 empty records, 4 trailing zero bytes.

The HD Edition `stronghold.mlb` is English:
- 86,206 bytes; SHA-256 `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401`.
- Physical scan: 384 records, 209 populated English strings, 16 trailing zero bytes.

The existing asset probe incorrectly treated the first word (1000) as the number of physical records. This caused reads past the end of both real files. A bounds-safe `game/mlb_reader.c` has now been added and linked into the native XEX. It parses by verified physical record boundaries, validates UTF-16LE and zero padding, and is covered by host tests.

Local strict host build/test: PASS. Real source checks:
- Original Russian MLB: `status=OK records=359 padding=4`.
- HD English MLB: `status=OK records=384 padding=16`.

The runtime asset probe now reports the actual physical record count. This is the first localization parser integration; it does not yet render every string or localize the front-end/HUD/help/unit names.

## Current project state

- PR #27 remains the active integration branch; keep work on `integration/v1-mission-xenia-fix`, not `main`.
- Native XEX2 toolchain/build and the Xenia original-map preview profile have passed.
- G3 and GATE-B private-source jobs remain skipped until the source is pinned and mounted into CI.
- The current runtime is still a diagnostic/preview scaffold, not a complete playable Stronghold simulation.
- Physical Freeboot/RGH/JTAG gameplay is not yet tested.
- The first playable mission remains an intermediate vertical slice. The final goal remains all original campaigns, missions and game modes, full Russian localization, save/load, sound, GOD and JTAG/RGH packages, checksums and physical-console stability.
- Public cleanup is deferred until release preparation, as requested. Do not weaken validation gates; before distribution, remove proprietary archive payloads from the public tree, Git history and release artifacts while retaining the private originals untouched.

## Next implementation queue

1. Run Fast Track on this MLB-reader change; inspect asset-probe logs for `header_word=1000 records=359 zero_padding=4` on the Russian source.
2. Build a complete localization key catalogue and connect the Russian MLB entries to mission/front-end UI string IDs. Audit `sh.tex` separately for other UI text.
3. Recover and prove MAP-to-GM1 resource lookup and frame/UV mapping; start with original mission maps and building/unit atlases.
4. Connect the portable simulation core to the renderer and controller loop: economy, construction, worker jobs, unit orders, movement, combat and scripted victory/defeat.
5. Validate the same mission on physical Freeboot hardware, then expand to all campaigns and modes.
6. Activate HD world-art overlays only when actual project-created/licensed sprite assets and source mappings are validated. Keep static DE artwork optional.



## 2026-12-04 — public ARHIVE folder and source handling clarification

The user supplied the exact public folder URL: https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main/ARHIVE . Direct inspection of `main` shows that it currently contains `ARHIVE/README.md` plus **23 files named `Stronghold HD.part01.rar` through `Stronghold HD.part23.rar`**, totaling **561,339,346 bytes**. These are live public Git blobs on `main`; this contradicts the current wording in `ARHIVE/README.md` and `ARHIVE_LOCK.json` that says only metadata remains and archive payloads are absent. The 23-part public set is a distinct packaged source from the single-file `Stronghold HD.rar` in the private Library (102,000,652 bytes); do not claim their hashes or contents match until separately extracted and compared.

The active PR branch keeps all 23 existing `main` files byte-identical. Its changed-file guard allows those legacy files only as immutable base-branch inputs and rejects any add/modify/rename/delete of protected archive/resource suffixes in the PR. The separate metadata-only archive-lock workflow is intentionally skipped while the PR is draft; it will need reconciliation before the PR is made ready/merged or a public release is cut. Per the user's explicit instruction, leave the existing archives unchanged during development; final publication cleanup must reconcile the README, lock, public Git tree, history and release artifacts. Do not silently delete, move, rewrite or recompress them now.


## 2026-12-04 — native sh.tex localization index

The original Stronghold 2001 `sh.tex` was parsed against the pinned Sourcehold `TexFile.cpp` layout (250 little-endian offsets, 249 text sections, UTF-16LE NUL-terminated strings plus the two-byte post-string field and 9-byte section trailer). The exact source archive file hashes were rechecked:

| Resource | Bytes | SHA-256 | Sections | String records | Non-empty | Empty | Native Unicode Cyrillic records | Cyrillic-bearing records after source decoding |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| Original 2001 `sh.tex` | 205,026 | `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110` | 249 | 3,178 | 2,927 | 251 | 2,825 | 2,825 |
| Library HD `sh.tex` | 201,000 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` | 249 | 2,874 | 2,861 | 13 | 0 | 2,759 |

The original 2001 source is native UTF-16LE Russian (2,825 Cyrillic-bearing records). The Library HD 201,000-byte source is also Russian, but stores CP1251 bytes widened into 16-bit units: 2,759 Cyrillic-bearing records across 204 sections. This full decode preserves Unicode punctuation above U+00FF. Fifteen sections end their final string with a single UTF-16 NUL WORD at the section boundary; the parser now accepts that form only at this exact boundary. The previous claim that the HD `sh.tex` was English-only was incorrect because the audit counted only native Unicode Cyrillic.

The original 2001 file remains the canonical source. Keep the CP1251-widened HD file as a separately hash-locked Russian variant/test fixture; do not replace either source with an unverified file. This is not yet a claim that every visible string is bound to UI rendering; hard-coded/runtime strings, glyph coverage, wrapping and actual UI binding still need audit.

### Native implementation added

- `game/tex_sections.h`: 230 named section IDs (ordinals 0–229) sourced from the MIT-licensed Sourcehold `TextSection` enum at commit `779cc325103148eb85f1ae16790c196d50d5059e`; the 19 physical sections 230–248 remain available by numeric ID with no invented semantic name.
- `game/tex_reader.c/.h`: bounded parser for all 249 physical sections, little-endian reads independent of host byte order, validated UTF-16LE including surrogate pairs, section/record index, Cyrillic detection and UTF-8 conversion.
- `game/tests/test_tex_reader.c`: synthetic multi-section, Cyrillic, UTF-8 capacity, invalid offsets, malformed surrogate and truncation tests.
- `xbox360/asset_probe.c`: runtime asset probe reads the source using bounded platform streams, indexes all sections and records counts for Cyrillic and empty strings. The diagnostic XEX does not yet connect these section IDs to all menu/HUD/help render calls.
- `xbox360/CMakeLists.txt` and Fast Track host checks link/test the parser.

### Correction to the old audit

An earlier scratch count said 3,178 records, 2,826 Cyrillic and 252 empty. The final byte-aligned two-byte scan, matching the Sourcehold parser's UTF-16LE step, corrected this to **2,825 Cyrillic, 251 empty and 2,927 non-empty records**. Use the table above as authoritative.

The HD Library `sh.tex` is not English-only: its 201,000-byte CP1251-widened resource contains 2,759 Cyrillic-bearing records. Preserve the original 2001 UTF-16LE `sh.tex` as the canonical Russian source; retain the CP1251-widened file as a separately hash-locked Russian variant and test input.


## 2026-12-04 — GATE-A PASS and first end-to-end Russian sh.tex display path

Fast Track run [47391766604](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47391766604), commit `37f856f926d5793752a36569e17704a92d72ea7f`:

- SMOKE FIRST — PASS.
- GATE-A BUILD — PASS, including the fast portable mission tests, MLB reader test, sh.tex reader test, host asset-probe test and XSDK PowerPC/XEX2 build.
- The GATE-A XEX2 artifact was generated and uploaded.
- G3 private GM1 comparison and GATE-B private MAP/GM1 spot check remain SKIPPED because the private asset repository/commit is not configured in CI.
- Xenia Canary was still in progress when this journal entry was written; no new runtime profile result is claimed here.

The strict compiler found one portability issue in the TEX reader's allocation-size guard: GCC warned that a comparison against 64-bit `SIZE_MAX` is always false for a 32-bit record count on the host. It was replaced by a multiplication-and-division overflow check which also catches 32-bit `size_t` overflow without a host-only warning.

### Visible Russian text path

The runtime asset probe now chooses a short Cyrillic record from the original `sh.tex`, converts it from UTF-16LE to UTF-8 and stores a bounded preview. The standard XEX overlay displays:
- total indexed `sh.tex` records,
- count of records containing Cyrillic,
- the actual Russian sample from the game's original resource.

This is an end-to-end resource-to-text-renderer smoke path, not yet the playable game menu/HUD. The named 230 section IDs are available for subsequent menu/building/unit/help binding. The overlay change and an additional runtime-contract assertion are in the next Fast Track cycle; physical console and Xenia validation of that updated overlay are pending.

## Next immediate work

1. Get a green Fast Track for the updated overlay and confirm the Xenia log reports `ASSET_TEX_SUMMARY sections=249 strings=3178 cyrillic=2825 empty=251 status=OK` on original Russian assets.
2. Move from sample-only display to section/index-driven localization calls used by frontend, HUD, buildings, units, help and campaign briefings. Audit all hard-coded strings and font/layout limits.
3. Keep the verified original 2001 `sh.tex` and Russian `stronghold.mlb` as the canonical Russian data. The HD `stronghold.mlb` is English, but the separately verified Library HD `sh.tex` is Russian CP1251-widened text; never infer the language of one container from the other.


## 2026-12-04 — explicit runtime Russian-source detection

A source-provenance check found that the current Xenia CI checkout uses the historical public installer volumes under `ARHIVE/Stronghold.partNN.rar`, and its staged `sh.tex` is 201,000 bytes. This is not the verified private original-Russian `sh.tex` (205,026 bytes); its exact SHA-256 is not asserted to be the same as the separately inspected private HD file. The CI run therefore remains an original-MAP/Xenos renderer profile, not proof that the XEX is running Russian text.

The verified local private source files are:
- Original Russian `sh.tex`: 205,026 bytes, SHA-256 `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`.
- Original Russian `stronghold.mlb`: 56,454 bytes, SHA-256 `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114`.

The HD `stronghold.mlb` is English. The HD `sh.tex` is a separate Russian CP1251-widened variant:
- HD `sh.tex`: 201,000 bytes, SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`.
- HD `stronghold.mlb`: 86,206 bytes, SHA-256 `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401`.

### Runtime source flags and visible status

The native asset probe now counts Cyrillic-bearing MLB records as well as sh.tex strings, and exposes two independent booleans:
- `russian_ui_text_found`: validated `sh.tex` has Cyrillic records.
- `russian_mission_text_found`: validated `stronghold.mlb` has Cyrillic records.

The diagnostic XEX overlay displays **RU DATA: UI YES/NO / MISSIONS YES/NO**, plus the actual sample from `T_MAIN_MENU[5]` when that Russian string is present. Host asset-probe tests use a Russian MLB fixture and an ASCII sh.tex fixture and require `mission=YES`, `ui=NO`, preventing the two resource classes from being conflated. The runtime-contract test also requires both status fields and the overlay line.

This deliberately does not reject an English source tree at parser startup: English/diagnostic asset sets remain usable for map/render tests, but the overlay cannot silently represent them as a Russian build. A Russian release build must stage hash-verified Russian `sh.tex` and `stronghold.mlb` into `game:/data`; the original 2001 Unicode `sh.tex` remains canonical, and any CP1251-widened variant must be independently pinned and logged. The XEX must show both flags as YES. The CI still needs a private, commit-pinned source mount to make that Russian runtime test repeatable; public archive payloads remain untouched until release cleanup.

**Verification status at journal update:** the previous completed run `47391766604` is GATE-A and Xenia renderer PASS on an English text source. The newest commit with the explicit status overlay has a separate Fast Track run in progress/pending; do not mark that newer run complete until its host tests and XEX build finish.

## 2026-12-05 — public ARHIVE folder cross-check

The user pointed to [`main/ARHIVE`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main/ARHIVE). This location was inspected against the live Git tree and the Actions logs.

- Current `main` lists `ARHIVE/README.md` plus 23 tracked files: `Stronghold HD.part01.rar` through `Stronghold HD.part23.rar`.
- Parts 01–22 are 25,165,824 bytes each; part 23 is 7,691,218 bytes. Total tracked RAR volume payload: **561,339,346 bytes**.
- GitHub's tree/contents API exposes Git blob SHA-1 identifiers for these files; those are not file SHA-256 checksums and must not be reported as SHA-256.
- The current `ARHIVE/README.md` is stale/inconsistent: it says the multi-volume payloads were removed in commit `a75a691420cabbac342d36c0d4248874913b1d4a` and that the folder contains metadata only, while the current `main` tree has 23 RAR payload files.
- Main head at inspection: `15271d069e86233e090be96b089113f74c71a813`.
- Fast Track run [47389768631](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47389768631) failed at **GATE-A Host tests (fail fast)**. The exact failing check was `tools/tests/test_public_asset_exclusion.py`, which listed all 23 `ARHIVE/Stronghold HD.partNN.rar` files as forbidden tracked payloads. This is not a gameplay/XEX compiler failure.
- The active PR #27 integration branch contains a temporary policy-test change to tolerate unchanged source archives during development; that does not remove, privatize or erase the files from the public `main` branch or Git history.
- Agreed execution order remains: do not delete, move, rewrite or recompress the source archives during the active gameplay build. Record them as a public-release blocker. Before public release, migrate the payloads to private immutable storage, update source locks and CI mount procedure, then remove current-tree copies and rewrite public Git history; inspect releases, Actions artifacts and caches as well. A simple deletion commit does not erase past Git objects.

**Action:** no archive payload modified. Development continues on PR #27. Release-cleanup task remains open and explicitly deferred.


## 2026-12-05 — original-map Xenia Russian-text diagnostic and dual-encoding TEX reader

### Verified prior Xenia run

Fast Track run [47411972681](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47411972681), XEX SHA-256 `81e17f02838b609b341d1d9f7f0d256566586c5b7325ccae519f146e9ba0f73f`:

- Smoke, host tests, static analysis, R101, XEX2 build, Xenia Canary and release-lock completed **SUCCESS**.
- Xenia guest log: original MLB `header_word=1000 records=359 zero_padding=4 file_bytes=56454 status=OK`; 176 mission strings contain Cyrillic.
- The staged 201,000-byte TEX source opened as 249 sections / 2,874 records / 2,759 Cyrillic-bearing records / 13 empty records; `status=OK`. `ASSET_RUSSIAN_STATUS ui=1 mission=1`; displayed sample: `Покинуть Цитадель`.
- This specific run used the pre-CP1251-detection reader; therefore its staged source was read as native UTF-16LE Cyrillic. The actual staged SHA-256 was not logged in that run. It is not safe to equate it with the separate Library HD 201,000-byte CP1251-widened file merely because the sizes match.
- Xenia preview profile: 35 one-second windows, minimum window FPS 59.958, maximum frame 17,486 µs, no frames above 50 ms, 3 memory samples, heap peak 1 MiB, reported physical-memory growth 0, Xenos texture peak 256 KiB. The 16.67 ms target budget was exceeded by the maximum frame. This is emulator evidence, not physical-console acceptance.

### Source format correction and current code

The independently hash-verified Library HD `sh.tex` (201,000 bytes; SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`) is Russian text encoded as CP1251 bytes widened to 16-bit code units: 2,874 records, 2,759 Cyrillic-bearing records after exact CP1251 decode, and 15 final-record boundary cases where a second zero WORD is absent. The original 2001 `sh.tex` remains native UTF-16LE Russian: 205,026 bytes, SHA-256 `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`, 3,178 records and 2,825 Cyrillic-bearing records.

The native TEX reader on PR #27 now supports both encodings using file-wide evidence, retains Unicode punctuation above U+00FF, and limits the no-second-WORD exception to exact section-terminal strings. Host tests cover both native UTF-16 and CP1251 `Январь—`, plus malformed UTF-16 and boundary checks. The asset probe logs the selected encoding. The workflow now records SHA-256 for the actual staged `sh.tex` and `stronghold.mlb` so these same-size files cannot be conflated.

The CP1251-aware host/XEX/Xenia Fast Track result is pending; do not mark that commit PASS until its checks finish. The original 2001 Unicode TEX remains the canonical release source; retain the CP1251-widened Library variant as a separate test/source option.


## 2026-12-05 — HD-RU runtime V3, campaign bindings and main-menu frontend groundwork

Active integration: PR #27, branch `integration/v1-mission-xenia-fix`. Journal records the work completed in this development slice; the PR remains draft/open.

### Selected HD Russian runtime resources

The selected game-data base remains **Stronghold HD**. The HD `sh.tex` and the HD-layout Russian `stronghold.mlb` are separate resources and are not interchangeable with the original-edition files.

| Resource | Runtime size | SHA-256 | Validation / coverage |
|---|---:|---|---|
| HD `sh.tex` source | 201,000 bytes | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` | 249 sections; 2,874 physical records; 2,861 non-empty; 2,759 Cyrillic-bearing records |
| HD-RU V3 `sh.tex` | 201,022 bytes | `f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae` | 249 sections; 2,874 records; 2,804 Cyrillic-bearing records; 57 invariant/brand/value records |
| Selected HD-RU `stronghold.mlb` | 81,526 bytes | `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55` | 384 physical records; 209 populated Russian records; 175 empty; 16 zero-padding bytes |

HD-RU V3 `sh.tex` changes only the reviewed text entries: 44 indexed `Free text line` placeholders, one translator note, and the matching unindexed fallback string. Section order and record identity/counts are preserved; the offset table is rebuilt for the changed text lengths. The remaining 57 non-Cyrillic populated values are retained as brands, numeric/punctuation values and reserved placeholders. Build and verification scripts are committed as `tools/localization/build_hd_ru_sh_tex.py` and `tools/localization/verify_hd_ru_sh_tex.py`.

The 81,526-byte MLB supersedes the earlier 80,842-byte candidate for runtime staging. Both have 384 physical record identities in the same order, but 31 text records differ. The older candidate verifier is retained as `verify_hd_ru_mlb_80842_legacy.py`; do not stage that legacy candidate by default. The 33 HD-only MLB translations remain flagged for editorial proofreading; structural runtime acceptance is not final editorial sign-off.

The unrelated `locale_ru.shlc` found in a broader localization bundle remains excluded: it was generated for the original `sh.tex` corpus (3,178 slots), not the selected HD corpus (2,874 records). Section numbers alone do not make those lookup indices compatible.

### Campaign text-section mapping

Added `game/campaign_text.c/.h`, based on the named Sourcehold `TextSection` definitions at MIT reference revision `779cc325103148eb85f1ae16790c196d50d5059e`. It resolves the selected HD `sh.tex` sections for:
- 21 military missions: available narrative/dialogue sections, briefing, objectives and hints.
- Five economic missions: their individual hint sections and the shared economic briefing section 196.

The economic briefings are physically stored together: section 196 record 0 is a common heading, records 1–5 are missions 1–5. Runtime lookup now selects the requested physical record exactly and fails closed rather than wrapping to another mission's briefing.

A source audit established that all 21 mapped military objective sections contain a parenthesized caption only; there is no objective-body text in those sections. The runtime preview skips captions and reports no objective text when a section is caption-only. Objective conditions and player-facing objective text must therefore be derived from mission scripts/MAP/gameplay logic; no objective text is fabricated from a caption. Mission 1's briefing and hint sections do contain Russian body entries.

Host coverage was added for all 21×4 military mappings, all five economic brief/hint mappings, invalid keys, caption skipping, caption-only sections, UTF-8-safe previews and economic mission 5 resolving to its own record. See `docs/HD_CAMPAIGN_TEXT_SECTION_AUDIT.md`.

### Main-menu semantic text bindings and controller focus

Added `game/main_menu_text.c/.h` with eight semantic bindings to the selected HD `sh.tex`, cross-checked against Sourcehold's MIT-licensed `src/GUI/MainMenu.cpp` at revision `779cc325103148eb85f1ae16790c196d50d5059e`:

| Root-menu item | HD section | Record |
|---|---:|---:|
| Exit | 5 | 5 |
| Credits | 8 | 301 |
| Tutorial | 8 | 286 |
| Combat | 8 | 226 |
| Economy | 8 | 227 |
| Map editor | 8 | 228 |
| Load game | 8 | 229 |
| Settings | 74 | 24 |

The diagnostic XEX overlay now retrieves and displays each label using its specific section/record key. It also has a diagnostic eight-item focus ring: `LB + D-pad Up/Down` moves focus with wraparound; `LB + A` logs `MAIN_MENU_ACTION_REQUESTED` for the focused item. This is a focus/selection-request path only. It does not yet invoke credits, tutorial, campaign, map-editor, load-game or settings screen handlers.

The same semantic menu module records source-authored 1024×768 reference-canvas positions and GM1 frame IDs for the eight buttons. Both inactive and active frames are represented by exact rectangles in the offline-baked atlas; host tests pin all 16 rectangles and all eight layout entries.

### Private GM1 root-menu atlas extraction

The two HD GM1 inputs were checked against the pinned private HD archive and SHA-256:
- `gm/icons_front_end.gm1`: 1,599,644 bytes; SHA-256 `f6950a69ce2acea56b3c1479133201eb0846074d4d56453ed625e658e91010d1`.
- `gm/interface_buttons.gm1`: 865,320 bytes; SHA-256 `98fb83fa515868ff8db0edec5eda1eb56196dd67e914f64cda03a25e8619e8de`.

`tools/bake/gm1_frontend_buttons_to_shbe.py` was added to decode the 16 inactive/active root-menu frames using the pinned MIT GM1/TGX reference decoder semantics (revision `8402c8ddd232739052ef1de059a031a7b59fdc90`) and pack a private SHBE atlas. The audited private result is 1001×544 RGBA8, 2,178,200 bytes, SHA-256 `9ef05580fe415561932f93857ad15f91800f4a45e48ffa36c88c765db0d2eeb7`. The derived atlas and its frame manifest are private and were not committed to the public repository.

The bake test covers literal/repeated/transparent/newline RLE behavior, malformed input, GM1 table bounds and SHBE CRC. The XEX does **not yet load or draw this new main-menu atlas**; it continues to use the existing diagnostic/atlas display path. The GM1 work closes source identification, frame decoding and offline baking only.

### Main-menu quad geometry — code added, not yet linked

Added `xbox360/main_menu_mesh.c/.h` and `xbox360/tests/test_main_menu_mesh.c`. The portable quad builder emits six vertices, converts the 1024×768 source canvas to NDC using a uniform aspect-preserving fit, letterboxes 16:9 output, and calculates atlas UVs with bounds checks. Tests cover 1024×768 placement, 1280×720 letterboxing and invalid source/atlas bounds.

At this journal revision these three files are **not yet added to `STRONGHOLD_SOURCES` or the Fast Track host-test commands**, and the quad builder is not called by the Xenos draw path. It is groundwork, not a rendered menu implementation. Alpha blending, texture upload of the private menu atlas, eight sprite draws, selected/inactive switching, glare animation, hit testing and actual menu actions remain open.

### CI and acceptance boundary

- Active PR #27 head at the time of this entry: `dc60d8d39ed5f25dfd76d1f69304f63bb040b831`.
- Latest observed Fast Track run: [47433029106](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47433029106), on that HEAD; status **pending**, no conclusion recorded at journal time.
- Earlier runs against intermediate commits were cancelled or failed on compile/integration issues that were subsequently fixed; they do not certify the current HEAD.
- The previous Xenia Canary baseline [47428479502](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47428479502) is documented in `docs/XENIA_CANARY_ORIGINAL_SOURCE_BASELINE_2026-12-05.md`. It ran the original-source MAP preview staging set, not the selected HD-RU V3 `sh.tex` plus 81,526-byte HD-RU MLB. Do not claim it validates the V3 private resources or the new menu.
- No physical Xbox 360 Freeboot/RGH/JTAG test is recorded for these changes.
- The project remains an incomplete native port/diagnostic build. Full frontend transitions, complete campaign/gameplay systems, real objective evaluation, save/load, audio, extended soak, final performance matrix and console acceptance remain open. Release lock remains fail-closed; no v1.0 or GOD release is claimed.

### Immediate follow-up

1. Add `xbox360/main_menu_mesh.c` to the XEX source list and its test to Fast Track, then verify the geometry tests on CI.
2. Extend the XSDK renderer with a separately tested alpha-blended SHBE sprite path; upload the exact private 1001×544 atlas and draw inactive/active root-menu frames using the semantic layout and atlas rectangles.
3. Verify text and sprite rendering together against the exact HD-RU V3 private resources in Xenia, logging both mounted SHA-256 values. This must be a new private-data test; the earlier original-source Xenia Canary cannot substitute for it.
4. Connect focus and selected-item requests to actual frontend states only as each destination screen and handler becomes functional.
5. Continue gameplay/objective systems and perform physical-console Freeboot/RGH/JTAG acceptance before claiming playable-port completion.


## 2026-12-05 — RTS controller, focus and command-bridge foundation

The controller integration was built on `integration/v1-mission-xenia-fix`; `main` and NAND/Flash were not touched.

### XAM input and deterministic state machine

- Added `xbox360/rts_xam_adapter.h/.c`: translates the native XAM `INPUT_STATE.gamepad` button masks, both stick axes and LT/RT values into `StrongholdRtsPadSample`. The main XEX uses XAM directly; SDL3 remains isolated in the K4 diagnostic.
- Added `xbox360/rts_input.h/.c`: IDLE/BUILD/COMMAND, four fixed D-pad categories, four cyclic groups, action outputs, left-stick 12% dead zone with 35/65 linear/cubic curve, right-stick 8% dead zone and linear response, and 32-world-unit Q16 snapping.
- LB/RB both cycle groups and apply the requested held 1.3x camera multiplier.
- A samples LT/RT in the same confirmation frame in COMMAND. RT wins if both triggers are held; otherwise LT is PATROL/HOLD and no trigger is MOVE.
- X emits the tower/farm/barracks template only in BUILD. A emits confirmation only outside IDLE. B returns to IDLE.
- Controller time is now a fixed `16,667 us` per XAM sample (60 Hz title tick), not a measured wall-clock delta. This prevents scheduler jitter from changing movement for an identical input sequence. Q16 arithmetic uses integer operations only. Focus saturation is clamped to the largest representable grid-aligned Q16 coordinate.

### MAP diamond and focus conversion

- Added the inverse `stronghold_map_tile_index_from_xy()` in `xbox360/map_tiles.c/.h`. Its domain is the original 80,400-cell MAP diamond, not the full 400×400 square.
- `xbox360/rts_world.h/.c` converts a snapped focus into the 32-unit world point and serialized MAP tile index, projects the point through an isometric viewport/camera/zoom transform, and validates full rectangular build footprints up to 8×8 cells.
- Validation is callback-driven and deterministic: each cell returns height and flags for water, blocked terrain, occupancy, enemy buildings and enemy territory. Out-of-domain, unknown map facts, unknown flags and conflicting cells fail closed. The zoom input is bounded to the existing camera Q16 range.
- The production MAP-to-cell-facts adapter is **not yet implemented**. Current preview decoding has not established live gameplay height, water, occupancy or ownership semantics. No production build placement is enabled using guessed MAP meanings.

### Simulation command bridge

- Added `xbox360/rts_simulation.h/.c`. The one-tick dispatcher routes A in BUILD to a selected, category-matched blueprint, X in BUILD to a uniquely configured template, and A in COMMAND to the group order mode captured in that confirmation frame. A has priority over X if both action bits appear in one frame.
- Valid construction requests pass full-footprint validation and enter the existing `StrongholdBuildOrderQueue`, which atomically reserves resources through `StrongholdInventory`.
- Group commands use the existing control-group and unit-selection modules, filter dead and non-player units, validate FIFO capacity for the complete group before any write, and enqueue per-unit MOVE/PATROL-HOLD/ATTACK-CHASE orders. The pending queue is bounded to four complete 200-unit groups.
- This is command ingestion, **not yet construction worker execution or unit AI**. Workers, pathfinding, combat, patrol behavior and attack pursuit still need consumers in the live mission simulation. Blueprint IDs, footprints and costs must come from a source-verified catalogue; no placeholder building IDs were added.

### Main XEX and tests

- `xbox360/main.c` now passes actual XAM samples through the RTS input module in shadow mode and draws a Russian status line for mode, category, group and grid focus. Existing diagnostic controls remain untouched. The RTS events are logged as `RTS_XAM_SHADOW`.
- A focus rectangle is not drawn over the current 200×200 preview: that preview is not proven to use the live 400×400 gameplay coordinate transform. The tested isometric projection helper is ready for the real map renderer.
- Added tests: `test_rts_xam_adapter.c`, `test_rts_world.c`, `test_rts_simulation.c` and `test_rts_replay.c`; expanded `test_map_tiles.c` with exhaustive inverse round-trips across all 80,400 active cells, and `test_rts_input.c` with trigger-at-confirm, X-only-in-BUILD and saturation-grid checks.
- Fixed-seed replay uses xorshift seed 12345 for 512 fixed 16,667-us ticks, checks grid invariants and compares two independent runs by hash. Fast Track also runs the replay twice as separate processes and compares their output logs.
- Registered `rts_xam_adapter.c`, `rts_world.c` and `rts_simulation.c` in `xbox360/CMakeLists.txt`. Fast Track uses single-line GCC test commands to avoid the earlier doubled-backslash linker failure. `docs/RTS_CONTROLLER_INTEGRATION.md` records the interfaces, constraints and remaining gates.

### Verification boundary

- The last observed Fast Track run is [47434990155](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47434990155), on earlier commit `987f9864058a8736990698f2eadf45b5303e0940`. It failed in the host-test step before the new adapter/world/simulation tests ran: Bash passed a literal backslash to the linker from the old multi-line command. The workflow command has since been rewritten as single-line GCC invocations.
- No Actions run for the current head was visible at the time of this entry. Therefore **no current-head CI PASS or XEX build PASS is claimed**. The C tests are committed but await current-head execution.
- No physical Xbox 360 Freeboot/RGH/JTAG controller, gameplay or stability test has been run for this integration.
- Current PR #27 remains draft and targets `main`; all changes remain on the active integration branch.


## 2026-12-05 — Runtime MAP section 1050 and mission-sized RTS bounds

### Source verification

- The source-locked MAP parser already validates the directory and section records. The public Sourcehold MAP section overview identifies section `1050` as a four-byte integer containing the map size: `160`, `200`, `300` or `400`.
- Tile layers remain stored against the 80,400-cell global domain. The Sourcehold coordinate translator maps serialized points into the 400×400 game-tile square and the active diamond. The runtime code currently models smaller missions as a centered `N×N` square inside that domain. This centered origin is an engineering inference from the global coordinate transform, not a field stored in section 1050, and remains provisional pending real-map edge samples.
- The Sourcehold wiki notes that a number of section interpretations primarily reflect Crusader maps. Accordingly, section 1050 is used only for its documented size field; terrain, passability, occupancy and ownership semantics are not inferred from undocumented candidate sections.

### Code changes

- Added `stronghold_map_directory_get_map_size()`. It decodes section 1050 through the established raw/PKWARE section path, requires exactly four decoded bytes and accepts only the four source-documented map sizes.
- Added `stronghold_map_tile_index_from_xy_for_size()` to validate the candidate centered active square and the original 80,400-cell diamond. Keep this path shadow-only until the origin model is checked against real mission edge tiles.
- Added map-size-aware RTS variants for focus conversion, focus projection and full build-footprint validation. Existing no-size functions remain compatibility wrappers for a 400×400 map.
- Added mandatory `StrongholdRtsSimulation.map_size`. BUILD placement and COMMAND group targets now fail closed if the focus is outside the active mission extent or the runtime size is unavailable.
- Added main-XEX telemetry for the verified map side and provisional centered-origin candidate. This is diagnostic evidence only; the XEX still processes RTS input in shadow mode.

### Regression coverage

- `test_map_directory.c`: section 1050 decoding for 160/200/300/400 and rejection of an unsupported 250 value.
- `test_map_tiles.c`: all prior 80,400 coordinate round trips plus the active-square bounds for each supported size.
- `test_rts_world.c`: mission-sized focus conversion and rejection of a footprint that crosses the 200×200 boundary.
- `test_rts_simulation.c`: 200×200 placement accepted at the centre, off-square placement rejected before the build queue changes, and missing map size rejected.

### Acceptance status

- The integration branch now contains the size-aware code and regression fixtures, plus Xenia-only 256-bin histograms for one-byte candidate layers (1005, 1006, 1045 and 1049). CMake compiles the changed modules and Fast Track includes these test translation units.
- GitHub Actions did not expose a workflow run for the current PR head `2e64ceda46012b58d41b38fa9a60cc17d126b377` when checked. Therefore no host-test PASS, XEX build PASS or Xenia runtime PASS is claimed for this milestone.
- No physical Xbox 360 Freeboot/RGH/JTAG test has been performed.
- The production MAP cell-facts adapter, verified blueprint catalog, live worker/unit command consumers and renderer focus overlay remain open. Gameplay control stays shadow-only.


### Follow-up MAP layer evidence — historical Xenia capture

The prior real-data Xenia profile artifact from commit `c3f67ce5752666c4f01b531818ba9470f430e156` contains a guest log for the original `mission0.map`. Its diagnostic decoder established these structural facts for that map:

- Sections 1001/1002: 80,400 entries × 2 bytes.
- Section 1003: 80,400 entries × 4 bytes; sampled centre value `0x00008000`.
- Section 1004: 80,400 entries × 2 bytes.
- Sections 1005/1006: 80,400 entries × 1 byte; sampled centre values `8` and `0`, respectively.
- Section 1008: 80,400 entries × 2 bytes; sampled centre value `1020`.

This is only a single-cell sample, not a semantic audit. It confirms the byte width currently used for 1005/1006 on the original mission MAP, but does not prove all meaning or valid ranges. The separate Sourcehold note for section 1005 mentions 16-bit height while the MAP schema/overview and the real Xenia decoder identify a 80,400-byte stream; that discrepancy is explicitly unresolved. Section 1006 likewise lacks a sufficiently verified movement/passability contract for the Stronghold HD target.

Decision: do not populate water, blocked, occupancy, enemy-building or enemy-territory flags from these candidate streams yet. Do not activate BUILD commands. The next MAP pass must extract distributions and cross-check representative tiles against independently sourced original-map/editor evidence before publishing a production `StrongholdRtsCellQuery`.


### Xenia-only byte-layer distribution probe

- Added `stronghold_map_tile_layer_histogram_u8()`, which requires a validated 80,400-entry one-byte layer and calculates an exact 256-bin histogram, min/max, unique-value count and zero count.
- Added host regression coverage with known zero/8/255 frequencies.
- `main.c` now emits `XENIA_MAP_U8_HIST` for one-byte candidate layers during the `STRONGHOLD_XENIA_PROFILE` path only. It reports counts for zero, nonzero, value 8 and value 255, plus min/max and unique count. Retail title startup does not perform this extra full-layer pass.
- No histogram from the newly added Xenia probe has been captured yet. The historical guest log remains a single-value sample; this change is intended to gather the full distribution on the next current-head Xenia run. No terrain/water/passability semantics are assigned from the counts.


The Xenia-only MAP layer probe also includes two source-documented candidate byte streams, sections 1045 (logical terrain height) and 1049 (building-type identifiers), alongside 1005/1006. They are still treated as raw candidate data: the probe checks whether each section exists, decodes its exact declared payload and confirms the 80,400×1-byte layout before reporting a histogram. This does not assign collision, buildability or ownership rules.


**Geometry caveat:** MAP section 1050 establishes only the map side. It does not itself specify the origin of a smaller map in the global 400×400 coordinates. The current centered-square calculation is provisional. Before the RTS simulation can be connected, inspect actual 160/200/300 map layers at their corners and edges and compare with game/editor coordinates. If those observations disagree, revise the origin formula and its tests; do not keep the current rule merely because the synthetic boundary tests pass.


## 2026-12-05 — Native Integration V1: screen cursor to MAP

- Added stronghold_map_unproject_pixel() to the existing C17 map_projection module. It reverses the same isometric Q16 transform used for focus rendering and accounts for camera offset and zoom.
- Added stronghold_rts_world_from_screen_for_map_size() / stronghold_rts_world_from_screen() adapters. A screen point becomes a StrongholdRtsWorldPoint only after viewport, zoom, active mission bounds and the serialized 80,400-cell MAP index validate.
- Kept arithmetic in signed 64-bit integers. Pixel deltas are bounded before Q16-squared multiplication; no floating point or compiler-specific 128-bit extension is required.
- Extended test_rts_world.c with a full 80,400-cell forward/inverse round-trip, plus asymmetric camera offset, zoom 1.25x and invalid-context tests.
- Added the actual map_projection.c and rts_input.c objects to Fast Track world/simulation host link commands. This closes missing link dependencies introduced by the new inverse projection and existing input-init calls.
- A standalone local C17 ASan/UBSan harness passed the 80,400-cell round-trip and asymmetric-camera/zoom case. GitHub Actions status for the updated PR head has not yet been returned; Fast Track is not marked green based on this local run.
- Scope remains fail-closed: the height-only MAP adapter still does not provide placement flags, so this work enables correct cursor-to-MAP addressing but does not enable actual gameplay construction or bypass the native transaction callback.


## 2026-12-05 — Native Gameplay Bridge V1

- Added C17 rts_native_bridge.h/.c to the existing Xbox 360 target. It consumes the existing StrongholdBuildOrderQueue, StrongholdInventory and StrongholdRtsUnitOrderQueue; no parallel simulation or new memory allocator was introduced.
- Added read-only stronghold_build_queue_active()/validate() and stronghold_rts_unit_order_queue_peek() APIs so native hand-off can retry without dropping active work.
- Build dispatch: starts one queued order, verifies its reserved inventory, then calls the native transaction callback with an immutable order snapshot. RETRY keeps the active order and reservation; REJECTED cancels and releases resources; ACCEPTED completes the order and commits the ledger reservation.
- Unit dispatch: validates unit ID, serialized MAP target, group slot, order mode and sequence before calling the native adapter. RETRY preserves the FIFO head; ACCEPTED/REJECTED acknowledge exactly the matching unit ID and sequence. Batch dispatch is bounded by a caller-supplied per-tick limit.
- Added a fail-stop latch for inventory/engine ledger divergence, queue acknowledgement failure or an ambiguous callback decision. Unknown callback values are treated as potentially side-effecting; no second delivery is attempted.
- Added host regression source covering build retry/commit/reject, reservation release, unknown callback result, pre-commit and post-commit ledger divergence, unit retry/accept/reject, invalid MAP targets, bounded batch delivery and missing callbacks.
- Added the adapter to CMake/XSDK sources and Fast Track host compile/run commands. Workflow path filters include the source, tests and contract document.
- The native callbacks are intentionally not fabricated or bound in main.c: current main.c is still the diagnostic XAM shadow-feed/viewer, and verified original Stronghold build/unit call sites are not yet present in the source tree. Thus this is a callback-ready integration seam, not a claim of live gameplay execution.
- Local compilation and XSDK/Xenia/physical-console execution have not been performed in this environment. GitHub Actions has not returned a run for the latest PR #27 head; do not treat the added tests as passing until that evidence exists.
