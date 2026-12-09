# REV.80 — GM1 type-5 height padding and original-corpus decode

**Verified:** 2026-12-04  
**Source commit:** `71d3638a3cb9a9bb6657364efa9e4a65cb194aa9`  
**Original executable SHA-256:** `28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459`

## Root cause

The original InstallShield corpus contains four GM1 files with data type **5** (`MISC1` / NoCompression):

| File | Entries | Bytes | SHA-256 |
|---|---:|---:|---|
| `tile_chevrons.gm1` | 512 | 509,016 | `3922f7240d20eabf79153563d92275a191595841d2ab204a6cb3926c5dab113a` |
| `tile_cliffs.gm1` | 49 | 468,144 | `0da3756a637e6c032648d241e0712204529d8014559116745aab94fbe0f7d63a` |
| `tile_rocks_chevrons.gm1` | 64 | 75,864 | `a2d542c9af8562d570af9ee1a37642c7c7761c1211a0d655ac63513bc9486d5b` |
| `tile_walls.gm1` | 72 | 726,036 | `ab53956fae9f18bc9b58cd4dbcca9b80735234a5c33232d16967318aff2918cc` |
| **Total** | **697** | **1,779,060** | — |

The existing decoder treated type 5 like a rectangular RGB555 image of `width × header.height`. Its first entry in each file was rejected because the payload was exactly `width × (header.height - 7) × 2` bytes: 420 bytes shorter than the naive full-height expectation for a 30-pixel-wide image.

This was not evidence of corrupt source files. An independent GM1 editor documents type 5 as uncompressed 2-byte pixels whose header height is seven pixels higher than the stored image data:
- [Independent GM1 data-type definition](https://github.com/PodeCaradox/Gm1KonverterCrossPlatform/blob/8402c8ddd232739052ef1de059a031a7b59fdc90/Gm1KonverterCrossPlatform.Core/Files/Gm1DataType.cs)
- [Independent render-height handling](https://github.com/PodeCaradox/Gm1KonverterCrossPlatform/blob/8402c8ddd232739052ef1de059a031a7b59fdc90/Gm1KonverterCrossPlatform.Core/Documents/Gm1Document.cs)
- [Independent uncompressed 16-bit pixel codec](https://github.com/PodeCaradox/Gm1KonverterCrossPlatform/blob/8402c8ddd232739052ef1de059a031a7b59fdc90/Gm1KonverterCrossPlatform.Core/Codecs/NoCompressionCodec.cs)

## Decoder correction

In `xbox360/gm1_decode.c`:
- type 5 now uses `decoded_height = header.height - 7`;
- the pixel buffer size and RGB555 decode use that actual stored height;
- `StrongholdGm1Image.height` reports the decoded pixel height;
- `stronghold_gm1_get_entry_info` continues to preserve the original header height;
- type 7 remains unadjusted.

No global image-height change was made. The seven-row adjustment is restricted to type 5.

## Regression test

New host fixture: `xbox360/tests/test_gm1_decode.c`.

It verifies:
1. type 5 decodes a header height of 10 into 3 stored pixel rows;
2. type 7 keeps all 10 declared rows;
3. a type-5 header height of 7 is rejected rather than underflowing.

The test was compiled with `-std=c17 -Wall -Wextra -Werror` and passed. The manual-dispatch asset-parser workflow now compiles and runs this fixture.

## Full original GM1 corpus result

The repeatable host audit is implemented in:
- `tools/research/gm1_corpus_audit.c`
- `tools/research/audit_gm1_corpus.py`

It compiles the project's production `gm1_decode.c` and `tgx_decode.c`, then:
- validates every entry header in each GM1 file;
- decodes every non-TILE image;
- decodes every 30×16 RGB555 diamond in TYPE_TILE files;
- reconstructs every TYPE_TILE multipart TGX collection.

The exact committed tool was run against the original InstallShield `App_Executables/gm` directory:

| Check | Result |
|---|---:|
| Original GM1 files | **180** |
| Total entries | **53,986** |
| Entries decoded | **53,986 / 53,986** |
| Failed files | **0** |
| TYPE_TILE files | 20 |
| TYPE_TILE entries / diamond tiles decoded | **13,264** |
| TYPE_TILE multipart collections reconstructed | **5,665** |
| Type-5 files / entries decoded | **4 / 697** |
| Total GM1 bytes | 68,447,972 |

The full per-file SHA-256, type, entry count and decoder result are preserved in [`docs/data/STRONGHOLD1_GM1_FULL_DECODE_AUDIT_REV80.json`](data/STRONGHOLD1_GM1_FULL_DECODE_AUDIT_REV80.json).

## Acceptance boundary

**Closed:** all 180 original-install GM1 files and all 53,986 entries now pass the project's current host decoder, including the four type-5 resources that previously exposed the seven-row padding defect.

**Still open:** visual comparison against original-game captures, real terrain renderer integration, two unresolved `0xFFFF` MAP markers, remaining MAP-section semantics, buildings, units, simulation, campaign, full CI and Xbox 360 Freeboot hardware acceptance.

No commercial GM1, TGX or other proprietary game payload was committed. The source archives remain at their existing public `ARHIVE` paths.
