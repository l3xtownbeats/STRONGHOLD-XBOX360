# TGX native decoder integration — 2026-12-05

## What was ported and linked

The bounded C17 TGX RLE decoder in `xbox360/tgx_decode.c` is now part of the production `StrongholdXbox360` source list. It is compiled for the Xenon PowerPC target with the same warning policy as the title (`-Wall -Wextra -Werror`). The implementation reads TGX dimensions as explicit little-endian bytes, bounds-checks every token and palette read, supports all ten 256-entry palette banks, preserves transparent runs, and clips encoded runs at the image boundary without writing out of bounds.

The decoder's behavior is based on the pinned MIT reference `sourcehold/Sourcehold` commit `779cc325103148eb85f1ae16790c196d50d5059e`, specifically `src/Parsers/TgxFile.cpp`. The Xbox C implementation is a bounded reimplementation, not a bulk copy of the desktop SDL renderer.

## Regression gate

The palette fixture in `xbox360/tests/test_tgx_decode_palette.c` exercises indexed literal pixels, repeated pixels, the legacy token branch, scanline advance, clipping beyond the canvas, selection of palette bank 9, and rejection of bank 10. CI compiles it with strict C17 warnings and runs it on every relevant push and pull request. The expensive Xenon build workflow also runs the same fixture before toolchain work.

## Exact scope / remaining integration

This change makes the decoder available to the native XEX and continuously tests its host behavior. It does **not** yet parse the GM1 container at runtime, resolve GM1 entry metadata/palette offsets into this API, or draw GM1 collections through the game's world renderer. The existing offline GM1 bake path remains the production atlas path until that container-to-runtime integration is complete. No gameplay, campaign, construction, or save/load feature is claimed by this change.

## Validation command

```sh
cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  xbox360/tests/test_tgx_decode_palette.c xbox360/tgx_decode.c \
  -o /tmp/test_tgx_decode_palette
/tmp/test_tgx_decode_palette
```
