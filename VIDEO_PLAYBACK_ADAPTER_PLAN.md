# Video playback adapter — compatibility gate and integration plan

Status: DESIGN / NOT PLAYABLE YET  
Target: native Xbox 360 Xenon XEX2, Freeboot/RGH/JTAG  
Source set: `Stronghold HD VIDEO.part01–21.rar` only. Do not mix with the separate legacy `binks.part1–3.rar` set.

## Verified source facts

The isolated 21-volume intake branch records 174 WebM files. The prior source probe classified the video stream as VP8 at 30 fps; 132 files have audio and 42 are video-only. The set contains 95 filename-stem matches to the legacy BIK name inventory and 79 additional variants. A stem match is a mapping hint only: it does not prove equal content, timing, language, or gameplay role.

The archive masters are immutable inputs. No transcoding, remuxing, replacement, or runtime asset substitution is authorized by this milestone.

## Current native runtime boundary

The current Xbox 360 title has Xenos texture upload, GPU fence handling, frame pacing instrumentation, XAM controller polling, and an offscreen Xenia diagnostic profile. It has no video demuxer, VP8 decoder, audio mixer/output path, or FMV scheduler. The existing `main.c` renders still images and MAP previews; it does not provide a video playback API.

The WebM/VP8 sources are not directly consumable by the current SHBE image loader. SHBE is a still-image texture format, not a video container. The presence of 30 fps metadata does not make these files Xbox 360 compatible.

## Adapter boundary

The first adapter must separate game sequencing from codec and presentation:

- **Movie catalog:** maps original legacy movie identifiers/paths to verified source candidates. Mapping is explicit and ambiguity is an error; never choose by substring.
- **Demux interface:** supplies timestamped compressed packets and stream metadata. Container parsing is not part of the Xenos renderer.
- **Video decoder interface:** owns codec state and returns decoded frames with dimensions, pixel format, presentation timestamp, and explicit error status.
- **Audio decoder/output interface:** optional per movie; owns timestamps and bounded buffering. Silent clips must remain valid.
- **Frame conversion/upload:** converts only decoded frames into the Xenos-supported texture input; uses a bounded staging buffer, cache invalidation, and GPU fence discipline.
- **Playback clock:** monotonic clock with bounded A/V drift correction, frame-drop policy, pause/resume, seek policy, and deterministic end-of-stream handling.
- **Game integration:** a non-blocking state machine (OPEN → PREROLL → PLAYING → DRAINING → COMPLETE / FAILED) that returns control to the campaign/menu state on completion or decoder failure.
- **Fallback:** if the decoder or asset is unavailable, log a structured failure and continue safely; do not hang the main game loop.

The codec backend is intentionally unresolved. Do not select or link a decoder until its license, Xenon compiler support, memory footprint, worst-case decode time, and audio path have been verified. In particular, do not treat the host FFmpeg probe as evidence that FFmpeg/libvpx can be built or perform adequately on Xenon.

## Required validation gates

### Gate V0 — source identity and mapping
- Verify the extracted source manifest against the 21 immutable Git archive blobs.
- Preserve archive SHA-256, per-file SHA-256, and full ffprobe metadata.
- Compare each candidate against the legacy movie inventory by exact stem, then manually validate semantic identity; report unmatched and ambiguous entries.
- No media writes.

### Gate V1 — codec feasibility (host + Xenon toolchain)
- Pin an open-source demux/decode implementation and exact revision.
- Build a minimal decoder harness for the pinned Xenon toolchain without Xenos rendering.
- Prove bounded allocation and cleanup under malformed/truncated packet tests.
- Measure decode time and peak memory on representative 720p and highest-resolution source clips.
- If the codec cannot meet the frame budget, stop and document the failure. Do not generate replacement media as a workaround in this gate.

### Gate V2 — Xenia renderer integration
- Add a dedicated opt-in Xenia video diagnostic target; do not change the default game title.
- Feed decoder output into a small Xenos texture and present timestamped frames.
- Validate color conversion, stride, orientation, frame pacing, dropped-frame count, memory plateau, pause/resume, and end-of-stream.
- Test audio/video sync separately; a silent video-only renderer test is not full FMV acceptance.
- Capture Xenia logs and a reproducible test manifest. A successful XEX build or static scan is not a playback test.

### Gate V3 — physical Xbox 360
- Run the same clip matrix on Freeboot/RGH/JTAG hardware.
- Verify sustained playback, audio, controls/skip behavior, return-to-game, and memory stability.
- Only after V3 may the team decide whether any source asset adaptation is necessary. Any later conversion must be a separate, opt-in artifact set with source-to-output hashes and must never overwrite the originals.

## Acceptance matrix

| Capability | Current state |
|---|---|
| 21-volume archive inventory | Prior intake recorded |
| WebM/VP8 source probe | Prior host probe recorded |
| Original source preservation | Required; no modifications |
| Native demux | Not implemented |
| Xenon VP8 decoder | Not selected or validated |
| Xenos video frame upload | Not implemented |
| FMV audio output | Not implemented |
| Xenia playback test | Not run |
| Physical Xbox 360 playback | Not run |

## Immediate next implementation task

Complete Gate V1 feasibility before writing the renderer adapter. The current repository's `tools/hd_video_runtime_pack.py` creates H.264/AAC MP4 derivatives; it is deliberately outside this milestone and must not be run or wired into the game while the no-transcode compatibility gate remains in force.
