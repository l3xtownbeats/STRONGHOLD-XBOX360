# Stronghold HD — WinMM audio callback lift V1

Date: 2026-12-05

## Exact executable

- Input: supplied Stronghold HD `Stronghold.exe`
- Size: 2,787,616 bytes
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- PE32/i386; preferred image base `0x00400000`

## Lift target

Guest VA `0x00467F70` is the function callback passed to WinMM's periodic
`timeSetEvent` registration. The observed registration requests a 50 ms
period, 10 ms resolution, `dwUser=0`, and `TIME_PERIODIC`.

The callback is a 32-bit stdcall routine with five DWORD arguments and ends
with `RET 0x14`. It performs the following guest-side work:

1. Checks the audio shutdown/global flag at `0x008586D8`.
2. Checks the callback re-entry guard at `0x008586DC`.
3. Checks the audio-enabled global at `0x009DDE28`.
4. Checks the per-callback skip flag at `0x009DDF7C`, then sets the re-entry
   guard before touching the sample state.
5. Checks the sample-active global at `0x009DDE40`.
6. Loads the sample handle from `0x009DDF90` and resolves the
   `AIL_sample_status` IAT slot at `0x005522FC`.
7. Dispatches the returned status: status 4 calls guest VA `0x00467360`;
   other status values call guest VA `0x0041E890`.
8. Clears the re-entry guard and returns with the original 20-byte stdcall
   stack cleanup.

The lift never casts a guest VA to a host function pointer. IAT and internal
callee targets are read as guest addresses and resolved through the explicit
guest dispatch table. Missing entries fail closed and the callback-owned
re-entry word is cleared on the error path.

## Test coverage

`xbox360/tests/test_stronghold_hd_lift_00467F70.c` exercises both
`AIL_sample_status` branches, early shutdown/re-entry/audio-disabled returns,
skip and inactive-sample handling, the callback's five-argument stack cleanup,
and missing Miles IAT targets. The idle path now uses the real guest lifts
`0x0041E890`, `0x004664A0`, `0x00535878`, and `0x005357E1`. The sample-stop
scenario allocates real guest HD handle entries 7 and 9, maps the paged handle
table at `0x016420C8/0x016420E0`, and routes both cdecl release calls through
the guest dispatcher into the translated handle manager. The only remaining
host fixtures in that scenario are the OS-facing `CloseHandle` implementation
and the Miles `AIL_end_sample` export at IAT `0x00552300`; the guest handle
table algorithm itself is no longer replaced by a synthetic callback. The
callback test also covers the `CloseHandle` failure path, verifies that the
HD entry flag byte is cleared, and checks preservation of the OS LastError.

The stream path `0x00467360` now contains a first-stage lift of the object-state
guards and the `AIL_sample_buffer_ready` import at `0x005522B8`. Its
no-buffer (`EAX == 0xFFFFFFFF`) branch returns normally. A ready buffer still
fails closed at `0x00467390` until the sample-copy helper and
`AIL_load_sample_buffer` path are recovered.

The Native asset/TGX regression run `47535942427` completed successfully and
recorded `stronghold_hd_lift_00467F70: PASS` after the callback test was wired
to the real guest handle-manager lifts. The run also recorded
`stronghold_hd_resource_lifts: PASS`, `clock_hle: PASS`, and
`win32_hle_registry: PASS`.

## Remaining audio gates

- `0x00467360` is only partially lifted: the no-buffer branch is covered, but
  the ready-buffer branch still needs the actual sample-copy routine and
  `AIL_load_sample_buffer` integration.
- The exact cleanup call at `0x004664D7` is `AIL_end_sample` at IAT
  `0x00552300`. `AIL_stop_sample` is a separate import at `0x005522D8` and is
  not the function called by this cleanup branch.
- The resource-release and OS-handle close lifts now have host regression
  coverage through `0x00535878` and `0x005357E1`. The actual Xenon implementation
  still needs a real kernel-handle adapter and physical-console validation.
- Other internal streaming callees, including `0x00468A60`, `0x00467150`,
  and `0x005370BE`, remain open before the stream branch can run end-to-end.
- The callback is not linked into production `STRONGHOLD_SOURCES`; no
  physical Xbox 360 audio playback or completed Miles runtime is claimed.

This is a verified host-side callback slice, not a finished audio subsystem.
