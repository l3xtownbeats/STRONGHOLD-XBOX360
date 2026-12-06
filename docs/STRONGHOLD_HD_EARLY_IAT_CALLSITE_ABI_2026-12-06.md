# Stronghold HD 1.11 — early unresolved IAT call-site ABI notes

Date: 2026-12-06  
Source PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
Evidence: pinned PCRecomp catalog, direct-call closure audit and instruction records restricted to the callers' declared extents.

These are raw call-site observations for adapter design. They are not HLE implementations and do not infer successful return semantics where the caller's control flow does not establish them.

## 1. Miles / MSS32 audio initialization — depth 1 from WinMain

Caller: `0x00468F70`, 462 bytes; direct parent: WinMain candidate `0x00530960`.

| IAT import | Call VA | Observed setup immediately before call | Caller use of result |
|---|---:|---|---|
| `_AIL_set_redist_directory@4` | `0x00468F7E` | Pushes pointer `0x005591CC` as its sole argument; exact PE string at that VA is `miles` | Return not immediately tested; internal call follows |
| `_AIL_startup@0` | `0x00468F89` | No arguments | Subsequent audio setup continues |
| `_AIL_waveOutOpen@16` | `0x00468FD8` | Four stack args; output handle pointer is `ESI+4`; device argument `-1`; callback argument `0`; format pointer `0x008586F4` | EAX is tested; zero path writes 1 to `[ESI+8]` |
| `_AIL_minimum_sample_buffer_size@12` | `0x0046907C` | Three stack args pushed: current sample-format value, `0x5622`, and `3` | EAX is compared with `0x10000`; caller clamps stored size to at least 64 KiB |

The WAVEFORMATEX-like structure written at `0x008586F4` before AIL_waveOutOpen has:
- Channels: 2
- Sample rate: 44,100 Hz
- Average bytes/sec: `0x2B110` (176,400)
- Block align: 4
- Bits/sample: 16

This is concrete evidence that the first audio adapter path must support stereo 44.1 kHz 16-bit PCM configuration, a device-selection value of -1, an output-handle pointer, and the caller's observed return-value behavior. It does not establish the full Miles stream/sample API contract.

## 2. Bink video frame path — depth 1 from WinMain

Callers: `0x004084B0` (508 bytes) and `0x004086B0`; both are direct children of WinMain candidate `0x00530960`.

| IAT import | Call VA | Observed setup | Caller behavior |
|---|---:|---|---|
| `_BinkWait@4` | `0x00408517` | Pushes Bink handle from `[ESI+0x10]` | EAX tested; nonzero skips the immediate DoFrame path; exact Bink-version return semantics still need validation |
| `_BinkDoFrame@4` | `0x00408525` | Pushes same Bink handle | Return is not immediately tested in this block |
| `_BinkNextFrame@4` | `0x00408556` | Pushes same Bink handle | Return is not immediately tested in this block |
| `_BinkCopyToBuffer@28` | `0x004085EC` | Seven stack arguments; one flag word is ORed with `0x80000000`; arguments include pointers loaded from global video state at `0x0092D788`, `0x0092D79C`, `0x0092D708` and related fields | Copy is followed by reads of global video state |


Additional Bink callsites in the same direct-call closure:

- `BinkSetSoundSystem@8` at `0x00408314` loads the `BinkOpenMiles@4` function pointer from IAT VA `0x00552244` and passes it to BinkSetSoundSystem as a callback. This is an IAT function-pointer reference, not a direct `CALL [IAT]`.
- `BinkSetVolume@12` is loaded from IAT VA `0x00552254` into EBX at `0x004083F1` and invoked through `call ebx` at `0x0040843A`.
- `BinkOpen@8` is called at `0x00408411` / `0x0040842D`; its returned handle is stored in the game object. The playback function checks the handle for null before the frame loop, and the close path checks before BinkClose. However, BinkSetVolume may still receive the returned handle before the playback null-check, so a no-video fallback must verify null-handle behavior.
- `BinkDDSurfaceType@4` is called from renderer setup function `0x0045D230` at `0x0045D4DA` and `0x0045D595`; this path is separate from the BinkOpen playback loop and may affect surface-format selection.

The observed null checks make a no-video path plausible, but they do not prove that returning a null Bink handle is safe through all setup and volume calls.

