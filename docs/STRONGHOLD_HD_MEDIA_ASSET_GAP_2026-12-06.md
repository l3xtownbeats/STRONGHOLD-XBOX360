# Stronghold HD — media asset gap audit (2026-12-06)

## Finding

The pinned source archive contains the original PE32 executable, Miles Sound System DLL and Bink DLL, but **contains none of the media files referenced by the executable**. This is a verified source-package gap, not an XDK or HLE implementation issue.

Source archive:
- `Stronghold HD.rar`: 132,672,590 bytes
- SHA-256: `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`
- Extracted: 918 files / 247,952,164 bytes
- Extracted manifest SHA-256: `1c2815f3889c8afbb31761fc15565f31a9055e675c4d9dbe2e4d9751f0512cc4`

The extracted extension inventory contains 534 `.tgx`, 180 `.gm1`, 179 `.map`, and the executable/DLL/support files. It contains **0 `.wav`, 0 `.raw`, and 0 `.bik` files**. Both `fx/` and `miles/` directories are absent.

Machine-readable evidence: `STRONGHOLD_HD_MEDIA_ASSET_AUDIT_2026-12-06.json`.

## PE32 media references

The pinned `Stronghold.exe` (2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`) contains these unique ASCII media-path references:

| Format | Unique references in PE32 | Files in supplied source tree | Missing |
|---|---:|---:|---:|
| `.wav` | 1,787 | 0 | 1,787 |
| `.raw` | 45 | 0 | 45 |
| `.bik` | 221 | 0 | 221 |

Examples include `fx\\speech\\General_message17.wav`, `fx\\music\\german_easter1.raw`, `intro.bik`, `st105_bear_cave.bik` and `chimp01_peasant.bik`.

The archive does contain the runtime libraries:
- `Mss32.dll`: 348,160 bytes, SHA-256 `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd`
- `binkw32.dll`: 310,835 bytes, SHA-256 `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48`

Having the DLLs does not provide the WAV/RAW/BIK content they are expected to load.

## Static audio initialization evidence

The PE32 callsite at `0x00468F70` passes the string `miles` at VA `0x005591CC` to `AIL_set_redist_directory`, then calls `AIL_startup`.

At `0x00468FD8`, the game calls `AIL_waveOutOpen` with a `WAVEFORMATEX` structure configured as:
- PCM (`WAVE_FORMAT_PCM`)
- 44,100 Hz
- stereo
- 16-bit samples
- 176,400 bytes/sec
- 4-byte block alignment

The return value controls the audio-enabled flag: zero marks audio available; nonzero clears the flag and takes a no-audio initialization branch. This makes an audio-disabled startup plausible, but it has not yet been validated by executing the original game entrypoint.

The subsequent `AIL_minimum_sample_buffer_size` call uses 22,050 Hz (`0x5622`) and format argument 3; the returned size is clamped to at least 64 KiB before two locked allocations.

Music is streamed from `fx\\music\\*.raw` through `AIL_open_stream`. The PE has a special case for `fx\\music\\german_easter1.raw`: it selects sample type 5 and ADPCM block size `0x200`; the stream playback rate is set to 22,050 Hz. WAV sample loading uses `AIL_set_named_sample_file` with the `.wav` extension and file offset/length metadata.

## Video path

The PE references 221 unique `.bik` names, including the intro and many building/unit animation clips. The Bink DLL is present, but none of those BIK files are in the source archive. A null-handle guard exists in the playback loop, but `BinkSetVolume` may still receive the open result before the playback guard; therefore a no-video fallback is not yet proven safe.

## Engineering impact

1. **Full audio/video acceptance is blocked** until the complete legitimate media asset set is available.
2. The current source archive is sufficient for PE32 code analysis and the existing TGX/GM1/MAP work, but it is not a complete runtime asset package.
3. The first no-audio/no-video single-player fallback may be testable because the executable has failure branches, but this must be validated against the lifted startup path. Do not claim it works yet.
4. Do not synthesize, rename, or substitute media files. A clean-room Miles/XAudio2 adapter and Bink fallback can only provide correct playback when the original media is present.
5. The missing media escalation remains: obtain the complete source asset repository or a complete legitimate GOG installation, then pin an immutable commit and SHA-256 manifest. The private asset read token must remain in CI secrets and must never be exposed in chat or logs.

The current `StrongholdHD.xex` remains a diagnostic asset-probe XEX, not a playable port. No G3/Gate-B media acceptance or physical-console gameplay test has passed.


## Superseding source discovery — expanded HD media-bearing archive (2026-12-06)

The zero-media finding above applies specifically to the smaller Library file `Stronghold HD.rar` (132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89cc9f8e5a3f??`). A separate expanded owner-authorized set was located in GitHub `ARHIVE/Stronghold HD.part01.rar` … `part23.rar`. It passed RAR5 CRC and extraction in workflow run `47632881547`.

The expanded set contains:
- 1,933 WAV (1,933/1,933 RIFF/WAVE header validation PASS; 1,251 in `fx/speech/`, 682 other FX);
- 41 music RAW (41/45 unique RAW names referenced in the exact HD PE; four absent: `demopiece 22k.raw`, `german_easter1.raw`, `stainedglass3.raw`, `strhld2_22k.raw`);
- 95 BIK (95/95 ffprobe PASS; the PE names 221 unique BIK paths; full name coverage is not proven);
- 180 GM1, 527 TGX and 104 MAP in the expanded extraction inventory.

The exact music stream callsite at `0x00467BE0` passes HDIGDRIVER, the caller's filename and `stream_mem=0` to `AIL_open_stream`, but the call path does not explicitly set the sample format. The RAW payload encoding is therefore not yet proven. The BIK files include 41 Bink Audio RDFT tracks and 54 video-only clips.

The complete v2 metadata-only audit artifact is `15980521790` (ZIP SHA-256 `3b5e89260c0d973aed8d067887f95c8ef81b37d477c7f7aad9b43a396ccda025`). No extracted media payload was uploaded, wired into the XEX, or added to a distribution package. The prior zero-media assessment remains valid for the 132 MB Library archive, but must not be generalized to the expanded 23-volume set.

**Acceptance remains blocked:** WAV language/event mapping, Miles RAW decoding, Bink runtime playback, exact BIK filename coverage, A/V synchronization and Xenos budget measurements are not complete. G6 remains open.
