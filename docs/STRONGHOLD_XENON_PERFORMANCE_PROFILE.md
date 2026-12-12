# Stronghold HD — Xenon performance profiling and backend policy

## Purpose

This change adds measurement before optimization. The current XEX is an incremental asset/renderer and guest-runtime
probe; it is not yet a playable Stronghold campaign. Results from the diagnostic viewer or an isolated Xenia run must be
labelled with that workload and must not be presented as gameplay benchmarks.

## Measurement streams and target isolation

The default `StrongholdHD.xex` does not compile or link `frame_profile.c`; CPU frame-percentile and stage-timer calls are
compiled out. This keeps instrumentation clock reads, profiler state and per-window telemetry out of the normal title.

The opt-in `StrongholdHDPerfProfile.xex` contains CPU frame/stage profiling and the serialized Xenos GPU timestamp
path. `StrongholdXeniaProfile.xex` contains CPU frame/stage profiling for offscreen emulator diagnostics, without the
hardware GPU timestamp boundaries. The normal Aurora package stages only `StrongholdHD.xex`.

Each completed one-second frame window in a profile-enabled diagnostic XEX logs:

- PERF_FRAME_WINDOW: FPS in milli-FPS, average/median/p95/p99/max frame time and frames over 50 ms. Whole-frame
  percentile values use a fixed 64-sample ring and nearest-rank p50/p95/p99.
- PERF_FRAME_STAGE: input, frame preparation/guest-frame handoff, front-buffer acquire, CPU draw, present-end/queueing,
  and explicit GPU-fence waits. Each stage reports a full-window average/max and nearest-rank p50/p95/p99 over its
  most recent 64 samples. Samples use fixed-size storage; no per-frame heap allocations occur.
- PERF_GPU_WINDOW: XSDK command-processor dwords, dwords/frame, kicks, ring waits and wait time, swap submissions,
  XAM system draws and pending swap fences.
- PERF_PRESENT_WINDOW: vblanks, flips, missed vblanks, late flips, system frames, present wait high-water mark and
  first late-frame vblank/scanline since title open.
- PERF_GPU_TIME_WINDOW (only in the separate GPU-timestamp profiling XEX): GPU-clock duration around draw/submit/present
  work, sample count and dropped samples.

The GPU timestamp option is deliberately OFF for the primary StrongholdHD XEX. Fast Track builds a separate
StrongholdHDPerfProfile XEX with both `STRONGHOLD_ENABLE_FRAME_PROFILE` and
`STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS` enabled; it is never staged in the Aurora folder or included in a release.
For a private repository, CI uploads it as a separate short-lived Actions artifact for manual FreeBoot profiling. A
manual build can opt the primary target into both modules by setting `STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS=ON`;
do not use that diagnostic configuration as the release build. The profile target uses XSDK's hardware clock with idle
timestamp boundaries, matching Vulkan4Xenon's profiler technique. The writeback is a
high/low/high triple and a sample is complete only after both high words arrive; the low word is not a sentinel because
0xFFFFFFFF is valid immediately before wrap. Those boundaries can serialize GPU work, so use that dedicated diagnostic
build when gathering GPU timings; do not infer production frame pacing from that build alone.

## Measurement protocol

1. Run the same executable, display mode, resolution, resource set and input trace for each comparison.
2. Warm up at least 60 frames, then measure at least 600 frames (10 seconds), preserving logs and the exact XEX SHA-256.
3. Compare median and p95/p99 CPU frame time, GPU time, draw/submit time, ring waits, VBlank misses and buffer wait time.
4. Repeat each workload at least three times; report median-of-runs and retain outliers rather than discarding them.
5. Compare screenshots or image hashes at fixed checkpoints. A faster renderer that changes colours, alpha, texture
   addressing, z-order or UI layout is a regression, not an optimization.

## XSDK and Vulkan4Xenon decision

The primary rendering path remains XSDK's direct Xenos GPU interface. Vulkan4Xenon is a Vulkan 1.0 subset implemented on
that same XSDK GPU layer; it is not a separate GPU driver and does not provide a DirectX 10 runtime. Use its existing
vkbench methodology to compare equivalent scene submissions through raw XSDK and Vulkan4Xenon, then extend the benchmark
with representative Stronghold batches, texture formats and terrain/UI scenes. Switch or adopt Vulkan4Xenon for a
production path only when image comparison passes and repeated hardware measurements show a material win.

The Xbox 360 target uses the Xenos/XDK-era graphics model through XSDK. Desktop DirectX 10 is not a deployable target
API for this console. Do not design shaders around DirectX 10-only features.

## Texture policy

XSDK exposes Xenos-native DXT1, DXT3 and DXT5 formats. Prefer uploading already-compatible compressed source data
without decode/re-encode when the original TGX format, block ordering, mip layout, swizzle, alpha mode and colour
interpretation are proven equivalent. Otherwise decode into the verified intermediate format first. Never choose DXT
solely to reduce bytes: compare reference images, transparency, edge blocks and every mip level.

## Memory and threading policy

- Keep large CPU allocations 16-byte aligned; the pinned XSDK newlib revision provides its VMX-safe 16-byte malloc alignment.
- Xenos GPU allocations consume 64 KiB pages. Pool small GPU buffers into a few persistent allocations rather than
  creating many tiny independent allocations.
- Never write a vertex/index/texture range while queued GPU work may still read it; use fences at ownership boundaries.
- Keep GPU API calls on one drawing thread. The guest CPU worker and resource decoding may run separately only where
  ownership, event hand-off and deterministic frame delivery are explicit.
- Treat synchronous archive/resource reads as a profiling target first. Add asynchronous I/O only after load-time traces
  prove storage stalls and the XSDK file API lifetime and overlap rules are documented.

## Optimization gates

A proposed algorithm, shader, batching or texture change must include: baseline and post-change measurements, exact
workload, image-equivalence result, memory delta, failure/timeout behaviour and a hardware/Xenia result labelled by
environment. The diagnostic measurements establish where to optimize; they do not themselves prove that an algorithm
has been improved.

Clover360 is a reference implementation, not a library dependency to link into Stronghold. Reuse its separation of
offline asset conversion from console runtime and its useful diagnostics; keep Stronghold-specific runtime and source
assets separate.

The Homebrew App Catalogue is the release/package reference: package only the Stronghold-owned executable and tools;
players supply their own original game data. Verify every package file SHA-256, FATX path/name limits and Aurora folder
layout. Do not include the copyrighted game corpus in a public package.
