# Stronghold HD 1.11 — Bink no-video fallback audit

Date: 2026-12-06  
Source PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
CFG artifact: `StrongholdHD-PE32-CFG-b5708e3d09cb3d7ba576719ed75886d83f5990e1.zip`  
Method: inspect exact-catalog instruction blocks and caller extents; no Bink DLL was executed.

## Source-package constraint

The pinned `Stronghold HD.rar` contains 0 `.bik` files, while the exact PE32 executable contains 221 unique BIK path references. The Bink DLL is present, but none of the referenced media files are. Full video/animation playback therefore remains blocked.

## Audio-driver failure branch is explicit

The PE32 function at `0x00468F70` performs this sequence:

1. Calls `AIL_set_redist_directory("miles")` at `0x00468F7E`.
2. Calls `AIL_startup()` at `0x00468F89`.
3. Calls `AIL_waveOutOpen` at `0x00468FD8` with device `-1`, an output-handle pointer, and a 44,100 Hz stereo 16-bit PCM format.
4. Stores `1` in `[ESI+8]` only when `AIL_waveOutOpen` returns zero; otherwise stores `0`.
5. Calls helper `0x00408300` to configure Bink's sound-system callback.
6. Tests `[ESI+8]` at `0x00468FF7`. When zero, it branches directly to `0x00469136` and returns.

That failure branch bypasses the subsequent sample/stream initialization, including the loop that allocates sample handles, the 22,050 Hz minimum-buffer request, two locked sample-buffer allocations, and sample callback setup. This materially supports an audio-disabled startup path. It is still static control-flow evidence, not execution of the original PE32 entrypoint.

Helper `0x00408300` calls `BinkSetSoundSystem(BinkOpenMiles, parameter)` at `0x00408314`. The no-audio adapter returns failure and does not manufacture a sound callback or driver.

## Bink video open and immediate null-handle call

Function `0x004083C0`:

- Obtains the video-path pointer from the game object using `0x0045BF90`.
- Calls `BinkOpen(path, 0x80000)` at `0x00408411` or `0x0040842D`.
- Stores the returned HBINK at `[ESI + EDI*4 + 0x48]`.
- Immediately invokes `BinkSetVolume(handle, 0, 0)` indirectly at `0x0040843A`, before a null check.

Therefore, merely returning NULL from BinkOpen is insufficient: BinkSetVolume must tolerate NULL. The no-video HLE implements that exact case as a no-op. It never creates a fake HBINK.

## Frame-loop and cleanup guards

In `0x004084B0` the loop checks the handle at `[ESI+0x10]` before the frame APIs. A NULL handle takes the skip path before BinkWait/DoFrame/NextFrame/CopyToBuffer. The close helper `0x00408320` also tests its stored handle before calling BinkClose.

The no-video handlers use these contracts:
- `BinkOpen`: return NULL.
- `BinkOpenMiles`: return NULL; no audio device.
- `BinkSetSoundSystem`: return failure (zero).
- `BinkSetVolume`: no-op for NULL; non-NULL handle faults closed.
- `BinkClose` and `BinkNextFrame`: no-op for NULL; non-NULL handle faults closed.
- `BinkWait`: return 1 (not ready) for NULL; non-NULL handle faults closed.
- `BinkDoFrame`, `BinkPause`, `BinkCopyToBuffer`: return failure for NULL; non-NULL handle faults closed.
- `BinkDDSurfaceType`: return zero; this does not implement Bink surface negotiation.

All 11 exact decorated imports are bound to explicit no-video handlers. Host tests verify decorated-name resolution, stdcall argument cleanup, NULL open results, the immediate NULL BinkSetVolume call, and non-success frame results.

## Important limits

1. This is a **diagnostic no-video fallback**, not a Bink decoder or video renderer.
2. The two `BinkDDSurfaceType` callsites are in renderer initialization (`0x0045D4DA`, `0x0045D595`); returning zero may alter the Bink-specific surface-type global. That interaction is not runtime validated.
3. The 221 absent BIK files include names that appear to represent both cutscenes and in-game animated content. No claim is made that gameplay visuals are complete without them.
4. The fallback is not a release gate closure. No Xenia gameplay or physical-console test has passed.
5. Do not remove the fallback or claim video support until the complete legitimate BIK set is restored and a real Bink/Xenos decode-and-present path is implemented.

## API signature cross-check

Decorated stdcall byte counts were cross-checked against the exact import names and public Bink SDK declarations for BinkOpen, BinkSetSoundSystem, BinkOpenMiles, BinkClose, BinkWait, BinkDoFrame, BinkPause, BinkCopyToBuffer, BinkSetVolume, and BinkNextFrame. This is signature evidence only; it is not evidence that the proprietary DLL's internal behavior has been emulated.
