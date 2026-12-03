# External Stronghold Engine Reference Audit

Date: 2026-12-04
Target: REV.70 SINGULARITY, Xbox 360 FreeBoot
Status: research only; no external implementation code copied.

## Pinned reference

Repository: https://github.com/sourcehold/Sourcehold
Revision: 779cc325103148eb85f1ae16790c196d50d5059e
License at pinned revision: MIT (LICENSE)
Project README describes the implementation as early-stage and explicitly not intended to be a 100% accurate source port. Treat it as a format/behavior reference, not as semantic ground truth.

Relevant pinned files and Git blob IDs:
- src/Parsers/Gm1File.cpp — 55866b22395b87918ed3ae8b40820b380cb70431
- src/Parsers/MapFile.cpp — a57da7959f08933e300cde827d47b13980c9ef74
- src/Parsers/TgxFile.cpp — 4dbc88eb99bf49bc17dabfab1f4bbd35748dfcfd
- src/Audio/Effect.cpp — 4b93712b4f4f78259c0e746c962bab5327a6ea3d
- src/Audio/Song.cpp — 67950fb7aea3984abc2fcdab33d447404d59dccc
- src/Rendering/BinkVideo.cpp — f9e91faa1741c08c2287ccaaceb01cb13d5c7cb0

## Findings useful to REV.70

### GM1
The reference parser confirms the 16-byte image-header field ordering used in GM1 collections and the distinction between interface, animation, tile, font, and uncompressed entry types. It groups tile collections using the first part's parts-count and computes per-part offsets relative to collection bounds. This is useful as a differential reference only; the Xbox port must retain bounds checks, streaming reads, explicit endianness, and the project's GM1 oracle tests.

### MAP
The reference parser uses PKWARE blast section decompression and reads a preview palette/index plane. Its implementation is not safe to transplant:
- compressed input cap is a hard-coded 32 KiB TODO;
- decompressed allocation trusts header.uncompressedLen;
- callback boundary logic should be independently reviewed;
- CRC implementation shown in the pinned file returns 0 unconditionally.
The project's independently audited 63-map preview results and MAP geometry audit remain the acceptance basis. Do not copy the reference CRC behavior or treat preview parsing as complete map semantics.

### TGX
The reference confirms a tokenized run decoder and a width/height header. It reads the remaining file into a single buffer. The Xbox implementation must retain bounded streaming and validate every token/run against both input and output limits.

### Audio and Bink
The reference uses FFmpeg for streamed audio/video paths, but its Song implementation reads the whole song through FILE/fseek/ftell and allocates the full file; the effect and Bink paths are desktop-library dependent. This is architectural evidence only. REV.70 must use its approved Xbox-native audio/video path and platform Nt* file I/O; no fopen/fseek or desktop FFmpeg dependency in the Xbox target.

## Integration rules

1. Do not copy external code merely because it compiles on desktop.
2. Keep the project's Xbox-only Nt* filesystem boundary and <=8 MiB individual-read rule.
3. Keep all decompression and parsing bounded by validated source and destination sizes.
4. Preserve explicit little-/big-endian handling per format; never rely on host struct layout.
5. External references do not establish original asset provenance, retail Xbox compatibility, Xenia compatibility, or milestone PASS.
6. No proprietary game assets are included in this repository.

## Additional references

- https://github.com/sourcehold/sourcehold-maps — independent MAP format research; pinned separately in SOURCE_LOCK.json.
- https://github.com/LordVonAdel/stronghold-gm1 — independent GM1/TGX converter reference; inspect license and pin exact revision before any code reuse.
- https://www.rtsmuseum.com/docs/en/stronghold-formats — format overview and references to GM1/TGX tooling.

