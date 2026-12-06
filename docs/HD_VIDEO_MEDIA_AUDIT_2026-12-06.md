# Stronghold HD VIDEO — source media audit (2026-12-06)

**CI:** [run 47630859498](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47630859498) — SUCCESS. RAR5 CRC and extraction passed for all 21 volumes. The ffprobe metadata inventory has zero probe errors.

| Metric | Result |
|---|---:|
| Source volumes | 21 |
| Source archive bytes | 509,536,128 |
| Extracted clips | 174 |
| Extracted bytes | 520,665,295 |
| Total duration | 861.458 s (14.36 min) |
| Video streams | VP8, 30 fps: 174 |
| Audio streams | Vorbis: 131; Opus: 1 |
| Clips with audio / video-only | 132 / 42 |
| Probe errors | 0 |

## Resolution inventory

- 348×348: 33 clips
- 368×368: 65 clips
- 720×720: 33 clips
- 1920×1080: 20 clips
- 3840×2160: 18 clips
- 1680×1200: 2 clips
- 2560×1168: 2 clips
- 2367×1080: 1 clip

## Content categories

- Buildings: 17
- Characters: 59
- Events: 16
- Story: 39
- Victory: 20
- Defeat: 16
- Root-level videos: 7

The archive includes building animations, character expressions, event cut-ins, story clips, victory/defeat screens, and root-level intro/background clips. The largest source file is `intro.webm` at 252,838,846 bytes.

## Xbox 360 integration decision

- These are source assets only; the RAR volumes and extracted video payloads are excluded from JTAG/GOD release packages.
- All 174 clips are WebM/VP8. 132 include Vorbis or Opus audio, 42 are video-only.
- The current `StrongholdHD.xex` does not contain a VP8/WebM playback subsystem. Copying `.webm` files into the game directory would not make them playable.
- The current disposition is `OFFLINE_TRANSCODE_CANDIDATE`, not `DIRECT_REPLACE`. If the original HD game flow requires these clips, choose and test an Xbox 360-compatible media format or bake appropriate short animations into textures. Conversion must be offline; validate timing, A/V synchronization, resolution, frame pacing and memory before runtime promotion.
- No video payload has been promoted into the runtime or release, and no gameplay gate was closed by this audit.

## Provenance

- Workflow source commit: `64e12b6284b67ed2278c81f8edbfe5272a93c67c`
- Audit artifact: `15979327796` (`stronghold-hd-video-media-audit`, 32,516 bytes, metadata-only)
- Complete local metadata inventory: `StrongholdHD_HD_VIDEO_Audit_2026-12-06.json`
- Local inventory SHA-256: `7255964ca516548c049d1cc2932f5c292dec5bffdf8b650f1b7d46dc8b384455`
