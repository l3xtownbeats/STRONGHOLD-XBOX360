# Stronghold HD GameData staging — repository archive subset

The private-only JTAG release workflow stages the pinned 23-volume repository archive
root into StrongholdHD/GameData byte-for-byte, excluding Windows executable/library
modules. This repository archive is a verified subset, not the complete HD source set: it
contains 104 MAP files, while the separately audited Library copy contains 179 MAP files.
Therefore this staging pass must not be described as complete campaign GameData. The original
PE32 image is preserved as Stronghold.exe.bin and checked against its pinned size and SHA-256.

## Preserved source sets

- Core extracted Stronghold HD installation root: campaign/mission data and every MAP/GM1/TGX file present in this repository archive subset (104 MAP, 180 GM1, 527 TGX); the separate 179-map Library source remains to be integrated,
  interface/font assets, help, stronghold.mlb, and sh.tex.
- HD audio/video media: 1,933 WAV, 41 RAW, 95 BIK from the CRC-tested 23-volume
  Stronghold HD archive. These are copied byte-for-byte with individual SHA-256
  manifests. Four PE-referenced RAW names are absent from the supplied HD archive;
  the staging manifest records this. RAW playback is not claimed.
- HD VIDEO: all 174 original WebM files from the separate CRC-tested 21-volume
  HD VIDEO archive are preserved under GameData/video-source/, with individual
  SHA-256 checks and ffprobe stream metadata.

HD_CORE_ASSET_MANIFEST.json records every byte-identical core file and counts
MAP/GM1/TGX resources. HD_MEDIA_SHA256.json records the WAV/RAW/BIK sources.
HD_VIDEO_SOURCE_SHA256.json records the WebM sources and explicitly marks them
SOURCE_ONLY_NOT_RUNTIME_PLAYBACK.

## Runtime status

Staging all original source files is not the same as connecting every subsystem
to the game loop. The current XEX does not yet decode WebM/VP8/Vorbis/Opus; the
BIK and RAW playback paths also remain unverified. The 104 repository-archive maps and
campaign assets are present in GameData; 75 maps from the separately audited 179-map Library source are not yet integrated. A complete campaign/mission runtime,
AI, economy, construction, units, save flow, and original guest bootstrap still
require implementation and validation.

The workflow keeps the HD VIDEO originals in a separate video-source/ directory
so the engine cannot mistake them for already-supported Bink media. No Stronghold
2001 or Definitive Edition assets are used as replacements.

## Distribution policy

The source RAR volumes and extracted copyrighted payloads are never committed
or uploaded by a public Actions run. The JTAG GameData ZIP workflow remains
private-repository-only. CI staging tests use synthetic fixtures and do not
publish game assets.
