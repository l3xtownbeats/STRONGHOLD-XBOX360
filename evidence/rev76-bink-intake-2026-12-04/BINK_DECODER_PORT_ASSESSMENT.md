# Bink decoder port assessment — REV.76 APEX

Date: 2026-12-04

## Candidate

Candidate: libbinkdec from RobertBeckebans/RBDOOM-3-BFG, pinned inspection ref `ea29c006e84fedcc0e7c173c383a087ce0a8c0d5` (master at inspection time). The upstream tree contains separate Bink video and audio decoders, a bit reader, Huffman VLC code, and C FFT/DCT/MDCT/RDFT support. The public API exposes frame dimensions/rate/count, sequential YUV frame decode, seeking, audio track metadata and PCM sample output.

Upstream files inspected:
- include: BinkAudio.h, BinkDecoder.h, BinkVideo.h, BitReader.h, FileStream.h, HuffmanVLC.h, LogError.h, Util.h, FFmpeg_includes.h, binkdata.h, avfft.h, dct.h, dct32.h, fft-internal.h, fft.h, rdft.h
- C++ sources: BinkAudio.cpp, BinkDecoder.cpp, BinkVideo.cpp, BitReader.cpp, FileStream.cpp, HuffmanVLC.cpp, LogError.cpp, Util.cpp
- C sources: avfft.c, dct.c, dct32.c, fft.c, mdct.c, rdft.c
- License text: neo/libs/libbinkdec/COPYING

## Port blockers — do not link upstream unchanged

1. File I/O: upstream FileStream wraps std::ifstream. Replace it with an adapter over xbox360/platform_file.h StrongholdPlatformStream and its NtReadFile-backed read_at/stream_read methods. No std::ifstream, POSIX file calls, or host filesystem fallback in the Xbox target.
2. Endianness: upstream FileStream::ReadUint32LE/BE and ReadUint16LE/BE read bytes directly into native integers and use byte-swap assumptions designed for little-endian hosts. Xenon is big-endian. Rewrite these methods using explicit byte assembly and test each LE/BE primitive using byte fixtures before decoding any frame.
3. Build language: the current xbox360/CMakeLists.txt declares project(... C) and the Xbox target is C-only. The candidate contains both .cpp and .c translation units. Confirm the pinned XSDK C++ compiler/runtime and C++ standard-library availability before enabling CXX; do not silently mix unsupported STL/runtime imports into the XEX.
4. Allocation discipline: upstream uses std::vector, new/delete and variable-sized frame/audio/plane buffers. Move all open-time allocations into a bounded decoder arena or exact preallocated buffers; prove no heap allocation occurs in frame decode or audio pull. Bound nFrames, largestFrameSize, dimensions, number of audio tracks and all multiplication before allocation.
5. API ownership: the sample API keeps a global vector of decoder instances. Replace global singleton-style handles with one owned decoder context and explicit lifetime; make invalid handle/seek/read errors return deterministic status instead of indexing unchecked vectors.
6. Rendering/audio adapters: decoder video output is planar YUV. Define and test the YUV-to-Xenos upload/convert path and frame pacing. Bink audio output is PCM; connect it to the existing XAudio2/XMA layer through a bounded streaming queue, not a full-file buffer.
7. Format support: upstream defines BIKf, BIKg, BIKh and BIKi IDs and labels BIKb unsupported. The 95 archived file payload headers have not yet been decompressed/inspected, so compatibility with the actual media is NOT VERIFIED.

## License boundary

Upstream source headers identify libbinkdec as LGPL-2.1-or-later and the repository supplies COPYING. Retain notices and license text. For a statically linked XEX, review and satisfy LGPL distribution requirements for the library source/changes and the relinkable application materials; do not relicense the upstream source or strip notices by assumption. The game media has separate proprietary provenance and must remain private.

## Required validation before M7 integration

- Extract at least intro.bik, victory_win_game.bik, one building video and one character line into a private source-locked workspace; verify every RAR member data CRC and record SHA-256 of each extracted file.
- Confirm the actual Bink magic/version, frame dimensions, frame rate, frame count, audio tracks and codec flags from each extracted file.
- Build host reference tests that decode first, middle and final frames plus audio blocks; compare deterministic frame/audio checksums against an independent decoder.
- Cross-build the NT-stream adapter and endian primitives; host tests alone do not establish Xenos playback.
- Measure Xenos conversion cost, decoded frame buffers and XAudio2 queue memory against the REV.76 budget; test seek, loop, skip and EOF/error paths.
- Only after these pass, wire a video state machine into main.c. Keep the current title behavior unchanged until Xenia/console runtime evidence exists.

## Current disposition

Status: CANDIDATE_IDENTIFIED; XENON_PORT_NOT_STARTED; RUNTIME_NOT_INTEGRATED; NO_XEX_CHANGE. This assessment does not close M7, R93, G7 or release authorization.
