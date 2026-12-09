# V1 — Xenon VP8 decoder feasibility gate

Date: 2026-12-05
Branch: `audit/hd-video-21-volume-intake`
Status: **research complete; target compile and runtime feasibility NOT yet proven**

## Decision

Use upstream libvpx's VP8 decoder as the first candidate, but do not integrate it into the title yet. The official build documentation explicitly supports cross-compiling unlisted GNU architectures through `--target=generic-gnu` plus `CROSS`; its current named-target list includes `ppc64le-linux-gcc`, but does **not** list 32-bit big-endian Xbox 360 Xenon / XSDK. This makes a generic C build plausible, not verified.

The Xbox title is built with the pinned C-only XSDK toolchain (`powerpc-xsdk-elf-gcc`). The XSDK compiler, headers, libc, linker and generated objects must be used for the proof. A host `libvpx.a`, a Linux PowerPC build, a PPC64LE build, or an emulator-only build is not evidence of a Xenon-compatible library.

## Evidence reviewed

1. Upstream `webmproject/libvpx` README describes out-of-tree configure/make builds and generic GNU cross compilation:
   - `--target=generic-gnu`
   - `CROSS=<cross-prefix>`
   - compiler/binutils overrides via `CC`, `AR`, `AS`, `LD`
   - flags via `CFLAGS`, `ASFLAGS`, `LDFLAGS`
2. The README's named targets include `ppc64le-linux-gcc`, but no 32-bit big-endian Xenon target.
3. Upstream repository license is BSD 3-Clause. Before vendoring, preserve upstream copyright/license and verify the exact source revision's `LICENSE`, `PATENTS`, and `AUTHORS` files in the dependency manifest.
4. A separate ESP32 port demonstrates a trimmed C-only VP8 decoder configuration (`generic-gnu`, VP9 and encoder disabled, multithreading and post-processing disabled), plus careful memory/performance work. Its benchmark results are for ESP32 and must **not** be extrapolated to Xenon.
5. The current Stronghold Xbox target is C-only and uses CMake/Ninja + pinned XSDK. It currently has no WebM demuxer, VP8 decoder, FMV scheduler or audio output. Its Xenia profile is an offscreen renderer diagnostic, not video playback.

## Candidate configure experiment (not yet executed)

Run from an isolated libvpx source checkout and a separate build directory after the exact pinned XSDK toolchain is installed:

```sh
export CROSS=powerpc-xsdk-elf-
export CC=${CROSS}gcc
export AR=${CROSS}ar
export AS=${CROSS}as
export LD=${CROSS}gcc
export STRIP=${CROSS}strip

../libvpx/configure \
  --target=generic-gnu \
  --disable-vp9 \
  --disable-vp8-encoder \
  --disable-multithread \
  --disable-postproc \
  --disable-examples \
  --disable-tools \
  --disable-unit-tests \
  --disable-docs \
  --disable-install-docs
make -j"$(nproc)" V=1
```

This is a **candidate experiment**, not a guaranteed command line. Before accepting it:
- Inspect `config.log` and generated `vpx_config.h`; confirm the compiler really is `powerpc-xsdk-elf-gcc` and no host compiler or host headers leaked into the build.
- Confirm all linked objects are 32-bit big-endian PowerPC/Xenon-compatible ELF objects and inspect unresolved symbols.
- Confirm no unsupported assembly, OS threading, POSIX file I/O, dynamic loader or host runtime dependency enters the decoder archive.
- Verify the XSDK linker can link the decoder into a minimal opt-in XEX without modifying the normal game target.
- Record archive size, text/data/bss, peak decoder allocations, stack high-water mark, and worst-case frame decode time at the actual source video dimensions and frame rate.

If upstream configure rejects the XSDK compiler or emits incompatible objects, stop and build a narrowly scoped generic C-only VP8 decoder configuration. Do not copy ESP32-specific assembly, memory code or optimizations into the Xenon target without independent validation.

## Decoder-only scope

The first proof should decode elementary VP8 frames only. WebM demuxing, audio, scheduling, GPU upload and title integration are separate gates.

Minimum decoder proof:
- initialize and destroy a decoder repeatedly without leaks;
- decode a known VP8 key frame and inter frames from a redistributable test vector;
- compare output planes and strides against a trusted host libvpx decode (bit-exact where format and post-processing settings permit);
- exercise malformed/truncated input and resolution changes;
- test all source clip dimensions, profile, frame rate and loop-filter settings actually present in the 21-volume WebM collection;
- enforce bounded allocation and fail cleanly on allocation/decode errors.

## Memory and performance gates

Xbox 360 has a constrained memory budget shared with the game. Do not allocate a full-resolution RGBA frame inside the decoder. Keep decoder output in YUV planes, then convert/upload through a separately measured renderer adapter. Measure reference-frame allocation count and total bytes for each source resolution. No parallel decoding until single-thread timing and memory use are known.

A 30 FPS stream has a 33.3 ms frame budget, but the decoder cannot consume the entire budget: gameplay, audio, demux, conversion, upload and presentation also need time. Record median, p95 and worst-case decode time, not only average FPS. If the measured VP8 decoder cannot sustain the required source resolution/rate with headroom, preserve original files and report a compatibility limit; do not silently transcode them.

## Exit criteria

| Gate | Required evidence | Current |
|---|---|---|
| Source/configuration | Exact upstream revision, license files and configure log | Not pinned |
| Xenon compile | Generic C-only libvpx archive built with pinned XSDK | Not run |
| Link | Minimal opt-in XEX links decoder; normal title unchanged | Not run |
| Correctness | Test vectors match reference output; malformed input fails safely | Not run |
| Budget | Memory and p50/p95/worst decode timings on Xenon | Not measured |
| Xenia | Actual video diagnostic playback log (not static XEX scan) | Not run |
| Hardware | Physical RGH/JTAG playback test and manual record | Not run |

## Next implementation step

Pin an upstream libvpx release/commit and add a separate `STRONGHOLD_BUILD_VP8_PROBE` opt-in CMake target only after the XSDK generic-GNU compile succeeds. The probe must not be part of `StrongholdXbox360` by default. Keep the 21-volume WebM archive untouched; no video conversion or replacement is authorized.
