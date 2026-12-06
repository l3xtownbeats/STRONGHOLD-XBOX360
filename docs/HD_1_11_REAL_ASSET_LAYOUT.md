# Stronghold HD 1.11 — verified source asset layout

**Source archive:** `Stronghold HD.rar`  
**Archive size:** 132,672,590 bytes  
**Archive SHA-256:** `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`  
**Extraction:** PASS using libarchive RAR5 reader; 918 regular files / 247,952,164 extracted bytes. Every extracted entry matched its declared size.

## Actual data directories

| Directory | Files | Bytes | Core asset role |
|---|---:|---:|---|
| `gfx` | 513 | 59,410,672 | TGX graphics |
| `gfx8` | 29 | 631,460 | Additional graphics/palette data |
| `gm` | 180 | 68,449,727 | GM1 resources |
| `maps` | 179 | 115,009,111 | MAP resources |
| `help` | 1 | 224,070 | Help resource |

The verified installation contains these **five** data directories. It contains **no `fx` directory**, no `binks` directory, and no `.wav` or `.bik` files. The archive does include `binkw32.dll` and `Mss32.dll`; their presence is not evidence that the full media/audio payload is available.

## Runtime consequence

The native asset probe's core-directory readiness check must require only `gm`, `gfx`, `gfx8`, `maps`, and `help`. Requiring `fx` incorrectly reports a valid HD 1.11 source layout as incomplete. The `fx` requirement is therefore removed from core asset readiness; this does **not** claim audio, Bink video, the original game loop, or playable acceptance is complete.

The host regression fixture now deliberately omits `fx` and expects five core directories. This guards against reintroducing a directory requirement contradicted by the verified source archive.

## Key executable/resource identities

- `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; PE32/i386, version 1.11.
- `gm/tile_land8.gm1`: 366,384 bytes, SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`.
- `sh.tex`: 201,000 bytes, SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`.

**Source provenance:** user Library archive, locally materialized and independently re-hashed during this pass. The public GitHub `ARHIVE/` directory contains only its README and intentionally no proprietary payload. The archive remains a local/private source; GitHub Actions still cannot mount it until a private immutable source repository and its CI credential are configured.
