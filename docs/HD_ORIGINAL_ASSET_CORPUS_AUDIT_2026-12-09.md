# Original Stronghold HD asset corpus — verified inventory (2026-12-09)

## Source identity and extraction

The owner-provided 23-volume `ARHIVE/Stronghold HD.part*.rar` set passed the pinned archive identity check, full RAR integrity test and extraction in GitHub Actions run `48146636441` (workflow `hd-source-media-audit.yml`, source revision `f0e5ce377edc8bf8226f3ab58d5be1d4a1c8af52`).

- Compressed source set: 23 volumes, 561,339,346 bytes.
- Extracted corpus: 2,913 files, 815,099,160 bytes.
- This measured 815.1 MB decimal / 777.3 MiB is consistent with the owner's estimate of an approximately 800 MB full PC game. It is the extracted original source corpus, not yet the final Xbox package size.
- Exact original executable: `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`, PE32/i386, ImageBase `0x00400000`.

### Extracted file inventory

| Extension | Count |
|---|---:|
| `.wav` | 1,933 |
| `.raw` | 41 |
| `.bik` | 95 |
| `.gm1` | 180 |
| `.tgx` | 527 |
| `.map` | 104 |
| `.act` | 7 |
| `.ani` | 4 |
| Other formats (`.bmp`, `.cfg`, `.dll`, `.exe`, `.gif`, `.hlp`, `.mlb`, `.sfk`, `.tex`, `.txt`) | 22 |

The separate original MAP corpus audit (run `48146156379`) found 104 maps and passed all 104 through the current production MAP container parser and decoded-section/CRC checks for section IDs 1001, 1002, 1003, 1036 and 1037. This is structural and CRC validation, not proof of gameplay semantics.

## Audio/video evidence

The 1,933 WAV files all passed RIFF/WAVE header validation. The header inventory contains:
- 1,113 PCM files (format tag 1, 16-bit): 1,094 mono 22,050 Hz; 18 stereo 22,050 Hz; 1 mono 44,100 Hz.
- 820 IMA ADPCM files (format tag 17, 4-bit): 713 mono 22,050 Hz; 101 stereo 22,050 Hz; 6 stereo 44,100 Hz.

The 95 BIK files (74,163,216 bytes total) all passed ffprobe container/stream inspection. The detected video stream codec is Bink Video; 41 files also contain Bink Audio RDFT. This is metadata inspection, not proof of Xbox playback.

The exact PE32 executable contains 45 distinct music RAW names. All 41 RAW files in this archive are referenced by the executable, but four PE-referenced names are absent from this archive: `demopiece 22k.raw`, `german_easter1.raw`, `stainedglass3.raw`, `strhld2_22k.raw`. RAW encoding has not yet been established by the current audit; do not assume PCM or ship an unverified decoder.

The separate 21-volume HD VIDEO set passed RAR CRC and extraction in run `48146645393`:
- 509,536,128 compressed bytes; 520,665,295 extracted bytes.
- 174 WebM files, all 174 successfully inspected by ffprobe.
- All 174 video streams are VP8. 132 files have audio: 131 Vorbis and 1 Opus; 42 have no audio stream. 122 audio streams are tagged English and 10 are untagged.
- These files are not yet runtime-compatible or release-promoted. An Xbox 360 playback/transcode path and Russian-language coverage still need explicit validation.

## Data handling

CI uploads metadata-only reports. Extracted copyrighted game assets remain on ephemeral CI storage and are not committed or included in public artifacts. Final local Aurora package is intended to retain the complete original GameData corpus, with converted copies only where the Xbox runtime requires them and the original source assets preserved.

## Next verification

The new workflow `hd-gm1-tgx-corpus-audit.yml` compiles the production GM1/TGX decoders and attempts full per-entry decode of all 180 GM1 and all 527 standalone TGX files from the original HD archive. Its result is pending; no full-corpus GM1/TGX decode pass is claimed until that run completes.


## GM1 and TGX full-corpus decoder result — PASS

Workflow run `48147228161` on commit `a67772cf5f32fa4f1cf9250b668d7ef2ceb7a80e` completed successfully. It compiled the checked-in production `gm1_decode.c` and `tgx_decode.c` with strict warnings and GCC static analysis, then decoded every source asset from the extracted archive.

- **180/180 GM1 files PASS**; all 53,986 entry-table records passed bounds/header validation.
- All 160 non-tile GM1 files decoded every image entry: **40,722/40,722 image entries PASS**.
- All 20 tile-type GM1 files passed both the production RGB555 tile-set decoder and the building/decoration tile-collection decoder.
- **527/527 standalone TGX files PASS** through the production TGX RLE decoder. Largest observed TGX canvas: 1920×1200.
- Total tested GM1 + TGX assets: **707/707 PASS**, zero decode failures.
- Metadata-only artifact: `StrongholdHD-original-GM1-TGX-corpus-metadata`, artifact ID `16209745780`, ZIP digest `e6ed275f5be2f009292ea9d20620979ccbeb8843b0f379d60b6a67d5ffaa4957`. Extracted asset payloads were not uploaded.

This closes full-corpus *format decode* for the currently supported GM1/TGX types. It does not by itself prove correct visual composition, sprite-to-map semantic bindings, campaign logic, GPU upload behavior, or real-console rendering.


## Campaign/localization tables — production parser PASS

Campaign-text workflow run `48148027216` completed successfully on commit `29f84c613f3ee914ff14542113fd94e7e7b7664d`. Both checked-in production parsers compiled with strict warnings and GCC static analysis; all original records were decoded and converted to UTF-8 without errors.

- Original `stronghold.mlb`: 86,206 bytes; header word 1,000; 384 physical records (209 populated, 175 empty); 39,638 UTF-16 code units; 16 zero-padding bytes. **0/384 records contain Cyrillic**. This MLB is not the Russian localization source.
- Original `sh.tex`: 201,000 bytes; encoding detected as **CP1251 bytes widened into UTF-16 words**; 2,874 records across 249 non-empty sections; **2,759 records contain Cyrillic**; 89,725 code units; every record converted successfully to UTF-8.
- This confirms the original HD archive does contain a substantial Russian/Cyrillic `sh.tex` localization table. The runtime still needs full key/section coverage and font-glyph validation; parser success is not a claim that every screen is translated or every glyph renders.
- Metadata-only artifact: `StrongholdHD-original-campaign-mlb-metadata`, artifact ID `16209701655`, ZIP digest `b9fa7d10f4cc9d8f9fe91e6e038d86f321d831bdd9d678a5b3f27c05307c9736`. No source text payload was uploaded.

The synthetic Cyrillic MLB regression fixture is explicitly marked as synthetic; it is not presented as a copy or structural profile of the original English/non-Cyrillic MLB.