These call sites prove the Bink path is not a single optional open/close wrapper: the WinMain direct-call neighborhood reaches wait/decode/next-frame/copy operations. A real adapter needs handle state, frame readiness, decode progression and destination-buffer layout. A no-op returning success would be semantically unsafe.

## 3. DirectPlay4A COM networking — initialization at depth 1, object creation at depth 2

The PE data extractor resolved the GUIDs exactly:

- CLSID at `0x00559300`: `D1EB6D20-8923-11D0-9D97-00A0C90A43CB` = `CLSID_DirectPlay`.
- IID at `0x005592F0`: `0AB1C531-4745-11D1-A7A1-0000F803ABFC` = `IID_IDirectPlay4A` (ANSI DirectPlay 4 interface). The GUID identities are independently listed in DirectPlay headers (Wine dplay.h and DirectPlay interface definitions). The DirectPlayCreate service-provider GUID passed at VA `0x0055933C` is `5E4205C9-2491-2DB7-2C65-D111A7A80000`; its provider identity is not yet resolved, so it must not be assumed to be the standard TCP/IP provider.

Call-site observations:

- `CoInitialize` at `0x0045D704`, caller `0x0045D6E0`, direct parent WinMain `0x00530960`. It pushes a single null argument and calls CoInitialize(NULL).
- `CoCreateInstance` at `0x0046A5B4`, caller `0x0046A4F0`, direct parent `0x00479310`. Five arguments are pushed: CLSID pointer `0x00559300`, null outer unknown, CLSCTX value 1, IID pointer `0x005592F0`, and an output-interface pointer into the caller's stack frame.
- The returned interface is called through the IDirectPlay4A vtable. From the DirectPlay4 method order, offset `0x98` (slot 38) is `InitializeConnection`; offset `0x60` (slot 24) is `Open`; offset `0x10` (slot 4) is `Close`; offset `0x08` (slot 2) is `Release`. (Wine dplay.h, IDirectPlay4 declaration/method order at lines 2116–2176 and Open flag definitions).
- `InitializeConnection` receives a connection descriptor pointer and flags 0. `Open` is called with a session descriptor and flags 1 or 2: DirectPlay defines `DPOPEN_JOIN = 0x00000001` and `DPOPEN_CREATE = 0x00000002`, so the two branches correspond to joining or creating a session. On a negative HRESULT from InitializeConnection/Open, the code closes/releases the interface and propagates the negative result.
- Important fallback detail: a negative HRESULT from CoCreateInstance itself branches to a local epilogue that returns 0; the parent caller tests only for a negative result. Thus absence of the DirectPlay class may be tolerated by this specific initialization path, but later DirectPlay method failures are propagated. This is a static observation, not proof that the full game safely runs offline.

This is a legacy DirectPlay4A networking path, not a generic COM component. Additional vtable call offsets in the direct-call closure map to IDirectPlay4A::Receive (slot 25 / offset 0x64, caller 0x00478B50), SendEx (slot 49 / offset 0xC4, callers 0x004733E0 and 0x00473830), CancelMessage (slot 51 / offset 0xCC, cleanup caller 0x0046ACC0), and DestroyPlayer (slot 9 / offset 0x24, cleanup caller 0x0046ACC0).

The offline fallback has further static support: initialization clears the interface field `[this+0x27C]` before activation; when CoCreateInstance fails, the wrapper returns 0 and leaves that field null. Multiple later network/event consumers explicitly compare `[this+0x27C]` against zero and branch around DirectPlay calls (for example callers 0x00473240, 0x004733E0, 0x00473670 and 0x00478B50). Cleanup also tests the pointer before invoking CancelMessage/DestroyPlayer/Close/Release. This makes a class-not-registered no-network path plausible for single-player, but it is still not runtime-proven. Before implementing it, recover the connection descriptor layout and validate all null-interface paths against the actual single-player startup/game loop.

## 4. Winsock and DirectPlayCreate bootstrap — network path, likely optional for single-player

The four WSOCK32 ordinal imports resolve to:

| Ordinal | Export | IAT VA | Import thunk VA |
|---:|---|---:|---:|
| 52 | `gethostbyname` | `0x00552230` | `0x00531906` |
| 57 | `gethostname` | `0x00552234` | `0x0053190C` |
| 115 | `WSAStartup` | `0x00552238` | `0x00531912` |
| 116 | `WSACleanup` | `0x0055223C` | `0x00531900` |

