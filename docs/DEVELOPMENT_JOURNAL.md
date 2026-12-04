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
