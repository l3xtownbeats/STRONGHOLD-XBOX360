# REV.77 — full TYPE_TILE GM1 corpus audit

**Date:** 2026-12-04  
**Scope:** read-only validation of the 20 TYPE_TILE GM1 files in the private REV.76 asset source. No source asset was changed or committed.

## Pinned input

- Private source archive SHA-256: `06caab59997e5a06a8ca05428a2377413908b307bbc4beb1d906ce38b7a015b7`
- Internal `SHA256SUMS.txt` SHA-256: `a24db92eb0057e0a544305c484087b3ff07c68022c6da40f0a2754bd0f1bcb80`
- MAP/GM1 HD archive SHA-256: `c9841a39bbaf3f214d8a0cb1aa157b9a6f48247c29b3d47a6904c2e869d9a047`

The manifest was checked before parsing. All 20 TYPE_TILE GM1 inputs matched their manifest SHA-256.

## Corpus results

| Check | Result |
|---|---:|
| TYPE_TILE GM1 files | 20 |
| Entry records | 13,264 |
| Multipart collections reconstructed | 5,665 |
| Entries with valid 512-byte 30×16 diamond prefix | 13,264 |
| TGX overlay streams decoded | 13,264 |
| Groups containing nonzero horizontal offsets | 720 |
| Groups whose right bound expands when horizontal offsets are applied | 720 |
| Groups whose left origin changes | 0 |
| Aggregate collection atlas area | 10,778,806 pixels |
| Opaque pixels in reconstructed overlays | 2,726,250 |
| Parse / grouping / decode errors | **0** |

The audit decoded every TYPE_TILE entry's TGX overlay and reconstructed every multipart collection into an RGBA atlas in a disposable working directory. It wrote only metadata and SHA-256 digests; no proprietary image payloads were added to the repository.

## Renderer implication: preserve horizontal offsets

The pinned Sourcehold parser computes collection bounds from `offsetX/offsetY`, then places each part at `offsetX + horizontalOffset`. The current Xbox decoder includes `horizontalOffset` in the right-hand collection bound. The corpus demonstrates why this distinction matters: **720 of 5,665 collections** contain nonzero horizontal offsets, and all 720 require an expanded right bound to contain the shifted part pixels; none require shifting the left origin.

Do not remove the adjusted right bound or clamp `horizontalOffset` to zero. The Sourcehold allocation and placement rules are not identical, and a raw-bound-only port risks clipping the rightmost 14 pixels in these collections. The current Xbox decoder's expanded-bound behavior is supported by this full-corpus geometry audit. Final visual equivalence still requires checking the reconstructed collections against original-game screenshots or an independently rendered reference.

## Current milestone boundary

This closes the **TYPE_TILE GM1 structural and overlay-decode corpus audit**. It does not identify which GM1 resource/collection each MAP tile value selects, and it does not close the MAP-to-GM1 lookup gate. The pinned public 28-volume original installation set has since been recovered. Its `data1.cab`/`data1.hdr` payload provides the original `stronghold.mlb`, `sh.tex`, `fx`, the 180-file GM1 corpus, 503 TGX files, and BIK videos; Unshield tested 2,854 cabinet files with zero errors. This source is distinct from the earlier private 20-file audit input: per-file SHA cross-checking is still required before treating the earlier TYPE_TILE pixel/geometry findings as proven identical to the original-install corpus. No campaign/gameplay or console acceptance is claimed.