- Caller `0x00475D30` first invokes DirectPlay setup helper `0x00472B90`, then calls `WSAStartup(0x0101, &WSADATA)` (Winsock 1.1).
- If WSAStartup returns nonzero, the code skips hostname lookup. Otherwise it calls `gethostname(buffer, 0x50)`, then `gethostbyname(hostname)`; failures skip the remaining lookup path. It copies up to eight IPv4 addresses into the game object's network-address array, then calls WSACleanup.
- DPLAYX ordinal 1 at IAT VA `0x00552018` is `DirectPlayCreate`; its import thunk is `0x0053191E`. Caller `0x00472B90` passes provider-GUID pointer `0x0055933C`, an output interface pointer and a null outer unknown. On success it queries `IID_IDirectPlay4A`; on failure it exits the helper. Parent `0x00475D30` does not test the helper's return before continuing.
- The provider GUID at `0x0055933C` is `5E4205C9-2491-2DB7-2C65-D111A7A80000`; its identity is unresolved and it is not safe to label it TCP/IP based only on the adjacent Winsock calls.

This path strongly indicates optional multiplayer/network-address discovery. WSAStartup/gethostname/gethostbyname failures have explicit skip paths, and DirectPlayCreate failure is not propagated by the immediate parent. A truthful no-network mode may be viable for single-player, but all later consumers and actual game startup still need runtime validation.


### Offline-only HLE implementation and test result

The project now binds the two OLE32 imports and five ordinal network imports to explicit offline-only failure adapters. `WSAStartup` returns `WSASYSNOTREADY` (10091), `gethostname` returns `SOCKET_ERROR`, `gethostbyname` returns NULL, `WSACleanup` returns `SOCKET_ERROR`, `DirectPlayCreate` returns `DPERR_UNAVAILABLE` (0x887700FA) and nulls its output, and `CoCreateInstance` returns `REGDB_E_CLASSNOTREG` (0x80040154) and nulls `ppv`. `CoInitialize` returns S_OK/S_FALSE. No sockets or DirectPlay objects are fabricated.

Fast Track run `47611233912` passed `tools/tests/run_hle_host_tests.sh`, including ABI stack-cleanup, HRESULT/return-value, null-output and registry ordinal-binding checks. This is a host-level HLE test only; the original PE32 startup path has not yet been executed. Multiplayer remains unsupported.

## 5. SHGetFolderPathA — depth 3

- Call VA: `0x0046454F`, caller `0x00464520`, parent `0x00464600`.
- Five stack arguments are visible: path-buffer pointer, two zero values, a CSIDL/flags value with `0x8000` ORed in, and a zero HWND.
- HRESULT is tested with a signed comparison; nonnegative values branch to the success path.

The adapter must map the requested CSIDL and produce the expected path in guest memory; simply returning S_OK without filling the output buffer is incorrect.

## 6. RaiseException — depths 5 and 9

- Call VAs: `0x00537031` in caller `0x00536FF1`; `0x0054CB5A` in caller `0x0054C938`.
- Four arguments are pushed at each call site: exception code, exception flags, argument count, and pointer to exception arguments.
- The caller expects Windows exception raising/unwind semantics; a function that only returns a constant cannot preserve the required control flow.

This ties the unresolved RaiseException import directly to the SEH/RtlUnwind workstream.

## Adapter implementation order

1. Miles initialization subset: AIL_set_redist_directory, AIL_startup, AIL_waveOutOpen, AIL_minimum_sample_buffer_size. Preserve the observed 44.1 kHz stereo 16-bit configuration and exact guest stack/return semantics.
2. Bink frame subset: BinkWait, BinkDoFrame, BinkNextFrame, BinkCopyToBuffer. First recover the handle and destination-buffer structures; then choose a real decoder/renderer integration.
3. DirectPlay4A/Winsock: preserve the observed no-network failure paths; resolve the custom provider GUID and verify null-interface handling before relying on offline fallback.
4. SHGetFolderPathA: implement CSIDL-to-Xbox save/data path mapping with guest-buffer writes.
5. RaiseException/RtlUnwind: implement the required SEH chain semantics; do not fake a successful return.

No adapter is implemented by this report. All return-value and side-effect requirements must be covered by differential tests against a Windows reference or another trusted behavioral oracle before production registration.
