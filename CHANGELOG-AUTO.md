## 2026-12-07 — CPINFO, code-page validation and OEM conversion

- Added `GetCPInfo` and `IsValidCodePage` HLE handlers and exposed both names in the synthetic Kernel32 PE export image.
- Pinned the supported NLS profile to the existing runtime values: ACP=1251, OEMCP=437, plus UTF-8. `CP_ACP` and `CP_OEMCP` aliases are normalized consistently.
- Extended `MultiByteToWideChar` with the full CP437 high-half mapping; the existing Russian CP1251 and UTF-8 paths remain intact. No unsupported code page is reported valid.
- Added host tests for CPINFO layout/MaxCharSize/default byte, UTF-8's four-byte maximum, valid/invalid code-page queries, error 87, CP437 0x82→U+00E9 and CP1251 ACP alias decoding.
- Updated the dynamic API inventory: nine Kernel32 Unicode/file/environment exports remain incomplete. Original resolver execution, WinMain and gameplay remain unverified; no gate is closed and no release is authorized.
- Exact-head CI pending.

## 2026-12-07 — Synthetic NTDLL and LdrUnloadDll probe

- Added a sixth resident synthetic PE32 image, `ntdll.dll`, to the pre-entrypoint installer at guest base `0x01850000`; the runtime registry now holds the main PE plus six built-ins.
- Added `NTDLL.dll!LdrUnloadDll` and a stdcall HLE entry returning NTSTATUS. The resident image remains mapped for process lifetime; one outstanding LoadLibrary reference is consumed when present, while unknown handles return `STATUS_DLL_NOT_FOUND`.
- Added host coverage for the NTDLL export directory and the runtime path: GetModuleHandleA → GetProcAddress("LdrUnloadDll") → dispatch invocation → STATUS_SUCCESS with correct EIP/ESP and stable base reference.
- This implements the documented early probe symbol and HLE call path, but does not prove the original executable's custom resolver has invoked it. Twelve other dynamic module names and eleven Kernel32 dynamic exports remain incomplete. G1/G4 stay open.
- Exact-head CI pending; no release artifact published.

## 2026-12-07 — Synthetic Win32 module images integrated into bootstrap

- Extended the synthetic PE export builder with the nine clock APIs already handled by clock HLE: Kernel32 `GetTickCount`, `QueryPerformanceCounter`, `QueryPerformanceFrequency`, plus WinMM `timeGetTime` and its timer/caps/event exports.
- Added a bounded runtime installer for five resident DLL images: Kernel32, User32, WinMM, DDraw and GDI32. It reserves five non-overlapping 64-KiB guest module ranges beginning at `0x01800000`, emits guest-readable PE32 export tables, binds each export VA into the recomp dispatch table and registers each image descriptor.
- In runtime mode, `GetModuleHandleA` and `LoadLibraryA` return actual mapped guest image bases. `FreeLibrary` and `GetModuleFileNameA` recognize those bases. Isolated HLE contexts without a module registry retain legacy opaque-handle behavior for unit tests.
- PE bootstrap installs the images after successful original PE import audit and before CPU attachment/original entrypoint exposure. Runtime tests verify the five registry entries, real GDI32 HMODULE lifecycle and GetProcAddress resolving `GetDeviceCaps` into a dispatch-bound VA in GDI32.
- This is a loader/bootstrap milestone, not proof that the original executable's custom export walker executes successfully. No DLL entrypoints are called and no dependency initialization is claimed. G1/G4 remain open.
- Exact-head CI pending; release upload remains blocked by the public-repository guard.

## 2026-12-07 — Synthetic PE builder dispatch-fixture correction

- Fast Track #5102 reached the new synthetic-image test and passed earlier HLE/SEH checks, but the final dispatch exercise raised a guest exception: the fixture jumped into a stdcall HLE export with an uninitialized guest ESP/return address.
- Corrected the test to resolve and call the zero-argument `GetLastError` export, supply a valid guest stack return address, and assert EIP/ESP/EAX postconditions. This tests the real image export VA → recomp dispatch → HLE thunk path rather than assuming a reset CPU stack is usable.
- Exact-head CI rerun pending. Runtime/bootstrap installation of generated modules remains the next integration step.

## 2026-12-07 — Synthetic HLE PE export-image builder

- Added \`stronghold_win32_hle_build_synthetic_module\`: it emits a guest-readable PE32/i386 DLL image with MZ/PE/COFF/optional/section headers, IMAGE_EXPORT_DIRECTORY, function/name/ordinal tables and ASCII names in guest memory.
- The export-name table is sorted bytewise for Stronghold's custom binary-search export walker. Each named HLE export receives a unique guest VA inside the synthetic image and a corresponding entry in the recomp dispatch table; exported VAs are not host pointers or opaque F000 stubs.
- Host tests build Kernel32 and User32 images, validate DOS/PE headers, inspect strictly sorted export names, resolve GetProcAddress/SetWindowLongA by name and ordinal, and invoke a dispatch-backed image VA.
- Builder is not yet installed by bootstrap: runtime must reserve image ranges, register descriptors and publish actual module bases through GetModuleHandleA/LoadLibraryA before the original loader can consume them. G4 remains blocked.
- Exact-head CI pending; no XEX release artifact published.

## 2026-12-07 — HLE export ordering regression fix

- After linking `pe32_image.c` and `guest_module_registry.c` into the mandatory HLE host suite, Fast Track #5100 passed `test_win32_hle` and `test_win32_hle_seh`, including the new GetProcAddress name/ordinal/case/invalid-handle/forwarder tests.
- The suite then failed in `test_win32_hle_registry.c`: its long-standing ABI contract keeps `RaiseException` at the penultimate named export and `RtlUnwind` last. Appending `GetProcAddress` after them shifted those dispatch indexes.
- Reordered the registry table so `GetProcAddress` is registered before the terminal `RaiseException`/`RtlUnwind` pair. Numeric export count remains 206. Exact-head host rerun pending.
- This is a dispatch-table ordering correction only. Synthetic guest-readable Kernel32/User32 PE images and original custom resolver bootstrap are still not implemented.

## 2026-12-07 — GetProcAddress host test link correction

- Fast Track #5098 (run 47801488082) and #5099 (run 47801660644) reached the mandatory host suite but failed at link time for the new `GetProcAddress` test: `test_win32_hle.c` uses PE export lookup and guest module registry symbols, but `tools/tests/run_hle_host_tests.sh` did not link `pe32_image.c` or `guest_module_registry.c`.
- Updated the shared HLE host-test source list to include both production modules. The runtime HLE CMake source list already contains them; this is a test harness dependency correction, not a workaround or stub.
- Exact-head CI rerun pending. Until it passes, the new `GetProcAddress` host tests are not marked validated. Synthetic guest-readable Kernel32/User32 export modules remain unimplemented; original-game dynamic bootstrap remains blocked.

## 2026-12-07 — GetProcAddress HLE backend and guest module lookup

- Added a real Kernel32 `GetProcAddress` HLE export. It accepts a guest symbol-name pointer or low-word ordinal, resolves only from an exact registered guest module base, delegates to the validated PE32 export parser, preserves case-sensitive matching, and never returns host pointers or fabricated function addresses.
- Added exact-base lookup to the guest module registry and a fixed-capacity module registry to the HLE runtime. A successfully mapped primary PE is registered as `Stronghold.exe`; additional already-mapped guest PE images can be registered through the runtime API.
- Added host tests for name and ordinal resolution, case mismatch, invalid module base and forwarded-export rejection. The Kernel32 API audit now has two implemented/registered functions (`MultiByteToWideChar`, `GetProcAddress`) and 11 remaining missing dynamic APIs.
- Critical bootstrap blocker remains: built-in module handles are still opaque sentinels and no guest-readable synthetic Kernel32/User32 export images exist. The original executable's custom export walker cannot yet discover the HLE `GetProcAddress` dispatch stub. No original-game startup or gameplay gate is closed.
- Exact-head CI pending. No XEX or game payload release was published.


## 2026-12-07 — MultiByteToWideChar Windows-1251 HLE support

- Extended the existing `MultiByteToWideChar` HLE implementation to accept code page 1251 alongside UTF-8. The CP1251 decoder maps the single-byte table to Unicode, including the Cyrillic alphabet and punctuation; undefined byte 0x98 maps to U+FFFD when flags are zero and fails with ERROR_NO_UNICODE_TRANSLATION when `MB_ERR_INVALID_CHARS` is set.
- Added host regression coverage for CP1251 `Привет` → UTF-16, output-size query semantics, and `MB_ERR_INVALID_CHARS` handling for CP1251, including undefined byte 0x98. Existing UTF-8 tests remain in place.
- Updated the dynamic API inventory and STATE next step. This does not prove the original game's custom resolver reaches the function; synthetic guest PE export images and `GetProcAddress` are still the first loader blocker. Full Windows edge-case parity is not claimed.
- The Windows API contract explicitly permits `MB_ERR_INVALID_CHARS` for this code page and replaces invalid sequences when it is not set; the host path now follows that behavior. Pending exact-head CI validation. No gate closed and no release artifact published.



## 2026-12-07 — Dynamic API inventory cross-audit correction

- Rechecked every recovered dynamic export name directly against `xbox360/win32_hle.c` and `xbox360/win32_hle_registry.c`.
- Corrected a false gap: `MultiByteToWideChar` already has an HLE implementation and a Kernel32 registry entry. Its Windows-compatible CP1251/UTF-8 edge semantics still need targeted tests; presence is not runtime proof.
- Corrected the outstanding Kernel32 gap list to 12 names: `GetProcAddress`, `GetCPInfo`, `IsValidCodePage`, `WideCharToMultiByte`, `LCMapStringW`, `GetStringTypeW`, `GetLocaleInfoW`, `CompareStringW`, `GetEnvironmentStringsW`, `FreeEnvironmentStringsW`, `CreateFileW`, and `WriteConsoleW`. `SetWindowLongA` is already implemented/registered. `ntdll!LdrUnloadDll` remains absent; the Unicows fallback has not been runtime-tested.
- This is a documentation/STATE correction only. No HLE behavior, guest module image, production XEX, or game startup behavior changed. No gate closed.
- Next: build validated guest-readable synthetic PE export images, expose their mapped images through the guest module registry, implement real `GetProcAddress` name/ordinal resolution, and test the original resolver bootstrap. No fake success return values.

## 2026-12-07 — Dynamic API implementation gap audited

- Cross-audited the original binary's dynamic lookup names against current `xbox360/win32_hle.c` and `xbox360/win32_hle_registry.c`.
- Kernel32 dynamic names: `GetProcAddress`, `GetCPInfo`, `IsValidCodePage`, `MultiByteToWideChar`, `WideCharToMultiByte`, `LCMapStringW`, `GetStringTypeW`, `GetLocaleInfoW`, `CompareStringW`, `GetEnvironmentStringsW`, `FreeEnvironmentStringsW`, `CreateFileW`, `WriteConsoleW`. User32: `SetWindowLongA`. Special Ntdll probe: `LdrUnloadDll` (or accurately supported Unicows fallback).
- Current HLE has no GetProcAddress implementation/registry export and no implementations/registry exports for the 11 Kernel32 Unicode/code-page/environment/file APIs or Ntdll LdrUnloadDll. SetWindowLongA exists, but dynamic lookup still fails without a valid User32 PE export image.
- Existing PE export parser supports name and ordinal lookup and rejects forwarded exports, but no synthetic module image registry exists. This narrows the next code work to the guest module-image builder, resolver HLE, and real Windows-compatible Unicode semantics (especially CP1251).
- Full inventory, ABI constraints and test matrix: `xbox360/DYNAMIC_API_INVENTORY.md`. Documentation-only commit; no code or runtime behavior changed, and no startup gate closed.


## 2026-12-07 — Original dynamic PE loader blocker pinned to exact VAs

- Extracted the exact owner-supplied `Stronghold.exe` from the 127 MiB Library archive and reverified SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Disassembly confirms custom export walker `0x0053136D` and dynamic module resolver `0x0053163D`. The latter uses `GetModuleHandleA` IAT `0x00552098`, `LoadLibraryA` IAT `0x00552144`, `InterlockedExchange` IAT `0x005520A8`, and `FreeLibrary` IAT `0x00552090`; returned module handles must point to readable PE images.
- Bootstrap code `0x0054E0FE–0x0054E11D` resolves `kernel32.dll!GetProcAddress` into global `0x0063FDF8` through the custom resolver. The original game's export walker therefore requires a valid synthetic Kernel32 export image before later dynamic API lookups can proceed.
- The dynamic module table at `0x0063D8A4` contains 17 names: kernel32, user32, msvfw32, sensapi, oledlg, oleacc, secur32, avicap32, winspool.drv, winmm, rasapi32, mpr, version, comdlg32, shell32, advapi32 and gdi32. Separate strings identify unicows.dll, security.dll, ntdll.dll and LdrUnloadDll.
- Current HLE builtin module table still exposes only five opaque sentinel handles (`0xE4000000`…); they are not PE images, so the original resolver cannot parse exports even for those five. The other 12 module names are not recognized by the current builtin name resolver. This is now documented as a deterministic startup incompatibility, not a speculative runtime issue.
- Detailed reverse-engineering and implementation sequence: `xbox360/DYNAMIC_LOADER_RESEARCH.md`. This was a documentation/research commit only; no runtime code was changed and no gate was closed.


## 2026-12-07 — Exact-head CFG recovery, switch-table aliases and leaf differential

- Audited current main source commit `5c4c6ed519625e268fab59afbad0f9eaf56f902b`; workflow run **47696991565** completed SUCCESS.
- Exact Stronghold HD 1.11 input: `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- CFG recovery: **7,557** catalog rows (4,161 start rows + 3,396 aliases), 2,066,943 instruction records, 96.41% of `.text` covered. Catalog bounds audit: no invalid/empty start ranges, no size/end mismatches, no overlapping start extents, and all selected startup byte ranges complete. This remains a function catalog, not a fully lifted or executed game.
- BSS switch audit: four zero-filled arrays, 32 entries each; the `AND CL, 0x1F` dispatch proves index domain 0..31. All **128/128** targets are instruction boundaries and catalog aliases; alias-root audit PASS.
- Register-indirect CFG audit: 509 sites; 205 exact IAT identities across 28 symbols, 238 single non-IAT candidates, 4 conflicting path definitions and 62 unknown/partial paths; no ownerless sites. No non-IAT candidate was promoted to runtime dispatch.
- PE static imports: **185/185** mapped across 14 modules. Registry snapshot: 205 named + 5 ordinal + 9 clock exports. This is static name/ordinal coverage only, not ABI or runtime behavior proof.
- One reviewed integer-only leaf lifted with zero TODO and differential-tested: **2,007 cases PASS**.
- Artifact `StrongholdHD-PE32-CFG-5c4c6ed519625e268fab59afbad0f9eaf56f902b`: ID `16008110117`, 26,284,373 bytes, SHA-256 `1ec9f3742c79b00ec73808d3714a0b93ad1e7a05bbdd9727dc82f228155af4ce`.
- Acceptance boundary: no original Stronghold entrypoint/game-loop execution, no differential gameplay replay, no console boot, and no JTAG/GOD release. The workflow manifest explicitly says `function-catalog-only; no lifted C was compiled or executed`; the one leaf differential is a separate narrow test. No G1-G12 gate is closed.
- Next technical priority: resolve the 238 non-IAT candidates and remaining 66 conflict/partial paths conservatively, then implement guest-readable PE export images for dynamic `LoadLibraryA`/custom `GetProcAddress` resolution. Current fake module handles are not valid PE image bases for the original game's export walker.


## 2026-12-07 — Full PCRecomp closure + isolated XEX2 link milestone

- AUTO-FIXed the remaining production link blocker in `xbox360/main.c`: the full-closure input bridge still referenced the removed worker-thread flag `runtime_full_closure_thread_running`. It now gates guest input on the main-thread closure state (`runtime_full_closure_bootstrap_ready`, `faulted==0`, `process_exited==0`).
- Closure workflow `47695345693` on source commit `c145ad90b4faedb3da6197d40bd52a68dd706e6f` completed **SUCCESS**:
  - exact PE32 import audit: 185/185;
  - exact CFG catalog cache: 7,434 functions, 2,059,552 instructions, 96.41% `.text` coverage;
  - static constant indirect-call resolver: 22 sites / 12 unique proven targets;
  - full closure: 1,586 reachable start rows;
  - lift: 1,586/1,586 zero-TODO, 0 TODO functions, 0 translation exceptions;
  - host object compile PASS;
  - Xenon PPC compile PASS;
  - isolated XEX2 link PASS;
  - XEX: 8,466,432 bytes, Title ID `0x53545250`, SHA-256 `94edee910f16f5f0812834fda7479ad5144babd985ea622d772b6326c1c81869`;
  - XEX2 retail inspection PASS.
- Closure metadata artifact: `16006574310` (`StrongholdHD-Direct-Call-Closure-Metadata-c145ad90b4faedb3da6197d40bd52a68dd706e6f`), 21,413 bytes.
- Fast Track `47695345747` on the same source commit completed **SUCCESS**: 73 archive lock, host tests, `-fanalyzer`, R101, native XEX2 build/inspection and protected in-job Xenia smoke all PASS. Xenia emitted `XENIA_INLINE_PRIMARY_BOOT_SURVIVAL_PASS: 15s`.
- This is a technical closure/XEX2 milestone, **not** a playable-release acceptance. The full-closure XEX has not yet been run through the original game loop for a 10-minute soak/differential replay; original EntryPoint/CRT/WinMain runtime execution remains unproven.
- The repository remains public. Private XEX/JTAG/GOD artifact publication is still fail-closed; no downloadable final JTAG ZIP or GOD/STFS package is claimed.
- No G1-G12 gate is closed. G1, G3, G4 and G5 are materially advanced but remain open/partial; downstream gameplay, save/load, JTAG and GOD gates remain pending.

## 2026-12-06 — Full 23-volume Stronghold HD source archive: original music, speech, BIK and data inventory

- Source: `ARHIVE/Stronghold HD.part01.rar` … `part23.rar`; all **23/23 RAR5 volumes passed CRC test** and full extraction succeeded. Compressed volume set: **561,339,346 bytes**.
- Extracted corpus: **2,913 files / 815,099,160 bytes**. Extension inventory: 1,933 `.wav`, 41 `.raw`, 95 `.bik`, 180 `.gm1`, 527 `.tgx`, 104 `.map`, plus 7 ACT, 4 ANI, 8 GIF, 1 BMP, 1 CFG, 4 DLL, 1 EXE, 1 HLP, 1 MLB, 1 SFK, 1 TEX and 3 TXT.
- Audio inventory: all **1,933/1,933 WAV** files have valid RIFF/WAVE headers; aggregate WAV payload size **242,008,374 bytes**. The `Stronghold HD/fx/speech/` folder has **1,252 WAV files / 224,573,586 bytes**. Header classes: 1,094 mono PCM16/22.05 kHz; 713 mono IMA ADPCM/22.05 kHz; 101 stereo IMA ADPCM/22.05 kHz; 18 stereo PCM16/22.05 kHz; 6 stereo IMA ADPCM/44.1 kHz; 1 mono PCM16/44.1 kHz. This is a header inventory, not proof of Russian language coverage or game-event mapping.
- Music source candidates: **41 `.raw` files** under `Stronghold HD/fx/music/`, aggregate **301,611,820 bytes**. Examples include `appytimes.raw`, `castlejam.raw`, `darktime.raw`, `exploration.raw`, `journeys.raw`, `paranoia.raw`, `stainedglass1.raw` and `underanoldtree.raw`. The RAW files have not yet been decoded; their exact Miles sample/stream encoding must be established from the executable call sites and buffer setup before conversion or XAudio2 use. They are recorded as original music candidates, not playable tracks.
- Video/animation inventory: **95 BIK files / 74,163,216 bytes**. `ffprobe` parsed **95/95** successfully as Bink Video. **41/95** contain Bink Audio RDFT at 22,050 Hz (36 stereo, 5 mono); 54 are video-only. Total video duration reported by stream metadata: 485.724958 s. This is metadata probing, not a runtime decoder or playback test.
- Resource counts from this archive: 180 GM1, 527 TGX and 104 MAP. These are counts for this 23-volume source set; they do not silently replace the other HD installation/resource corpus without edition/build identity checks.
- CI evidence: Stronghold HD source media audit run [47631197339](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47631197339), SUCCESS, source commit `9a01860957fe2b63e3d36a21ee608d51bce60483`. Artifact `15979573940`, `stronghold-hd-source-media-audit.zip`, 314,578 bytes, ZIP SHA-256 `f6f7f4b8a9a567f3f819ebe62179533935696131c3847e441956f338a8db6daa`. Embedded metadata JSON: 2,327,269 bytes, SHA-256 `cca87d4b5129904da999ba1f9232e012836f752286d2dfd408906027cd92346e`. RAR test log SHA-256 `c29097765d6e56066ca18d9606024a1abf61ebb5fe1e0c55937767c40ff01459`; extraction log SHA-256 `45bf6e881668c0935f432c6aa24547b98c4a2cf3f3e24d29ad8f0d8f595da1dd21`.
- Data policy: CI artifact is metadata/logs only. No extracted game payload was uploaded or committed; no WAV, RAW, BIK, GM1, TGX or MAP was runtime-promoted. No XAudio2/Miles playback, Bink playback, Russian voice coverage or campaign audio mapping is claimed.
- Gate effect: **No gate closed. G6 remains OPEN** until the game loads resources from a SHA-256 manifest and the formats/load paths are integrated. Audio work remains open until RAW format, WAV event mapping and language, playback lifetime/callback behavior, and Xenon/XAudio2 compatibility are tested.

## 2026-12-06 — 20-part DE texture-stream candidate locked; full RAR/Unity audit running

- Live `ARHIVE/` inventory has `resources.assets.part01.rar` through `part20.rar`, exactly 20 consecutive volumes. Parts 01–19 are 25,165,824 bytes each; part20 is 4,610,988 bytes. Total: 482,761,644 bytes. Git blob SHA-1 identities and sizes are pinned as `DE_TEXTURE_STREAM` in `ARHIVE_LOCK.json`.
- A separate `Resources.rar` (409,673 bytes; blob SHA-1 `2cb492fe7be919409d83cc2fbcfbfff7399d15d3`) is present but not in the established lock group. The source-lock validator classifies this path and any later `resources.assets.partNN.rar` uploads as pending candidates; this does not silently trust or include their content.
- Source archive lock CI run `47630170264` completed SUCCESS, including the synthetic test that appends unpinned candidate files. The earlier run on commit `a595b22` had a test-only failure because the pending-candidate message was not printed; this was corrected in commit `ffb6dc38915315fc226c2d8a893d4cffe77b5e8d`, and the latest run is green.
- Added `.github/workflows/de-full-resource-audit.yml`; run `47630127213` is still IN_PROGRESS at source checkout. It will test the DE Assets, 20-part candidate and standalone `Resources.rar`, extract into ephemeral CI storage, and run UnityPy with metadata-only artifact upload.
- Acceptance remains pending: confirm the extracted file is exactly `resources.assets.resS`, size at least 1,141,102,800 bytes, all 19 known atlas stream ranges are in-bounds, and all 19 BC7 pixel decodes succeed. No sidecar identity or pixel pass is claimed yet. No payload was promoted and no gameplay gate changed.
## 2026-12-06 — DE Sprite numeric suffixes compared to legacy GM1 ID ranges

- Added a reproducible metadata-only probe comparing all 83,203 parsed DE Sprite records to the six previously validated legacy GM1 global-ID ranges. Report: `docs/DE_SPRITE_GM1_INDEX_CANDIDATES_2026-12-06.json`, SHA-256 `7d74da30cea4b9fe8b0620b5f751d041556a70e97f1702ddbd847b31560c5120`.
- Three families have exact 1-based suffix/count agreement with a legacy range: `tile_land8` 512→0–511; `tile_chevrons` 512→512–1023; `tile_goods` 1,032→6215–7246. Their aggregate 2,056 entries are classified only as `INDEX_CANDIDATE_NOT_PROVEN`.
- Other families do not support direct indexing: `tile_sea8` 1,159 Sprites against 1,060 GM1 slots (705 expected suffixes missing, 804 extra); `tile_cliffs` 65 against 49 (suffix 33 missing, 50–66 extra); `tile_land3` 195 against 315 (120 missing).
- Synthetic tests cover exact, partial/expanded and empty-family classifications and pass. No direct crosswalk, asset promotion or runtime code change. Pixel/semantic proof remains gated on the full DE atlas payload.

## 2026-12-06 — G1 exact-source indexed function-table byte audit

- Input: owner-supplied `Stronghold HD.rar` (132,672,590 bytes; SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`). Extracted original `Stronghold.exe`: 2,787,616 bytes, PE32/i386, ImageBase `0x00400000`, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Function marker catalogue: 4,168 `entry_kind=start` rows; SHA-256 `f568a7b101ee7a8a2cff84334ddcd4bc895a359aeeb5607299b9fe3348e4fb8d`.
- Verified **16/16** indexed DWORD MOV → immediately following `CALL reg` instruction pairs in the exact original `.text`. Seven candidate file-backed `.data` tables contain **371 entries**. All **371/371** little-endian pointer values are within `.text` and exactly match a function-start VA in the marker catalogue.
- Table spans: `0x00566028` (33), `0x00567080` (110), `0x0061B4C0` (108), `0x0061B6FC` (10), `0x00624F88` (20), `0x00624FD8` (20), `0x0062AAF8` (70). The two `0x624F88/0x624FD8` arrays are adjacent and the second has an independent indexed-load xref. Each table's byte SHA-256 is retained in the local report bundle.
- Reproducibility package: `StrongholdHD_G1_RegisterIndirect_Audit_2026-12-06.zip`, 14,984 bytes, SHA-256 `f760ee8b227e39354c648e88e8028e0388be90eeff5a11b5c83aa40bd2178e38`. Includes the pinned audit script, five host unit tests, JSON report and Markdown summary. Unit tests: **5 PASS / 0 FAIL**. Contains no owner executable, full disassembly or game-asset payload.
- **G1 remains PARTIAL.** Static pointer targets are validated, but runtime index domains/value ranges have not been proved. The 509-site overall register-indirect inventory remains open, as do ten unresolved indexed jump-table bases and the 3.59% `.text` coverage gap. No gate was closed and G2 was not advanced.
- No source executable, raw disassembly, game asset or runtime executable was added to the repository. No gameplay code or asset was changed. The previous DE small-texture audit (123/134 decode pass, one large UI-MasterAtlas retry pending) and separate music/Russian speech depot metadata references already recorded in the preceding checkpoint are preserved; no new music/voice payload has been acquired or wired.

## 2026-12-06 — Targeted decode allowance for embedded UI-MasterAtlas

- Rechecked successful supplementary texture artifact `15977919244` (SHA-256 `0805bf8f476208e8cb2fb5a2660912402e8f7686f0f82c7775a9e4954b792d6a`). 123/134 non-primary Texture2D payloads decode successfully to RGBA (77 inline + 46 using present global/shared sidecars).
- One embedded texture, `UI-MasterAtlas`, measures 8192×4096, TextureFormat ID 4, and requires exactly 134,217,728 decoded RGBA bytes (128 MiB). It was skipped only by the general 64 MiB guard; it is not blocked by the absent main-atlas sidecar.
- Audit cap now permits up to 160 MiB for exactly `UI-MasterAtlas`; all other images remain capped at 64 MiB. Only pixel SHA-256/dimensions/status are recorded; no pixels are uploaded.
- New audit result pending. No runtime asset promotion or XEX change.

## 2026-12-06 — Supplemental DE embedded/available-sidecar texture decode probe added

- The main DE atlas source gap is now proven: all 19 primary BC7 atlases reference absent `resources.assets.resS`; the remaining available `.resS` files are for globalgamemanagers/sharedassets0. No renaming or substitution is permitted.
- Added a second texture-decode pass to the existing audit for non-primary-atlas Texture2D objects only. It decodes only inline or sidecar-backed textures when the referenced file exists and its stream range passes bounds checks; images estimated above 64 MiB RGBA are skipped. The missing main sidecar is never attempted.
- The audit records dimensions, format, external stream provenance and SHA-256 of decoded RGBA pixels, but uploads no image or game data. This may salvage small UI/interface textures from the supplied partial DE set while the main atlases remain blocked.
- Result pending in the next DE audit workflow run. No runtime asset promotion or XEX changes.

## 2026-12-06 — DE source completeness established against installed depot inventory

- Reconciled the actual 8-volume `Assets DE` RAR5 extraction with its Unity object references and the public DE depot metadata. The supplied set is a partial installed-data subset, not the full DE installation.
- The 19-file extraction is 558,169,577 bytes. It contains 4 `.assets`, 2 `.resS`, 1 `.resource` (FSB5), 1 `.pak`, and other Unity/runtime files. `resources.assets` is 118,850,160 bytes, SHA-256 `d55e013682c45818c70b111ec1616cc1f1fc7c4acd88aa94321ca892dd5abfe7`. Present `.resS` sidecars are `globalgamemanagers.assets.resS` (3,948,032 bytes) and `sharedassets0.assets.resS` (8,294,400 bytes).
- UnityPy parses 153 Texture2D, 83,203 Sprite and 765 AudioClip. All 83,203 Sprite records and all non-null local texture PPtrs resolve. Nineteen primary 4K/8K texture atlases use BC7 and external stream references totalling 1,140,850,688 bytes; the final stream range ends at byte 1,141,102,800. No overlaps; 252,112 bytes of alignment gaps plus 5,472-byte prefix. The expected `resources.assets.resS` is absent, so 0 of the 19 main atlas pixel payloads can be decoded from this subset.
- Confirmed `resources.pak` is not the missing texture file: the owner subset's 7,234,202-byte file matches the 6.90 MiB VuplexWebViewChromium `resources.pak` path in public base-depot metadata. `resources.resource` starts with FSB5 and is fully covered by the 765 AudioClip references; it is a separate audio bank.
- Public base DE depot metadata (ID 2140021, build 23677345, last public update 4 August 2026) lists the missing `resources.assets.resS` at 1.06 GiB, plus 41 long-form Music WAV files totaling 576.14 MiB and 173 WebM media files totaling 255.42 MiB. None of these Music/WebM files are in the owner-supplied 8-volume subset. The 765 extracted FSB5 clips remain SFX/voice/ambience candidates, not the campaign music score.
- Public Russian language depot metadata (ID 2140028, build 18858814; last update 15 July 2025) separately lists 1,310 WAV (361.45 MiB) and 199 WebM (285.81 MiB), including `Assets/GUI/Speech/{AI,InMission,Insults,Names,Peasants,Scribe,Story,Troops,Tutorial}`. This is a Russian speech/media source reference only; files have not been acquired, inspected or compared against the owner's exact installed build.
- Updated `STATE.json`, `docs/SOURCE_RESOURCE_MATRIX.md` and `ARHIVE/README.md` to distinguish metadata pins from the verified RAR extraction and to identify the exact missing source paths. No proprietary depot payload was downloaded or uploaded. No DE assets were added to the runtime; no gameplay gate was closed.
- References: [SteamDB base DE depot 2140021](https://steamdb.info/depot/2140021/); [SteamDB Russian depot 2140028](https://steamdb.info/depot/2140028/).

## 2026-12-06 — DE atlas sidecar audit; future public XEX release blocked

- DE archive audit run `47627793481` completed successfully against commit `33c986f4e97af2ec7b8a60d1b0ed3a2a442c3594`. Artifact `15978253421`, 7,462,040 bytes; ZIP SHA-256 `326268c38c2a38dd5ddcbc3a87a3cdbd6c9fbf3ec52e76a2b4b01b1607fbe104`; metadata JSON 135,069,480 bytes; SHA-256 `2f06573e96539efde905f270c21fe723ba24a0e08283d2606a175c8fc764340f`. RAR/UnityPy scan PASS; payload files remain ephemeral, metadata-only uploaded.
- Sprite pointer correction verified: 83,203 Sprite objects parsed and all 83,203 non-null local Texture2D pointers resolved. Sprite names/atlas grouping, rect/pivot/offset and UV metadata recorded. No game assets were promoted.
- Container inventory: `resources.assets` 118,850,160 bytes (SHA-256 `d55e013682c45818c70b111ec1616cc1f1fc7c4acd88aa94321ca892dd5abfe7`); expected `resources.assets.resS` absent. Main 19 atlases refer to that sidecar, with 4096×8192 or 8192×8192 texture dimensions and format ID 25, stream offsets extending to 1,141,091,968 bytes. Thus atlas metadata is validated, but zero main-atlas pixel payloads can be decoded from this subset.
- Other present sidecars are not substitutes: `globalgamemanagers.assets.resS` 3,948,032 bytes (SHA-256 `2d655ae2c5d6547faf7796542ea892399fd3d1a60ad905e6d5d80d48318cf6f2`) and `sharedassets0.assets.resS` 8,294,400 bytes (SHA-256 `4f2f521f80ef2072a89dfa0409ea30f93a7e794360259ec800b97bf287e6e226`). `resources.pak` is 7,234,202 bytes (SHA-256 `3a7eec7fe51921a1531f3d934dc6885720b5c7c38b7198db34ade25ea24e6902`) with an unknown/custom header, not recognized as UnityFS/UnityRaw/ZIP/RAR/GZIP. Its structure is not reverse-engineered; do not assume it contains the missing texture stream.
- Audio evidence remains: 765/765 DE Vorbis AudioClip sources map exactly to `resources.resource` (13,723,104 bytes; zero gaps, overlaps or out-of-bounds), 765/765 extracted in memory to WAV (76,130,512 aggregate bytes), summed clip length 1,119.345785 seconds. This appears to be sound effects, voice and ambience, not a proven complete BGM score or Russian voice set. No audio payload committed and no XAudio2/event integration.
- Security fix: commit `c920162219c194f3aedbc05b19355952bab013a0` modifies `.github/workflows/fast-track.yml` so both `publish-pre-release` and `publish-final-release` require `github.event.repository.private == true`. This fail-closed guard prevents future XEX publication on a public repository. It does **not** change the repository's visibility, erase earlier public archive commits, or delete the already-published diagnostic pre-release. Repository remains PUBLIC; no visibility/release deletion action is exposed by the connected GitHub tool surface. CI verification run `47627946195` was pending at checkpoint.
- State checkpoint commit: `5d351c672060bfe0a64a7f2c5e1f438fb5b35032`. No gameplay gates closed. XEX remains diagnostic, Xenia frame is only two colors, and original entrypoint/gameplay/graphics/controller/save/audio remain unverified. JTAG/GOD not authorized.

## 2026-12-06 — All DE Sprite→Texture2D references resolved

- Fixed the DE Sprite audit to use the UnityPy 1.25.x `PPtr.deref()` API. The earlier AttributeError came from using an older `get_obj()` method; it did not indicate malformed Sprite data. Audit run `47627609280`, artifact `15978009328` (ZIP SHA-256 `ea506b570d26dc8a01723af124cc683f0ec34c4eed190dc7c87f4231592dd3d4`), now parses all **83,203/83,203 Sprite records** and resolves their local nonzero texture pointers.
- Confirmed Sprite→Texture2D reference counts: `AllTileSprites` 13,782; `body1Sprites` 14,444; `body2Sprites` 12,058; `body8Sprites` 10,799; `body13Sprites` 10,183; `body5Sprites` 10,031; `body7Sprites` 5,729; `anims1Sprites` 3,519; `body4Sprites` 1,970; `treeSprites` 668. The UnitySplash/UI texture references resolve as well. Null `file_id=0,path_id=0` alpha/atlas pointers are classified as empty, not failures.
- Sprite metadata now has actual atlas name, local Texture2D path ID, texture size/format, texture rect, pivots, offsets and UV transforms. This is enough to create reliable per-atlas sprite metadata tables; it is not by itself proof of global MAP/GM1 ID mapping.
- Primary atlas pixels still cannot be decoded because UnityPy expects `resources.assets.resS` but that sidecar file is absent. The 13.7 MB `resources.resource` is fully consumed by the 765 AudioClip ranges, so it is not a substitute. Added per-container file signatures and SHA fingerprints (including `resources.pak`, `resources.resource`, `.assets` and `.resS`) to the next audit to investigate whether the texture stream is repacked or the source install is incomplete.
- No assets are runtime-promoted; no XEX/gameplay gates changed.

## 2026-12-06 — DE Unity audio archive decoded; Sprite pointer resolver corrected; security and runtime blockers recorded

- Current source head before this journal update: `817dde501b39ad9b2cfa880ff593905a5236c627`. Audit script is `tools/research/audit_de_unity_assets.py`.
- DE archive audit run `47627429133` completed successfully. RAR5 integrity test and extraction PASS: 8 volumes, 19 files, 558,169,577 extracted bytes. UnityPy 1.25.4 found 153 Texture2D objects, 83,203 Sprite objects, 765 AudioClip objects, and no native GM1/TGX/MAP.
- Sprite records: 83,203/83,203 now deserialize with zero Sprite object read errors. Rect, pivot, offset and UV data are present. However, every Sprite-to-Texture2D pointer resolution failed because the audit incorrectly called `PPtr.get_obj()`; UnityPy 1.25.x provides `PPtr.deref()`. Corrected the resolver in commit `817dde501b39ad9b2cfa880ff593905a5236c627`. Verification run `47627609280` was queued at journal time; do not count pointer-linkage as passed until its artifact is inspected.
- Main Unity atlases: 19/19 still fail pixel decode because the supplied eight-volume archive is missing `resources.assets.resS`. The archive contains the audio sidecar `resources.resource`, but not the required main-atlas sidecar. No Unity graphics asset has been promoted to runtime.
- Audio: all 765 AudioClip references resolve to `resources.resource` (13,723,104 bytes). All ranges pass bounds and cover the file exactly with zero gaps and overlaps. UnityPy exported 765/765 in-memory WAV samples without errors; combined WAV output 76,130,512 bytes; summed clip duration 1,119.345785 seconds. Metadata: 567 mono, 198 stereo; 687 at 22,050 Hz and 78 at 44,100 Hz; source compression id 1 (Vorbis). This is an SFX/voice/ambience clip bank, not a verified complete campaign soundtrack; no explicit music/theme or long-form score was found. The WAV payloads were not uploaded or committed; only metadata and hashes were retained. No XAudio2 runtime or game-event binding exists yet.
- Audit evidence: run `47627429133`; artifact `15978416421`, 7,278,248 bytes, ZIP SHA-256 `12321249b1dd8afde4d3d2c169960eb4d208868a8583de6974617d8128f14845`; JSON report SHA-256 `a7081f409b87d8315f9c48894edd11326e0624e7fe3ff2f8afaf8d2c1adab245`.
- Fast Track `47627143955` on `c7321b67212dcbd89383256ad1906f7899687675` completed successfully: host smoke, 52-volume source-identity lock, host tests, `-fanalyzer`, R101 and XSDK XEX2 build PASS. Exact XEX: `StrongholdHD.xex`, 815,104 bytes, Title ID `0x53545250`, SHA-256 `aada7e5e6286b50f6b348d1c9b5aacddfef9247308f8601e8fb00b1a126e3224`. Xenia Canary ran this exact XEX for 15 seconds without a fatal marker, but screenshot was 1280x720 with 100% nonblack and only 2 unique colors: `NONBLACK_FRAME_UNVERIFIED`; this is diagnostic process survival, not game rendering. Xenia artifact `15977569808`, ZIP SHA-256 `f80d96306da43cfc73053122cecb39fd0c2095ba040a4b0eccb31c07bf737f87`; screenshot SHA-256 `925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33`.
- Fast Track G3 private 512-record GM1 reference and Gate-B private real MAP/GM1 spot-check were SKIPPED because private source CI configuration/mount is absent. Release-lock passed its fail-closed checks with only 1/11 ledger gates closed; v1.0 was skipped. A diagnostic pre-release was published: `pre-4459-c7321b67212dcbd89383256ad1906f7899687675`, asset `StrongholdHD-DIAG-pre-N.zip`, 344,101 bytes, SHA-256 `432d1fca5bd5eb4964044f867ca9bb05460263a51aa68c997507ce790b2f4aad`. It is diagnostic only and not a playable JTAG release.
- Security blocker: GitHub reports `l3xtownbeats/STRONGHOLD-XBOX360` as `public` (`private=false`) although the mandate requires private. This session's GitHub connector exposes no repository-visibility update or release-deletion action. Existing source archives in public main and the diagnostic pre-release are therefore still exposed. No extracted WAV or texture payload from this audit was uploaded, but this does not remove the pre-existing exposure. Recorded as a critical STATE blocker; no claim of privacy remediation.
- No release gate was closed by these tasks. G1 remains partial; G2-G10 pending. Original PE32 entrypoint/game loop, real map renderer, XAudio2 integration, Russian UI/voice, full controller flow, save/load and physical-console acceptance remain unverified. JTAG/GOD stay blocked.

Journal STATE commit: `2fe3f13866c3f77d81ea48682a2183b769fd987c`.

## 2026-12-06 — DE AudioClip resource stream fully audited and exported to WAV

- Successful UnityPy audit #6 artifact: `15977657846`, ZIP SHA-256 `d999d6d2ba509224f2411498f7100f2cab51029ce69912cba2f34c011e3b5ee8`. RAR integrity/extraction remained PASS.
- DE Unity installation contains **765 AudioClip objects**. Every clip's external source points into `resources.resource` (13,723,104 bytes); all 765 ranges are within bounds and collectively cover the source resource exactly: 0 gap bytes and 0 overlap bytes.
- UnityPy's `extract_audioclip_samples` successfully converted **765/765** clips into WAV samples with zero failures. Combined generated WAV size 76,130,512 bytes; metadata duration total 1,119.345785 seconds. Audio format metadata: all 16-bit, compression-format id 1 at source, 567 mono and 198 stereo clips; 687 at 22,050 Hz and 78 at 44,100 Hz.
- Naming/duration inventory is consistent with sound effects, voice and ambience loops (for example animal, weapon, building, crowd, birds and fire assets). Maximum single clip duration is 17.27 s; no music/theme-named or long-form soundtrack clips were identified. Do not claim this set is a complete campaign music library.
- The WAVs were reconstructed in the ephemeral audit runner and their hashes/metadata recorded; no proprietary WAV payload is uploaded or committed. Runtime audio backend/in-game event binding is not yet implemented.
- Sprite metadata still reports AttributeError for all 83,203 records. Updated the probe to identify the exact property/stage with safe per-field reads and class-declared-field introspection. No art/audio resource is runtime-promoted.

## 2026-12-06 — DE Unity report rechecked; Sprite-to-atlas and pixel decode probe expanded

- Re-downloaded and inspected successful audit artifact `15977647030` (ZIP SHA-256 `f92bf6770f4bf5961d2c1b6b36135e24410ebf8c65564b58eb1e269f0ec6c88c`). Its JSON independently confirms RAR PASS, 19 files/558,169,577 bytes, 153 Texture2D objects and 83,203 Sprite objects with no Sprite parse errors.
- Primary gameplay atlases in `resources.assets` include 8192×8192 and 4096×8192 textures stored as Unity `TextureFormat=25`. The Unity C# reference enum maps value 25 to BC7; this format needs offline transcode for Xenos, whose texture formats include DXT1/DXT3/DXT5. This is a conversion requirement, not a runtime compatibility pass.
- Sprite naming inventory shows candidate legacy groups `tile_land8` 512, `tile_chevrons` 512, `tile_goods` 1,032, plus `tile_sea8` 1,159, `tile_cliffs` 65 and `tile_land3` 195. Numeric suffix patterns suggest useful index candidates, but no global MAP-ID crosswalk is accepted yet.
- Expanded the UnityPy audit to resolve SpriteRenderData texture pointers and SpriteAtlas pointers, record atlas tags, texture rectangles/offsets/UV transforms/settings, check .resS stream bounds against actual extracted files, classify tile-name suffix ranges, and attempt BC7/atlas pixel decoding. Results pending from the next run.
- No asset promotion or XEX/runtime change. DE source files remain excluded from public release artifacts; audit output remains metadata and logs only.

## 2026-12-06 — Fast Track source exclusion policy extended to 52-volume lock

- The new DE source archive was accepted by `verify_archive_lock.py` (52/52 pinned blobs), but Fast Track's separate `test_public_asset_exclusion.py` still hard-coded a count of 44. Updated that test to compare the tracked source payload list with the actual lock entries rather than a stale volume count; updated the Fast Track job label to 52.
- This retains the security condition: every prohibited archive/resource suffix must be under `ARHIVE/`, every RAR in that folder must be present in the lock, and release packagers may not reference/copy source archives. It does not relax release exclusion.
- No executable/runtime change. The next Fast Track run must verify this fix.

## 2026-12-06 — DE installed Unity asset archive verified and extracted

- The new 8-volume `Assets DE` archive passed a full 7-Zip 26.00 RAR5 multivolume test: `Everything is Ok`; total physical volume bytes 195,645,322; 8 volumes detected; 19 archive entries/files with 558,169,577 extracted bytes. All eight parts were present and extracted successfully in an ephemeral GitHub Actions runner.
- UnityPy 1.25.4 scanned the extracted installation payload. Confirmed 4 `.assets` files and 2 external `.resS` files; 153 `Texture2D` objects and 83,203 `Sprite` objects. All ten expected atlas names were found: `AllTileSprites`, `anims1Sprites`, `body1/2/4/5/7/8/13Sprites`, and `treeSprites`.
- The extracted package includes DE Unity installation containers such as `globalgamemanagers.assets(.resS)`, `resources.assets`, `sharedassets0.assets(.resS)`, and `sharedassets1.assets`; plus `level0`, `level1`, `resources.pak`, and engine/runtime files. It contains no standalone `.gm1`, `.tgx`, or `.map` files. DE visuals are therefore available as Unity Texture2D/Sprite data and must be exported/converted offline rather than treated as native legacy GM1 files.
- Workflow run `47626402861` completed RAR integrity and extraction successfully; the first inventory step then failed only after producing its summary because the upload-preparation step redundantly copied two logs onto themselves. Summary from the step output: RAR PASS, 19 files, 558,169,577 bytes; 153 Texture2D; 83,203 Sprite; all ten atlas hits. The workflow is corrected to upload the already-existing files directly and rerun for a durable metadata-only artifact.
- No extracted proprietary game data is committed or uploaded as an artifact. No DE texture is runtime-promoted yet. Next: re-run inventory, inspect full Texture2D/Sprite metadata, resolve Sprite-to-atlas rectangles/pivots and .resS stream references, export selected atlases offline, and compare pixel-perfect against known visual references before assigning per-asset `OFFLINE_CONVERT`/fallback verdicts. No gameplay/release gate is closed.

## 2026-12-06 — DE asset archive RAR/Unity audit workflow added

- Added a dedicated GitHub Actions audit for the 8-volume `Assets DE` source set. It checks all volumes are present, runs a complete 7-Zip RAR test (including entry CRC verification), extracts to ephemeral runner storage, inventories file extensions and SHA-256 identities for relevant resource candidates, and attempts a UnityPy metadata scan for Texture2D/Sprite objects and atlas names.
- Only the audit JSON and logs are uploaded. Extracted game data is not stored in workflow artifacts or copied to the XEX/runtime. No Unity objects, GM1/TGX, maps, audio or videos are promoted automatically.
- The workflow is a discovery/validation step. Even a successful RAR test does not prove asset compatibility, visual correctness or Xbox 360 performance. Per-resource verdicts remain required before DE resources can replace or supplement the HD runtime set.
- CI invocation is attached to changes in the DE volumes/audit script and can also be run manually. Results are pending at this journal checkpoint.

## 2026-12-06 — DE supplemental asset archive discovered and source-locked

- Inspected the current `main/ARHIVE/` tree after the owner supplied its GitHub folder link. Found eight consecutive `Assets DE.part01.rar` … `Assets DE.part08.rar` volumes: parts 01–07 are 25,165,824 bytes each; part 08 is 19,484,554 bytes; total 195,645,322 bytes. Part numbers 1–8 are present with no metadata-level gaps.
- Recorded each volume's exact Git blob SHA-1 and size in `ARHIVE_LOCK.json`. Extended `verify_archive_lock.py`, its synthetic-only mutation test, and the source-archive-lock workflow to validate the third `DE_ASSETS` set. The full ARHIVE source inventory is now 52 volumes: 8 DE_ASSETS + 23 HD + 21 HD_VIDEO.
- Updated `ARHIVE/README.md` and `docs/SOURCE_RESOURCE_MATRIX.md`. The new set is described as supplemental DE source material, but its RAR CRCs, SHA-256 values, extraction and internal files are **not yet verified**. The GitHub metadata listing does not reveal whether it contains Unity `resources.assets/.resS`, sharedassets, native GM1 or other files. No such contents are assumed.
- The binary volumes could not be materialized into the active analysis container in this pass, so no RAR extraction, UnityPy/AssetRipper scan, pixel comparison or audio/video inventory was run. The existing separate `Stronghold DE.rar` evidence (173 MAP, no standalone GM1/Unity bundles in that archive) is unchanged.
- Source archives remain excluded from release packages. No proprietary payload was copied into release artifacts; no production code/XEX changed and no gameplay/release gate was closed. The archive-lock GitHub Action is the required post-commit verification for the updated metadata guard.

## 2026-12-06 — Original PE32 startup chain and exact HLE import closure audit

- Re-ran the pinned MAP probe over the owner source trees: HD 179/179, DE 173/173, Stronghold 2001 63/63; all 415/415 maps parse. Sections 1001, 1002, 1003, 1036 and 1037 were present and decompressed with CRC PASS in all 415 maps (2,075/2,075). Section-1002 nonzero IDs: HD 999, DE 999, 2001 983; every ID falls inside the six known HD/2001 GM1 resource ID ranges, with zero range misses. HD and DE share the same 999-ID set (HD-only 0, DE-only 0). This is an ID-to-record-range check, **not** proof of the full semantic interpretation or a rendered-world pixel oracle. HD and DE `mission0.map` section 1002 are byte-identical (160,800 bytes; SHA-256 `23ea183dcfdd87383e753b1d272a13bd37499bfd0617007ed6a924912164b1f7`). Private report: `/mnt/data/stronghold_map_deep_audit.json`, SHA-256 `1b15923cf8a6df3397a0c2d6c8c0d8382c40cf1f330b6c2834bcda691d627689`.
- Audited the exact owner HD executable `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; PE32/i386 GUI, ImageBase `0x00400000`, EntryPoint RVA `0x001394d4` / VA `0x005394d4`, SizeOfImage `0x012ab000`, 14 import DLL descriptors, 185 imports (180 named + 5 ordinals). The real startup chain is: PE entry thunk `0x005394d4` → security-cookie initializer `0x00548079` → CRT startup `0x005392f4` → actual WinMain `0x00530960`. Therefore the current XEX must eventually reproduce CRT startup arguments/stack/TIB and dispatch into WinMain; merely loading the PE or setting EIP to the entrypoint is not execution.
- Cross-checked the 185 imports against the current HLE registry plus the separate `clock_hle_bind_imports` stage. Nine timing APIs are implemented and separately bound (GetTickCount, QPC/QPF, timeGetTime, timeBegin/EndPeriod, timeGetDevCaps, timeSet/KillEvent). The remaining two source imports are `KERNEL32.RtlUnwind` and `KERNEL32.RaiseException`; they are not in the current export registry. `win32_seh.c` explicitly provides only a bounded FS:[0] registration-chain snapshot; it does not dispatch exception handlers, construct exception/context records, or perform unwind. Thus current HLE import coverage for this exact PE is 183/185, not 185/185, and original startup dispatch remains blocked until correct SEH semantics are implemented and tested.
- Disassembly confirmed the two RaiseException call sites: `0x00536ee8` raises `0xC000000D` (invalid parameter) and `0x0053e61c` raises `0xC0000409` (stack-cookie failure). RtlUnwind call sites are `0x00537079` and `0x005428e0`; they must be traced with their actual guest stack arguments and cleanup semantics before implementation. Do not bind these to no-op or generic error-return stubs.
- Corrected the meaning of the historical G1 PE import evidence: 185/185 identities were parsed from the PE import directory; this did not prove that every identity had a runtime HLE handler. No production source/XEX changed and no runtime gate was closed.
- Immediate next implementation blocker: implement real single-thread x86 SEH dispatch/unwind for the verified Stronghold call patterns, add the two missing imports, build host differential tests for handler chain/termination/unwind, then enable the CRT→WinMain startup path only after the remaining call-closure and import tests pass.

## 2026-12-06 — Full native-port mandate resumed; original audio-source audit

- User explicitly directed implementation of the complete native port: original PE32 logic and real entrypoint; real HD/DE MAP+GM1 loading; original-game Xenos rendering; music/SFX/voice; Russian UI and voice; controller-only RTS interaction; campaign/build/combat/save/soak validation; JTAG/GOD only after acceptance.
- Re-read current main runtime. The current XEX still does **not** dispatch the original PE32 entrypoint: `xbox360/CMakeLists.txt` states the PE32 bootstrap is dormant until entry lift, imports, SEH and differential gates close. MAP section 1002 currently builds GM1 draw-list/bindings and stores scene metadata, but the inspected path explicitly logs that this is telemetry; it does not submit the real GM1 world to Xenos. The current visible renderer remains a preview/art diagnostic.
- Audited owner-provided loose audio inventories: HD = 0 loose WAV/OGG/MP3/MIDI/ADX/WEM/BNK; DE = 0; Stronghold 2001 = 53 WAV files, all under `Super Castle Attack/fx`, total 1,002,838 bytes. RIFF inspection: 52 IMA ADPCM and 1 PCM; these are SCA effects/short cues, not proof of the main HD campaign soundtrack or Russian voice-over. No audio runtime is currently wired into the target. Private inventory report SHA-256: `00dcb4329f99723af1b462aeb9ff53c8290f48e5adcb3451c4bd7bb8a692a142`.
- Latest exact-XEX Xenia run `47622039760` / commit `6584bbacb60db312e4695027dd0a3d93581c7039`: XEX process survived 15 seconds; screenshot viewport was 1280×694 with exactly 2 colors. This is process-survival only, not a graphics/gameplay pass. Gate-B and G3 private CI jobs were skipped.
- No production code, asset, or release package changed in this audit. No gate was closed. Next implementation priority remains the verified MAP/GM1-to-Xenos world-render path, with original game semantics established before enabling any speculative draw order/height interpretation; in parallel, continue the PE32 entrypoint lift. Audio remains blocked on locating the actual HD/DE campaign soundtrack/voice source and defining the Xbox 360 playback path.

## 2026-12-06 — DE MAP/GM1 drop-in replacement allowed

- User confirmed that DE MAP and GM1 assets should be used to replace HD resources whenever they are easy, low-cost drop-in replacements.
- Policy refined: use DE directly when the native container/record layout, dimensions, palette/format, atlas geometry, resource IDs, multipart references, CRC/bounds and runtime-loader expectations match. A deterministic low-cost **offline** conversion is also acceptable; preserve source hashes and conversion provenance. Keep HD only for individual missing/incompatible/high-cost resources; Stronghold 2001 remains a secondary fallback/reference.
- Required per-resource verdicts: `DIRECT_REPLACE`, `OFFLINE_CONVERT`, `HD_FALLBACK`, or `REJECT`, each supported by evidence. Do not claim DE GM1 availability until actual GM1 payloads are located and validated, including possible Unity-bundle extraction.
- Existing evidence unchanged: 173 DE MAPs / 78 unique payloads / 95 exact HD aliases; 2,075 selected-section decode/CRC checks; 999 section-1002 IDs crosswalked to six HD/2001 GM1 ranges. Full DE mission/object/runtime compatibility remains open.
- No code/assets changed and no release gate closed in this policy update.

## 2026-12-06 — DE-first / HD-second resource priority clarified

- User instruction: prioritize original Stronghold: Definitive Edition (DE) and Stronghold HD resources. Adopted strict order: **DE first**, **HD second as compatible baseline/fallback**, and **Stronghold 2001 only as a secondary fallback/reference** when DE/HD lacks a required resource or 2001 compatibility is independently proven.
- Verified source archive identity from the ReadyAssets manifest: DE `Stronghold DE.rar` — 166,014,178 bytes, SHA-256 `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3`, 794 files / 223,897,650 extracted bytes; HD `Stronghold HD.rar` — 132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`, 918 files / 247,952,164 extracted bytes; 2001 archive is retained as secondary only.
- Existing DE MAP evidence remains unchanged: 173 DE MAPs in the 415-map corpus, 78 unique DE payloads plus 95 exact SHA aliases to HD; 2,075 selected-section decompression/CRC checks pass; all 999 observed nonzero section-1002 IDs resolve through the existing six HD/2001 GM1 ranges. This does **not** establish full DE mission/object/runtime compatibility. No standalone DE GM1 files have yet been verified.
- Execution rule: audit unique DE MAPs first with the production decoder, all runtime-required sections, CRCs, dimensions/layout, section-1002 IDs and mission/object semantics. Promote only verified DE content; use HD fallback; consult 2001 only as secondary source. Preserve streaming, SHA deduplication, ≤440 MiB system-memory target, 10 MiB Xenos eDRAM render-target budget, and measured CPU/frame/load/storage costs. Do not import Unity runtime or bulk high-resolution assets.
- This is a priority/policy and journal update only; no code/assets were modified and no compatibility gate was closed.

## 2026-12-06 — DE asset reuse preference and resource-budget policy

- User instruction recorded: reuse Stronghold: Definitive Edition (DE) source/assets when they are technically compatible and provide a meaningful content/quality benefit without materially increasing Xenon CPU, RAM, Xenos bandwidth, storage, or load-time costs. Prefer original source data and verified existing game logic over re-creating equivalent systems.
- Reconciled DE MAP evidence: the audited corpus contains 173 DE MAPs within 415 total HD/2001/DE maps; all 415 passed the selected-section decompression/CRC corpus checks (2,075 section checks), and all 999 distinct nonzero section-1002 global IDs resolve through the existing six-resource HD/2001 GM1 registry. The ReadyAssets manifest has 78 unique DE MAP payloads plus 95 exact SHA-256 aliases to HD. This supports using DE MAPs as optional additional map content after the per-map required-section checks; it does not prove that the DE renderer, mission scripts, buildings, object sets, save data, or every other MAP section is interchangeable at runtime.
- DE source inventory currently has zero standalone GM1 files. Do not claim DE GM1 reuse until embedded Unity/asset-bundle content is separately extracted and independently format-validated. For the presently proven tile/object references, reuse the existing HD/2001 GM1 resources; all six crosswalk resources have matching HD/2001 hashes.
- Resource-cost guardrails: keep DE maps as on-demand/streamed variants, not an always-resident corpus; deduplicate exact SHA aliases; do not import Unity runtime/code or bulk high-resolution DE textures into the XEX; convert/resize offline only when required; measure decoded memory, peak working set, CPU decode time, draw calls and storage delta before promoting any DE asset. Reject changes that threaten the existing ≤440 MiB system-memory target or Xenos 10 MiB eDRAM render-target budget, or regress frame time/load time without a measurable benefit. Keep HD assets as fallback and fail closed for unverified resources.
- Directional compatibility caution: Firefly documents that original Stronghold/HD maps can be opened in DE; that alone does not establish reverse compatibility. Our DE→HD use decision is based on the audited MAP/section-1002 corpus evidence above, with remaining runtime semantics still gated.
- No code or asset payload was changed in this checkpoint; this is a project policy update. Gameplay renderer, original PE32 entrypoint/game loop, physical Xbox 360 test and release gates remain open.

## 2026-12-06 — MAP decoder failure isolation instrumentation

- Added diagnostic-only assertions to `xbox360/tests/test_asset_probe.c::test_map_preview_decoder` so the next run distinguishes: initial DCL decode failure; decoded dimensions/byte-count/CRC/RGBA mismatch; unexpected CRC-mismatch rejection; or missing CRC mismatch reporting.
- Test assertions and acceptance criteria are unchanged. This is instrumentation, not a decoder fix.
- Test commit: `6b634ee921d25c6597fb7fa2385487058d765fb7`. Its Fast Track run `47620691660` was cancelled before jobs. Latest subsequent push run `47620699068` was also cancelled before jobs; neither provides test evidence.
- Current task: obtain a non-cancelled run and use the new exact diagnostic to isolate the MAP fixture failure before any source fix. Do not weaken/bypass the decoder test.

## 2026-12-06 — MAP preview fidelity and false-isometric path disabled

- Sourcehold reference confirms that MAP preview data is a 200×200 indexed bitmap: 512-byte little-endian RGB555 palette followed by 40,000 palette indices. The reference decoder converts the palette using 5-bit channel replication `(v << 3) | (v >> 2)` (Sourcehold `Preview.py` / `palette/__init__.py`).
- Native `map_decode.c` now uses that exact expansion rather than `v << 3`; white/primary colours now reach 255 rather than 248. Public helper `stronghold_map_rgb555_to_rgba` added. Exhaustive `xbox360/tests/test_map_rgb555.c` covers all 32,768 RGB555 words and opaque alpha. The existing MAP preview fixture golden was corrected from the lossy 248 vectors to Sourcehold's 255 vectors.
- Found and corrected a second visual-semantic error: the runtime was converting each thumbnail pixel into an isometric diamond and presenting it as if it were map geometry. This is not a valid inference from the MAP preview format. The isometric thumbnail mesh is now opt-in behind `STRONGHOLD_ENABLE_EXPERIMENTAL_MAP_DIAMOND_PREVIEW`; normal runtime renders the authentic 200×200 palette bitmap as a square texture. This is a thumbnail-fidelity correction, not the actual gameplay-world renderer.
- Commits: palette API `589a8b853b0d44b8626e5bea20a9892bb266ba5b`; decoder `f105ee08afa1877eee71abcf564c0318f5647932`; exhaustive test `d383a835daf55a8717a30bd4c100e6ea94d26f30`; Fast Track test hook `1358a43a9c001627c8b9f148521b35720357d8a4`; thumbnail geometry opt-in `2fb80a73d9a1e4c4960e20d6b7534e93f16611b9`; fixture golden correction `c8f23f063d1e1aed569fbc6dd4c9ed4c7659fdb7`.
- Two earlier Fast Track attempts failed at the existing MAP preview fixture because its golden pixels still expected the old lossy 248 values. The golden was corrected on the current HEAD; Fast Track run `47620616208` on `c8f23f063d1e1aed569fbc6dd4c9ed4c7659fdb7` was still running at this checkpoint. No PASS is claimed until it completes.
- No XEX build, Xenia gameplay, or release gate is claimed from this work. Original game loop, full GM1 world compositor, controller-only gameplay, save/load, performance, physical Xbox 360 test, JTAG playable release, and GOD remain open.

## 2026-12-06 — Fast Track regression captured: MAP preview decoder fixture

- Fast Track run `47620551214` on code commit `7233aadcb15742d76c618b4e89ed07e5d43079ef`: source archive lock PASS; host smoke/packager PASS; G3 and Gate-B SKIPPED (private asset CI mount absent); Gate-A host tests FAILED before static analysis, R101, XSDK, XEX2 or Xenia.
- Exact failure: `xbox360/tests/test_asset_probe.c::test_map_preview_decoder` returned false with aggregate message `MAP PKWARE-DCL decompression, palette preview, CRC, or bounds validation`. Other preceding HLE, game-text, TGX, GM1 and manifest tests logged PASS. No exact sub-assertion is yet isolated.
- Failure artifact ID `15974984441`, ZIP SHA-256 `cfab7c698395876f8b40e4d1ec026a84b681cd1a744a0933fffb2809f210dba2`; only a 245-byte empty/diagnostic artifact, no XEX.
- This failure is in the existing synthetic MAP decoder test, not yet attributed to the newly added runtime CRC/dimension gate (that gate is in `main.c`, which was not reached by this host fixture). No release evidence is produced.
- AUTO-FIX cycle 1: isolate the decoder fixture's individual failure conditions (DCL return code/output byte count, decoded dimensions, CRC, RGBA bytes, malformed magic/length). Do not weaken the test or bypass it. Re-run Gate-A before XSDK/XEX2.
- Release gates remain open.

## 2026-12-06 — Fail-closed MAP preview texture gate

- Found a runtime integrity gap in `load_map_preview`: the decoder reported the embedded preview CRC result, but the caller uploaded RGBA pixels even when the CRC mismatched. The renderer also relied on the mesh builder to reject non-200×200 dimensions later, after decoding and before a clear diagnostic.
- Added a pre-upload gate: only CRC-valid 200×200 previews are accepted. Invalid CRC or unexpected dimensions now free the preview, candidate world storage, and source MAP buffer, log the rejection, and return without allocating/uploading a GPU texture.
- Minimal source change: `xbox360/main.c`; commit `7233aadcb15742d76c618b4e89ed07e5d43079ef`.
- Validation status: source-level diff only at this checkpoint. Fast Track must compile and run host/XEX checks on this commit before the fix is considered CI-verified. No gameplay or release gate is closed.
- Next: verify current Fast Track, then add a synthetic integration test covering CRC-mismatch and wrong-dimension rejection at the preview-consumer boundary. Continue GM1 compositor and original entrypoint work only against verified semantics.

## 2026-12-06 — MAP preview palette fidelity correction

- Continued the MAP preview → Xenos texture path audit. The runtime already decodes the embedded MAP preview to a 200×200 indexed image and uploads RGBA8 to Xenos; the preview bytes are a 512-byte little-endian RGB555 palette followed by 40,000 palette indices. This is the Sourcehold MAP preview format, not a 40,000-tile gameplay mesh.
- Compared the native palette expansion with the Sourcehold reference implementation (`sourcehold/maps/Preview.py` and `sourcehold/palette/__init__.py`). Found a real colour-fidelity defect: native code used `channel5 << 3`, which caps white at 248; Sourcehold expands 5-bit channels by bit replication `(v << 3) | (v >> 2)`, reaching 255. Replaced the lossy conversion with the exact RGB555→RGBA8 expansion, preserving R/G/B bit fields and opaque alpha.
- Exposed the conversion as `stronghold_map_rgb555_to_rgba` and added `xbox360/tests/test_map_rgb555.c`, exhaustively checking all 32,768 RGB555 words and alpha, plus black/white/primary-colour vectors and NULL handling.
- Added the exhaustive test to Fast Track before the remaining host suite. Code commits: header `589a8b853b0d44b8626e5bea20a9892bb266ba5b`; decoder `f105ee08afa1877eee71abcf564c0318f5647932`; test `d383a835daf55a8717a30bd4c100e6ea94d26f30`; CI `1358a43a9c001627c8b9f148521b35720357d8a4`.
- Fast Track run `47620473228` was queued/pending at journal time; no PASS is claimed until job output arrives. Earlier push-triggered runs for intermediate commits were cancelled and provide no test evidence.
- This fixes MAP preview colour expansion only. It does not implement the GM1 world compositor, prove the isometric gameplay projection, connect the original PE32 entrypoint, or establish playable gameplay. Existing scene-store records remain metadata; MAP preview remains a diagnostic thumbnail path. No release gate is closed by this change.

## 2026-12-06 — MAP/GM1 rendering-path audit and main/STATE reconciliation

- Re-read the live `main` branch rather than relying on the older session snapshot. Current HEAD is `8d1481867fca814a2f77345b9cb13b5f9b93f9d6` (parent `ed48c806ed52763d5c0fbd9502a7c7ab186862c2`); the previous STATE checkpoint was stale at `132658c4dd0e78a935dde9400e915494418b5711`. No source code was changed in this audit.
- Audited the native path: `map_world.c` decodes ten typed MAP sections and verifies section CRCs; `map_gm1_draw_list.c` resolves section-1002 global IDs into six GM1 resource ranges; `map_gm1_binding.c` resolves local GM1 records to tile-collection parts or MISC1 images; `map_gm1_catalog.c` validates record tables and multipart geometry; `map_gm1_scene_store.c` persists validated scene placements. The scene store currently stores coordinates/rectangles only and is not itself a rasterizer or GPU draw submission path.
- Confirmed the real-data crosswalk evidence already in STATE: 415/415 owner MAP files, 999 distinct nonzero section-1002 IDs, zero unmapped, all mapped to six actual HD/2001 GM1 resource ranges. This proves metadata/resource resolution for that corpus, not correct visual composition or runtime display.
- Verified MAP probe host workflow run `47620217171` completed SUCCESS on this HEAD. Artifact `15975665129`, 12,543 bytes, digest `sha256:0abef29611d42b2e935c91907a13f9954c3df57f3440c1a1a41d176002b563aa`. The triggering commit fixes JSON report newline encoding in `tools/tests/test_map_corpus_probe.py`; it is a host-probe/report validation, not a game/XEX build.
- Fast Track run `47620217166` was observed in PENDING state on the same HEAD; its jobs endpoint returned zero jobs at audit time. No build or Xenia evidence is attributed to that run. Last completed verified Fast Track remains run `47619383242` on `b98f014c701fae0fbe50bf44a47e29b7a3deb7d1`: XEX2 build and process survival only, diagnostic two-colour frame, no gameplay.
- Rendering blocker refined: next asset-side task is to decode and validate embedded MAP preview data, compare an offline renderer against the original preview, then implement a tested GM1 tile/object compositor and submit actual textured geometry through the existing Xenos backend. Do not feed scene-store metadata directly to GPU as if it were already renderable. Keep original PE32 entrypoint wiring disabled until G1/ABI evidence permits it.
- Acceptance remains unchanged: no original Stronghold main loop, full menu/map/gameplay, controller-only scenario, save/load, 720p/60 measurement, physical Xbox 360 test, JTAG playable release, or GOD package has been proven. No release gate is closed by this audit.

{
  "schema_version": 1,
  "project": "StrongholdHD",
  "repository": {
    "full_name": "l3xtownbeats/STRONGHOLD-XBOX360",
    "branch": "main",
    "head_checked": "132658c4dd0e78a935dde9400e915494418b5711",
    "head_before_ci_fix": "1a20a96dead905606e9ebb9f8345ae8978242012",
    "head_checked_note": "Journal checkpoint based on main HEAD 132658c4dd0e78a935dde9400e915494418b5711. Latest validated Fast Track remains run 47619383242 on b98f014c701fae0fbe50bf44a47e29b7a3deb7d1 (Gate-A/XEX2 success; Xenia diagnostic HUD only). PCRecomp CFG run 47618899041 closes all four 32-entry BSS switch tables and validates 128/128 alias CFG roots. Local section-1002 crosswalk covers 415 owner MAPs and 999/999 nonzero IDs against actual HD/2001 GM1 records. MAP preview decode utility was merged at d02c724 but still needs a fresh host build and real-map test.",
    "last_state_commit": "132658c4dd0e78a935dde9400e915494418b5711",
    "journal_checkpoint": "2026-12-06: PCRecomp run 47618899041 closes four BSS arrays (128/128 CFG alias roots, index domains 0..31). Local owner MAP section-1002 dump/crosswalk: 415/415 maps, 999 distinct nonzero IDs, 0 unmapped; all resolve to actual HD/2001 GM1 records. Preview decoding/render comparison and runtime wiring remain open.",
    "note": "Original Stronghold.exe and owner assets remain excluded from public repository. Current public CI pre-N package is diagnostic-only and explicitly contains no original game data.",
    "last_journal_checkpoint": "2026-12-06: locally re-downloaded and rehashed PCRecomp run 47618899041 artifact; independently inspected bss-switch-table-audit.json and 128 alias seeds. Four BSS tables proven 32 entries each, CL&0x1F index domain 0..31, 128 unique .text targets, CFG alias roots 128/128 PASS. Closed only G1-RUNTIME-BSS-SWITCH-TABLES; G1 remains partial.",
    "latest_verified_ci": {
      "workflow": "Stronghold Xbox 360 Fast Track",
      "run_id": 47619383242,
      "head_sha": "b98f014c701fae0fbe50bf44a47e29b7a3deb7d1",
      "status": "completed",
      "conclusion": "success",
      "jobs": {
        "host_smoke": "success",
        "source_archive_lock": "success",
        "gate_a_host_tests": "success",
        "gate_a_static_analysis": "success",
        "gate_a_r101": "success",
        "gate_a_xsdk_xex2": "success",
        "gate_b_private_real_map_gm1": "skipped",
        "g3_independent_512_record_pixel_oracle": "skipped",
        "xenia_canary": "success_process_survival_and_unverified_two_color_frame",
        "diagnostic_prerelease": "success",
        "release_lock": "success_diagnostic_only",
        "v1_0": "skipped"
      },
      "xex": {
        "bytes": 815104,
        "sha256": "87c61b524212d0fccc0c354029157e57c01b18304929ecb2838857cf2223be08",
        "title_id": "0x53545250",
        "libraries": 2,
        "sections": 3
      },
      "xenia_artifact": {
        "artifact_id": 15974877785,
        "zip_sha256": "701008078dec0814fdaf8903b7cbf611af0ad718b769ff7a119021fe793a1dd8",
        "resolution": "1280x720",
        "unique_colors": 2,
        "visual_status": "NONBLACK_FRAME_UNVERIFIED"
      },
      "release_ledger": {
        "closed_gates": 1,
        "total_gates": 11,
        "g1_g9_complete": false,
        "release_authorized": false
      },
      "acceptance_boundary": "XEX2 build and process survival are not gameplay acceptance; no physical console test."
    },
    "followup_ci": {
      "run_id": 47618572662,
      "run_number": 4331,
      "head_sha": "6fc9c3997fca2ac1422587becb91f51616d428c9",
      "status": "cancelled",
      "jobs": "not returned",
      "artifacts": "none returned",
      "interpretation": "No build or runtime evidence."
    }
  },
  "branch": "main",
  "state_bootstrap": {
    "status": "created",
    "inspected_head_before_bootstrap": "9c1f9f5a2050b3bcbdaf6019c154dea46c0a5586",
    "authoritative_gate_ledger": "gates.status",
    "changelog": "CHANGELOG-AUTO.md",
    "note": "STATE.json is the handoff summary. gates.status retains the pre-existing historical gate ledger and now also contains mandate_vfinal_max.gates (G1-G12); STATE.mandate_vfinal_max mirrors the current user mandate."
  },
  "platform": {
    "target": "Xbox 360 Xenon PPC / ATI Xenos",
    "deployment": [
      "Freeboot",
      "RGH",
      "JTAG"
    ],
    "launch_filename": "StrongholdHD.xex",
    "title_id": "0x53545250",
    "only_one_xex": true,
    "first_release": "JTAG",
    "second_release": "GOD/STFS"
  },
  "last_known_artifact": {
    "status": "diagnostic_scaffold_not_playable",
    "executable": "StrongholdHD.xex",
    "bytes": 831488,
    "sha256": "3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1",
    "title_id": "0x53545250",
    "last_verified_commit": "8627e217d045ff8445087062e621721716ca9efc",
    "evidence_run_id": 47616976898,
    "build_artifact_id": 15973134106,
    "build_artifact_zip_sha256": "1cb897a4e0e92be84c999bcb5c5de2f95e6dd8a1be3567782f066ac2dc4e9e1a",
    "normalized_artifact_id": 15973633824,
    "normalized_artifact_zip_sha256": "c87231b20b1a96771101173729111fdabb0ad52a9fa0039bd00fe7b64709e159",
    "xenia_artifact_id": 15973169227,
    "xenia_artifact_zip_sha256": "8d99ad8fa6c8355c964a4c2891318447a7fdb00945527f912332ccb650b7033d",
    "xenia_smoke": "Xenia Canary exact-XEX boot survived 15 seconds; no fatal marker. Screenshot has exactly 2 colors and shows diagnostic HUD only: CORE DATA 0/5, MLB/TEX missing, IMAGE not found, fallback ЯЯ, menu catalog/mission unavailable. This is process-survival only, not graphics/gameplay acceptance.",
    "distribution_artifact_id": 15973658625,
    "distribution_zip_sha256": "5f832b99fb884de541ae159f96ddb2e4ad4037e457bedcd75f642ee536a58b15",
    "jtag_zip_name": "StrongholdHD-XEX2-FreeBoot.zip",
    "jtag_zip_bytes": 357795,
    "jtag_zip_sha256": "76067c03aba00ac53565504378bd093616b723fa32105f800261c77818b2706c",
    "embedded_executable_count": 1,
    "embedded_xex_sha256": "3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1",
    "playable": false,
    "runtime_acceptance": "DIAGNOSTIC_ONLY; no original game data mounted, no original PE32 entrypoint/game loop, no original menu/map/gameplay.",
    "xenia_screenshot_sha256": "925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33",
    "xenia_log_sha256": "d9e449bdf2264fdbcf105561abf6efebbde3abff13039b723a1d2a0b2de15d1b",
    "xenia_capture": {
      "resolution": "1280x720",
      "viewport": "1280x694",
      "nonblack_pixel_ratio": 1,
      "unique_colors": 2,
      "status": "NONBLACK_FRAME_UNVERIFIED",
      "runtime_survival_seconds": 15,
      "process_survival": "PASS"
    }
  },
  "active_front": {
    "immediate": "Local owner-source section-1002 crosswalk PASS: 415/415 MAPs (HD179, 2001 63, DE173), 415/415 section-1002 dumps/CRC checks, 999 distinct nonzero global IDs, 0 unmapped. All resolve to six registry ranges and actual HD/2001 GM1 records; all six resource files are byte-identical across those editions. G1 BSS switch-table subgate also CI PASS: four 32-entry arrays, 128/128 CFG alias roots, index 0..31.",
    "next": "Decode and CRC-check embedded MAP previews; trace the retail section-1002 consumer; implement an offline renderer from the six verified GM1 resources and compare it with the original preview. Then wire only proven map layers into the persistent GM1 scene and Xenos renderer. Do not equate local crosswalk or host utility validation with runtime acceptance.",
    "primary_recompilation_path": {
      "guest": "x86-32 PE32",
      "target": "Xenon PowerPC",
      "lifter": "PCRecomp x86-32 CPU-struct lifter",
      "status": "PCRecomp startup four-function slice generated as a research artifact; excluded from default production build because its guest-memory ABI header/runtime is not yet integrated. Bootstrap execution remains gated; host/XSDK/Xenia runtime acceptance pending.",
      "rationale": "XenonRecomp/UnleashedRecomp are PPC-to-C recompiler approaches, not x86-32 PE32 lifters. PCRecomp is the guest-code translation stage; Xenon integration remains gated on semantic differential tests and runtime ABI closure."
    },
    "latest_checkpoint": "Local section-1002 → GM1 crosswalk verified for all 415 owner MAPs and 999 distinct nonzero IDs against actual HD/2001 records. BSS CFG alias-root subgate CI PASS (128/128). No offline render comparison or Xbox runtime loading yet."
  },
  "recon": {
    "source_executable": "Stronghold HD/Stronghold.exe",
    "format": "PE32/i386",
    "import_count": 185,
    "named_imports": 180,
    "ordinal_imports": 5,
    "current_hle_binding_entries": 153,
    "unregistered_import_modules": [
      "SHFOLDER",
      "COMDLG32",
      "ADVAPI32",
      "SHELL32",
      "OLE32",
      "BINKW32",
      "MSS32",
      "WSOCK32",
      "DPLAYX"
    ],
    "function_map": "not complete",
    "entrypoint_wired": false,
    "game_loop_executing": false,
    "bytes": 2787616,
    "sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
    "version_string": "1.11",
    "pe_timestamp": "2013-10-31",
    "entry_point_va": "0x005394D4",
    "pcrecomp_revision": "904ac3129d0c9d05efbeec19a1dce6abbe7f5d26",
    "pc_decomp_compatibility": "The public pc_decomp_strhld GOG 1.41 executable hashes do not include this HD 1.11 binary; generated code/address maps are not reusable.",
    "source_archive": {
      "filename": "Stronghold HD.rar",
      "bytes": 132672590,
      "sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82",
      "extraction": "PASS via libarchive RAR5 reader",
      "extracted_files": 918,
      "extracted_bytes": 247952164,
      "private_manifest_sha256": "d7b7e8c196fa879a647f83c85ff9980d29e0cbc8f352ffded0e9e763f76ab7e9",
      "ci_mounted": false
    },
    "pe32_preflight": {
      "executable": "Stronghold.exe",
      "bytes": 2787616,
      "sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "machine": "i386 / PE32",
      "image_base": "0x00400000",
      "entry_rva": "0x001394D4",
      "entry_va": "0x005394D4",
      "size_of_image": "0x012AB000",
      "sections": [
        ".text",
        ".rdata",
        ".data",
        ".rsrc"
      ],
      "imports": {
        "modules": 14,
        "total": 185,
        "named": 180,
        "ordinal": 5
      },
      "base_relocations": {
        "rva": "0x00000000",
        "size": 0,
        "relocations_stripped": true
      },
      "control_flow_preflight": {
        "direct_call_target_candidates": 2576,
        "indirect_call_jump_sites": 1044,
        "candidate_pointer_runs": 71,
        "marker_rows_including_entrypoint": 2577,
        "status": "preliminary objdump candidates only; not recursive CFG-verified"
      },
      "report": {
        "json": "StrongholdHD_PE32_RECON.json",
        "json_sha256": "5ae0b794f122e85ecab7400f887661d904a3a2e221527a62ee78410e6232c164",
        "bundle": "StrongholdHD_PE32_RECON_PRELIM.zip",
        "bundle_sha256": "f962494441489e8e23b887b57cb9dc217cc15434e7bcd2df310fc57b1d2e85ea"
      },
      "entrypoint_path": {
        "pe_entry_va": "0x005394D4",
        "crt_startup_va": "0x005392F4",
        "winmain_candidate_va": "0x00530960",
        "evidence": "CRT startup pushes nCmdShow, lpCmdLine, hPrevInstance=0, hInstance=0x00400000 and calls 0x00530960; target returns ret 0x10. WinMain calls GetModuleFileNameA, SetCurrentDirectoryA, CreateMutexA, timeBeginPeriod and uses the Win32 message pump.",
        "status": "high_confidence_static_inference_not_runtime_execution"
      }
    },
    "import_coverage": {
      "pe_imports": 185,
      "registry_exports": 204,
      "named_registry_exports": 199,
      "ordinal_registry_exports": 5,
      "clock_exports": 9,
      "hle_implemented_exports": 213,
      "currently_resolved_import_names": 183,
      "unresolved_imports": 2,
      "coverage_percent": 98.92,
      "unresolved_by_module": {
        "KERNEL32.dll": 2
      },
      "note": "After explicit fail-closed bindings for 34 Miles, 11 Bink, seven optional Win32/OLE APIs and SHGetFolderPathA, static PE32 name/ordinal import binding is 183/185 (98.92%). The only two unbound imports are KERNEL32!RaiseException and KERNEL32!RtlUnwind. Static binding does not prove semantic compatibility or startup execution.",
      "bundled_dll_export_name_matches": 46,
      "unbound_with_no_bundled_export_candidate": 9,
      "potential_name_coverage_after_guest_module_loader": "176/185 (95.14%); name-resolution potential only, not semantic compatibility"
    },
    "existing_hand_lifts": {
      "stronghold_hd_lifts_c": 20,
      "stronghold_hd_resource_lifts_c": 5,
      "linked_in_production_cmake": false,
      "registered_in_production_dispatch": false,
      "status": "research_prototypes_only_not_production_game_logic",
      "note": "These manual translations are not PCRecomp output and are not compiled into the current production XEX; no profile evidence was found to justify expanding this path."
    },
    "bundled_dll_export_audit": {
      "status": "EXACT_NAME_MATCHES_STATIC_ONLY_NOT_RUNTIME_BOUND",
      "audit_date": "2026-12-06",
      "main_executable_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "report_markdown": "docs/STRONGHOLD_HD_BINK_MILES_EXPORT_MATCH_2026-12-05.md",
      "report_json": "docs/stronghold_hd_bink_miles_export_match.json",
      "exact_name_matches": 46,
      "matches_by_module": {
        "binkw32.dll": "11/11",
        "Mss32.dll": "34/34",
        "shfolder.dll": "1/1"
      },
      "unresolved_hle_imports": 62,
      "matched_by_bundled_exports": 46,
      "no_bundled_export_candidate": 16,
      "potential_static_name_coverage_if_guest_modules_are_loaded": "169/185 (91.35%)",
      "runtime_bindings_added": 0,
      "modules": {
        "binkw32.dll": {
          "bytes": 310835,
          "sha256": "ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48",
          "image_base": "0x30000000",
          "entry_rva": "0x0002DAC5",
          "size_of_image": "0x0006D000",
          "imports": 107,
          "named_exports": 84,
          "relocation_directory": {
            "rva": "0x00067000",
            "size": "0x0000523C",
            "entries": 10234,
            "types": {
              "HIGHLOW": 10202,
              "ABSOLUTE": 32
            }
          }
        },
        "Mss32.dll": {
          "bytes": 348160,
          "sha256": "2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd",
          "image_base": "0x21100000",
          "entry_rva": "0x0002F6B5",
          "size_of_image": "0x0005E000",
          "imports": 132,
          "named_exports": 351,
          "relocation_directory": {
            "rva": "0x00058000",
            "size": "0x00005448",
            "entries": 10504,
            "types": {
              "HIGHLOW": 10468,
              "ABSOLUTE": 36
            }
          }
        },
        "shfolder.dll": {
          "bytes": 22800,
          "sha256": "fd3f175e7d31a16e116616ab29c1b672ae4ed08d397fac014d1279b969af3b68",
          "image_base": "0x71300000",
          "entry_rva": "0x000027F6",
          "size_of_image": "0x00008000",
          "imports": 47,
          "named_exports": 2,
          "relocation_directory": {
            "rva": "0x00007000",
            "size": "0x00000154",
            "entries": 162,
            "types": {
              "HIGHLOW": 161,
              "ABSOLUTE": 1
            }
          }
        },
        "unicows.dll": {
          "bytes": 258352,
          "sha256": "f06f36fa03a5db4980c9d1120ada1d9e558515be73eff5b7cd34c48c0d9afd35",
          "image_base": "0x7F2D0000",
          "entry_rva": "0x0000E8F4",
          "size_of_image": "0x00041000",
          "imports": 863,
          "import_modules": 14,
          "named_exports": 507,
          "directly_imported_by_main_exe": false,
          "note": "Kept outside the initial load set until dynamic LoadLibrary evidence exists."
        }
      },
      "residual_unmatched_imports": [
        "WSOCK32 ordinals 52,57,115,116",
        "DPLAYX ordinal 1",
        "KERNEL32 RaiseException",
        "KERNEL32 RtlUnwind",
        "COMDLG32 GetSaveFileNameA",
        "COMDLG32 GetOpenFileNameA",
        "ADVAPI32 RegQueryValueExA",
        "ADVAPI32 RegCloseKey",
        "ADVAPI32 RegOpenKeyExA",
        "SHELL32 ShellExecuteA",
        "OLE32 CoCreateInstance",
        "OLE32 CoUninitialize",
        "OLE32 CoInitialize"
      ],
      "limitations": [
        "The 46 records are exact import-name/export-name matches only; no DLL has been loaded or executed by the Xbox runtime.",
        "The PE mapper currently loads one image and applies HIGHLOW relocations; multi-module dependency loading, export-directory resolution, forwarded exports, DLL entrypoint initialization and dynamic LoadLibrary are not implemented.",
        "Bink and Miles bring 239 additional Win32 dependency imports (107 and 132 respectively); they must also be resolved semantically.",
        "Export presence does not verify ABI, structure layouts, callback behavior, threading, file lifetime, audio/video timing or Xbox host equivalence."
      ]
    },
    "guest_module_registry": {
      "status": "IMPLEMENTED_STATIC_BINDING_TESTS_PASS",
      "source_files": [
        "xbox360/guest_module_registry.h",
        "xbox360/guest_module_registry.c"
      ],
      "production_target_linked": true,
      "reuses_existing": [
        "pe32_image.c export-name/ordinal resolver",
        "win32_imports.c HLE import table",
        "pe32_loader.c PE32 mapping/import metadata"
      ],
      "behavior": [
        "bounded registry of already-mapped PE32 images",
        "case-insensitive basename matching",
        "name and ordinal export binding",
        "HLE fallback only when guest module is not registered",
        "all imports resolved and IAT slots validated before writes"
      ],
      "fail_closed": [
        "missing export from a registered module",
        "forwarded export (not yet followed)",
        "unresolved import",
        "invalid or overlapping IAT slot"
      ],
      "does_not_yet_do": [
        "read DLLs from game filesystem",
        "discover/load dependency graph",
        "run DLL entrypoints/DllMain",
        "FreeLibrary/refcount lifecycle",
        "resolve forwarded exports",
        "prove Bink/Miles ABI or runtime behavior"
      ],
      "current_fast_track_commit": "e3e12945c293e4f23e56d7b78f68bb7561e05159",
      "current_fast_track_run_id": 47595239850,
      "current_fast_track_status": "success"
    },
    "pcrecomp_pipeline_audit": {
      "date": "2026-12-06",
      "repository": "sp00nznet/pcrecomp",
      "revision": "904ac3129d0c9d05efbeec19a1dce6abbe7f5d26",
      "relevant_tools": [
        "tools/pe/pe_analyze.py",
        "tools/disasm/disasm32.py",
        "tools/lift/lift32_cpu.py",
        "tools/lift/difftest.py"
      ],
      "generic_translator_status": "REJECTED_FOR_PRODUCTION",
      "reason": "tools/lift/translator.py catches lift exceptions and emits placeholder FAILED functions into the generated dispatch table; violates no-stubs rule.",
      "required_adapter": "Use CPU-struct lifter with explicit reviewed catalog; fail batch on any lift error/unsupported instruction; emit source/revision/function/edge/generated-hash/difftest manifest.",
      "report": "docs/PCRECOMP_HD111_INTEGRATION_AUDIT.md",
      "report_commit": "59d010ade6d66106079c9363ee7966867c2351c2",
      "generated_game_code": false,
      "xdk_integration": false
    },
    "import_count_note": "Original PE32: 185 imports (180 named + 5 ordinal) across 14 DLL descriptors. The previously reported 84 refers to imports observed in the diagnostic XEX2, not the original PE32.",
    "pcrecomp_cfg_quality_audit": {
      "date": "2026-12-06",
      "workflow_run_id": 47606372714,
      "workflow_status": "success_catalog_only",
      "artifact_id": 15969636206,
      "artifact_sha256": "ef39509d2ee97cd3b438369d61d8539699d5081d75de132d4c9621be692cfb15",
      "recovery": {
        "functions": 7557,
        "thunks": 8,
        "leaves": 2107,
        "instructions": 2066943,
        "covered_bytes": 1330779,
        "code_bytes": 1380352,
        "coverage_pct": 96.41
      },
      "catalog_entry_kinds": {
        "start": 4168,
        "alias": 3266
      },
      "extent_audit": {
        "start_rows": 4168,
        "invalid_or_empty_ranges": 0,
        "size_end_mismatches": 0,
        "overlapping_start_extents": 0,
        "rows_missing_instruction_at_entry": 0,
        "all_start_extents_positive_disjoint_and_entry_aligned": true,
        "note": "External CFG blocks are expected cross-function branch reachability (tail jumps/shared epilogues/aliases), not invalid function extents."
      },
      "duplicate_block_start_addresses": 21527,
      "maximum_catalog_rows_owning_one_block_start": 139,
      "startup_chain": {
        "pe_entrypoint": {
          "va": "0x005394D4",
          "declared_size": 10,
          "cfg_blocks": 28,
          "external_cfg_blocks": 27,
          "bounded_instruction_starts": 2,
          "bounded_instruction_bytes": "10/10",
          "byte_gaps": 0
        },
        "crt_startup": {
          "va": "0x005392F4",
          "declared_size": 397,
          "cfg_blocks": 27,
          "external_cfg_blocks": 3,
          "bounded_instruction_starts": 127,
          "bounded_instruction_bytes": "397/397",
          "byte_gaps": 0
        },
        "winmain": {
          "va": "0x00530960",
          "declared_size": 2032,
          "cfg_blocks": 83,
          "external_cfg_blocks": 5,
          "bounded_instruction_starts": 487,
          "bounded_instruction_bytes": "2032/2032",
          "byte_gaps": 0
        },
        "security_cookie": {
          "va": "0x00548079",
          "declared_size": 148,
          "cfg_blocks": 9,
          "external_cfg_blocks": 0,
          "bounded_instruction_starts": 52,
          "bounded_instruction_bytes": "148/148",
          "byte_gaps": 0
        }
      },
      "quality_status": "BOUNDS_CONSISTENT_START_EXTENTS",
      "interpretation": "The initial extent-only audit incorrectly treated external CFG blocks as invalid. PCRecomp recursively follows direct branches and records downstream blocks beyond the linearly lifted body; clamp_extents bounds each start row. Correct checks show all 4,168 start extents are positive, size=end-address, disjoint, and entry-aligned. Startup rows have complete in-range instruction-byte coverage. CFG is still a candidate catalog only; semantic lifting and differential tests remain required.",
      "report_markdown": "docs/STRONGHOLD_HD_PCRECOMP_CATALOG_QUALITY_AUDIT_2026-12-06.md",
      "report_json": "docs/stronghold_hd_pcrecomp_catalog_quality_audit_2026-12-06.json",
      "audit_script": "tools/audit_pcrecomp_catalog.py",
      "workflow_integration": "The PCRecomp workflow now runs this audit and uploads its JSON/Markdown report with the catalog.",
      "lifting_status": "CATALOG_ONLY_REQUIRES_FAIL_CLOSED_LIFT_AND_DIFFERENTIAL_TESTS",
      "latest_workflow_run": {
        "workflow_run_id": 47618899041,
        "workflow_head": "946499c473bf10aaf89950b19899dcc256c19fbc",
        "status": "success_catalog_only",
        "artifact_id": 15974178332,
        "artifact_zip_sha256": "cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894",
        "catalog_rows": 7557,
        "start_rows": 4168,
        "alias_rows": 3389,
        "recovered_instructions": 2066943,
        "code_byte_coverage_percent": 96.41,
        "bss_switch_table_audit": "PASS: 4 runtime-initialized tables; 32 entries each; index domain 0..31; 128 target aliases recovered and all resolve to CFG rows",
        "indexed_call_table_byte_audit": "PASS: 7 tables, 16 load/call sites, 4,161 starts and 3,396 aliases",
        "lifting_status": "Catalog only; no full CFG semantic closure or production code link"
      }
    },
    "pcrecomp_generated_leaf_gate": {
      "date": "2026-12-06",
      "guest_function_va": "0x0054AAC5",
      "declared_size_bytes": 53,
      "catalog_entry_kind": "start",
      "catalog_instruction_count": 26,
      "generated_by": "third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py",
      "pcrecomp_revision": "904ac3129d0c9d05efbeec19a1dce6abbe7f5d26",
      "test_harness": "tools/experimental/pcrecomp_abi/tests/test_pcrecomp_generated_leaf.c",
      "reference_implementation": "tools/experimental/pcrecomp_abi/stronghold_hd_leaf_0054AAC5.c",
      "differential_cases": 2007,
      "checks": [
        "GPRs",
        "EIP",
        "CF/ZF/SF/OF/PF/AF",
        "packed architectural EFLAGS",
        "full 8 KiB guest-memory arena",
        "guest-memory fault behavior"
      ],
      "fail_closed": [
        "generated C must contain no RECOMP_TODO",
        "generated symbol L_0054AAC5 must exist",
        "host compile uses -Wall -Wextra -Werror"
      ],
      "workflow_run_id": 47618899041,
      "workflow_head": "946499c473bf10aaf89950b19899dcc256c19fbc",
      "status": "PASS",
      "production_linked": false,
      "release_gate_effect": "none_until_workflow_passes_and_Xenon_ABI_is_validated",
      "artifact_id": 15974178332,
      "artifact_zip_sha256": "cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894",
      "generated_c_sha256": "aae2cb1da08ed864f41b0742be81f19079577d4f1f102c4ae94379765f456556",
      "generated_c_bytes": 3905,
      "generated_todo_count": 0,
      "per_instruction_exception_guards": 28,
      "differential_result": "PASS (2007 cases)",
      "host_compile": "PASS: -Wall -Wextra -Werror"
    },
    "pcrecomp_startup_lift_smoke": {
      "workflow_run_id": 47618899057,
      "workflow_head": "946499c473bf10aaf89950b19899dcc256c19fbc",
      "status": "HOST_LIFT_AND_OBJECT_COMPILE_PASS_RESEARCH_ONLY",
      "artifact_id": 15974762493,
      "artifact_zip_sha256": "fdde811c6885f29d600c78e1bea77778b0124680b696912d8a072394725a8cc1",
      "generated_c_bytes": 95077,
      "generated_c_sha256": "8b95eb29ee3a81b7ec6aa8aedb703b27a56ebf23be7aedd1796748a34161f005",
      "generated_functions": [
        "L_005394D4",
        "L_00548079",
        "L_005392F4",
        "L_00530960"
      ],
      "generated_todo_count": 0,
      "per_instruction_exception_guards": true,
      "host_object": {
        "format": "ELF64 x86-64 relocatable",
        "compile_status": "PASS"
      },
      "test_scope": "TODO/symbol scan and host object compilation only; not differential runtime or Xenon XEX integration",
      "production_linked": false,
      "runtime_differential": false,
      "xenon_xex_integration": false
    },
    "startup_direct_call_closure": {
      "date": "2026-12-06",
      "source_executable_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "cfg_artifact_id": 15970540485,
      "cfg_artifact_sha256": "9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd",
      "seed_functions": [
        "0x005394D4",
        "0x00548079",
        "0x005392F4",
        "0x00530960"
      ],
      "direct_call_closure": {
        "reachable_start_rows": 1411,
        "additional_start_rows_beyond_seeds": 1407,
        "unique_direct_code_call_targets": 1409,
        "direct_code_call_references": 4979,
        "targets_missing_from_start_catalog": 0,
        "maximum_shortest_path_depth": 14,
        "shortest_path_depth_histogram": {
          "0": 4,
          "1": 82,
          "2": 238,
          "3": 302,
          "4": 296,
          "5": 233,
          "6": 144,
          "7": 44,
          "8": 20,
          "9": 21,
          "10": 15,
          "11": 5,
          "12": 4,
          "13": 2,
          "14": 1
        }
      },
      "indirect_call_sites": {
        "total": 619,
        "absolute_iat": 278,
        "other_memory": 28,
        "register": 309,
        "other": 4,
        "unique_direct_call_iat_slots": 124,
        "note": "Unique IAT slots used by absolute CALL [IAT] operands only; total absolute IAT operand references across all instruction kinds are recorded separately as 146."
      },
      "used_iat_hle_coverage": {
        "used_slots": 146,
        "bound": 145,
        "unresolved": 1,
        "coverage_percent": 99.32,
        "module_counts": {
          "KERNEL32.dll": 70,
          "mss32.dll": 27,
          "USER32.dll": 25,
          "binkw32.dll": 10,
          "WINMM.dll": 4,
          "WSOCK32.dll": 4,
          "ole32.dll": 2,
          "DDRAW.dll": 1,
          "DPLAYX.dll": 1,
          "GDI32.dll": 1,
          "SHFOLDER.dll": 1
        },
        "bound_modules": {
          "KERNEL32.dll": 69,
          "USER32.dll": 25,
          "WINMM.dll": 4,
          "ole32.dll": 2,
          "WSOCK32.dll": 4,
          "DDRAW.dll": 1,
          "DPLAYX.dll": 1,
          "GDI32.dll": 1
        },
        "unbound_modules": {
          "KERNEL32.dll": 1
        },
        "direct_call_subset": {
          "slots": 124,
          "bound": 123,
          "unresolved": 1,
          "coverage_percent": 99.19
        },
        "additional_pointer_or_thunk_subset": {
          "slots": 22,
          "bound": 22,
          "unresolved": 0,
          "coverage_percent": 100
        },
        "note": "After binding SHGetFolderPathA to the verified title-local Game:\\\\userdata provider, 145/146 absolute IAT operand references in the startup direct-call closure are statically bound. One RaiseException reference remains. RtlUnwind is an imported thunk outside the counted closure. 619 indirect calls remain incompletely resolved; no original-game startup is executed."
      },
      "startup_slice": {
        "artifact_id": 15969624472,
        "artifact_sha256": "be22a87c6573e855b41139721257ba502a3bdd3c745f6dba544d58f5278ba29f",
        "c_sha256": "8b95eb29ee3a81b7ec6aa8aedb703b27a56ebf23be7aedd1796748a34161f005",
        "bytes": 95077,
        "object_sha256": "dd6904fb4d62c927d2c1f198cdd7c91560dbc8fdc1b77400eac8cd59cf2099ee",
        "object_bytes": 40016,
        "todo_count": 0,
        "direct_dispatch_refs": 113,
        "unique_direct_targets": 89,
        "unique_targets_in_catalog": 89,
        "indirect_dispatch_refs": 29,
        "per_instruction_fault_guards": true,
        "host_object_compile": "PASS; ELF64 x86-64 object only",
        "production_included": false,
        "production_gate": "Experimental PCRecomp guest-memory ABI header/runtime is absent; CMake option STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE defaults OFF. Main remains asset probe; bootstrap execution is gated."
      },
      "report_markdown": "docs/STRONGHOLD_HD_STARTUP_DIRECT_CALL_CLOSURE_2026-12-06.md",
      "report_json": "docs/stronghold_hd_startup_direct_call_closure_2026-12-06.json",
      "audit_script": "tools/audit_startup_direct_call_closure.py",
      "inputs": {
        "imports_csv_sha256": "fb775f098d4c7e88e40b573d6b84f348b65591c6f65acb93d832e0e57fa65cfc",
        "import_coverage_json_sha256": "3e85cf8c1d5a96aa5a807bb531d984114b0dd6e326e93c855dda169a99e23941"
      },
      "interpretation": "Direct-call closure remains a lower bound; 619 indirect calls remain to resolve. Across 146 absolute IAT operand references, 107 match the HLE registry and 39 remain unresolved: 34 direct CALL imports plus five additional pointer/thunk references. No original-game entrypoint execution.",
      "unresolved_iat_call_depth": {
        "total_call_sites": 49,
        "unique_imports": 34,
        "unique_caller_functions": 19,
        "depth_semantics": "Minimum direct-CALL path from the four seed functions (BFS); indirect calls are not traversed.",
        "by_module": {
          "mss32.dll": {
            "call_sites": 32,
            "unique_imports": 24,
            "unique_callers": 10,
            "min_depth": 1,
            "max_depth": 4,
            "earliest_direct_child_of_winmain": [
              "AIL_set_redist_directory",
              "AIL_startup",
              "AIL_waveOutOpen",
              "AIL_minimum_sample_buffer_size"
            ],
            "caller": "0x00468F70",
            "parent": "0x00530960"
          },
          "binkw32.dll": {
            "call_sites": 14,
            "unique_imports": 8,
            "unique_callers": 6,
            "min_depth": 1,
            "max_depth": 5,
            "earliest_direct_child_of_winmain": [
              "BinkWait",
              "BinkDoFrame",
              "BinkNextFrame",
              "BinkCopyToBuffer"
            ],
            "callers": [
              "0x004084B0",
              "0x004086B0"
            ],
            "parent": "0x00530960"
          },
          "SHFOLDER.dll": {
            "call_sites": 1,
            "unique_imports": 1,
            "unique_callers": 1,
            "min_depth": 3,
            "max_depth": 3,
            "earliest": {
              "name": "SHGetFolderPathA",
              "caller": "0x00464520",
              "site": "0x0046454F",
              "depth": 3,
              "parent": "0x00464600"
            }
          },
          "KERNEL32.dll": {
            "call_sites": 2,
            "unique_imports": 1,
            "unique_callers": 2,
            "min_depth": 5,
            "max_depth": 9,
            "earliest": [
              {
                "name": "RaiseException",
                "caller": "0x00536FF1",
                "site": "0x00537031",
                "depth": 5,
                "parents": [
                  "0x005331AB",
                  "0x0053323C"
                ]
              },
              {
                "name": "RaiseException",
                "caller": "0x0054C938",
                "site": "0x0054CB5A",
                "depth": 9,
                "parent": "0x0054CC12"
              }
            ]
          }
        }
      },
      "callsite_abi_report": {
        "path": "docs/STRONGHOLD_HD_EARLY_IAT_CALLSITE_ABI_2026-12-06.md",
        "observations": {
          "miles_audio": {
            "caller": "0x00468F70",
            "parent": "0x00530960",
            "depth": 1,
            "imports": [
              "AIL_set_redist_directory@4",
              "AIL_startup@0",
              "AIL_waveOutOpen@16",
              "AIL_minimum_sample_buffer_size@12"
            ],
            "wave_format": {
              "channels": 2,
              "sample_rate_hz": 44100,
              "average_bytes_per_second": 176400,
              "block_align": 4,
              "bits_per_sample": 16
            },
            "redist_directory": "miles",
            "reference_only": {
              "reference": "OpenMiles GPL-3.0 repository used only as behavior reference; no code copied.",
              "note": "AIL_waveOutOpen behavior and buffer-size callsite examined; clean-room XAudio2 implementation still required."
            }
          },
          "bink_video": {
            "callers": [
              "0x004084B0",
              "0x004086B0"
            ],
            "parent": "0x00530960",
            "depth": 1,
            "imports": [
              "BinkWait@4",
              "BinkDoFrame@4",
              "BinkNextFrame@4",
              "BinkCopyToBuffer@28"
            ]
          },
          "com": {
            "coinitialize": {
              "caller": "0x0045D6E0",
              "parent": "0x00530960",
              "depth": 1,
              "args": "NULL"
            },
            "cocreateinstance": {
              "caller": "0x0046A4F0",
              "parent": "0x00479310",
              "depth": 2,
              "clsid_va": "0x00559300",
              "iid_va": "0x005592F0",
              "clsctx": 1
            },
            "directplay": {
              "clsid": "CLSID_DirectPlay",
              "iid": "IID_IDirectPlay4A",
              "vtable_calls": [
                {
                  "offset": "0x98",
                  "slot": 38,
                  "method": "InitializeConnection",
                  "arguments": "connection descriptor, flags=0"
                },
                {
                  "offset": "0x60",
                  "slot": 24,
                  "method": "Open",
                  "arguments": "session descriptor, flags=1 or 2"
                },
                {
                  "offset": "0x10",
                  "slot": 4,
                  "method": "Close"
                },
                {
                  "offset": "0x08",
                  "slot": 2,
                  "method": "Release"
                },
                {
                  "offset": "0x64",
                  "slot": 25,
                  "method": "Receive",
                  "callers": [
                    "0x00478B50"
                  ]
                },
                {
                  "offset": "0xC4",
                  "slot": 49,
                  "method": "SendEx",
                  "callers": [
                    "0x004733E0",
                    "0x00473830"
                  ]
                },
                {
                  "offset": "0xCC",
                  "slot": 51,
                  "method": "CancelMessage",
                  "caller": "0x0046ACC0"
                },
                {
                  "offset": "0x24",
                  "slot": 9,
                  "method": "DestroyPlayer",
                  "caller": "0x0046ACC0"
                }
              ],
              "fallback": "A negative CoCreateInstance HRESULT branches to an epilogue returning 0; caller checks only negative. Later InitializeConnection/Open failures propagate negative HRESULTs.",
              "offline_path": "Plausible static fallback: initialization clears [this+0x27C]; CoCreateInstance failure leaves it null and wrapper returns 0; multiple later network consumers check this field and branch around DirectPlay calls; cleanup checks before release. Not runtime-validated.",
              "service_provider_guid": "5E4205C9-2491-2DB7-2C65-D111A7A80000",
              "service_provider_identity": "unresolved; do not assume standard TCP/IP provider",
              "open_flags": {
                "1": "DPOPEN_JOIN",
                "2": "DPOPEN_CREATE"
              },
              "offline_adapter": {
                "behavior": "DirectPlayCreate returns DPERR_UNAVAILABLE (0x887700FA) and nulls output; CoCreateInstance returns REGDB_E_CLASSNOTREG (0x80040154) and nulls ppv.",
                "scope": "offline-only; no DirectPlay object or multiplayer support",
                "test": "PASS in host HLE ABI and registry tests"
              }
            }
          },
          "shfolder": {
            "caller": "0x00464520",
            "parent": "0x00464600",
            "depth": 3,
            "api": "SHGetFolderPathA"
          },
          "seh": {
            "raise_exception_callers": [
              "0x00536FF1",
              "0x0054C938"
            ],
            "depths": [
              5,
              9
            ],
            "requires": "RaiseException/RtlUnwind semantics"
          },
          "winsock_network": {
            "caller": "0x00475D30",
            "helper": "0x00472B90",
            "imports": {
              "52": "gethostbyname",
              "57": "gethostname",
              "115": "WSAStartup",
              "116": "WSACleanup"
            },
            "startup": {
              "version": "0x0101",
              "wsadata_pointer": "stack output"
            },
            "sequence": [
              "DirectPlayCreate(provider GUID 0x0055933C)",
              "WSAStartup(0x0101,&WSADATA)",
              "gethostname(buffer,0x50)",
              "gethostbyname(hostname)",
              "copy up to eight IPv4 addresses",
              "WSACleanup"
            ],
            "failure_paths": "WSAStartup/gethostname/gethostbyname failures skip remaining lookup; DirectPlayCreate failure is ignored by immediate parent.",
            "interpretation": "network/multiplayer address discovery; offline path plausible but not runtime-validated",
            "offline_adapter": {
              "behavior": "WSAStartup returns WSASYSNOTREADY (10091); gethostname returns SOCKET_ERROR; gethostbyname returns NULL; WSACleanup returns SOCKET_ERROR.",
              "scope": "no socket emulation; designed to trigger observed no-network skip paths",
              "test": "PASS in host HLE ABI and registry tests"
            }
          }
        },
        "status": "Static call-site analysis; offline-only COM/Winsock/DirectPlay HLE adapters are implemented and host-tested. No original-game startup or multiplayer runtime test."
      },
      "additional_unresolved_iat_references": [
        {
          "module": "binkw32.dll",
          "symbol": "_BinkOpenMiles@4",
          "iat_va": "0x00552244",
          "reference_va": "0x0040830C",
          "kind": "function_pointer_load"
        },
        {
          "module": "binkw32.dll",
          "symbol": "_BinkSetVolume@12",
          "iat_va": "0x00552254",
          "reference_va": "0x004083F1",
          "kind": "function_pointer_load"
        },
        {
          "module": "mss32.dll",
          "symbol": "_AIL_allocate_sample_handle@4",
          "iat_va": "0x00552290",
          "reference_va": "0x00469000",
          "kind": "function_pointer_load"
        },
        {
          "module": "mss32.dll",
          "symbol": "_AIL_mem_alloc_lock@4",
          "iat_va": "0x00552298",
          "reference_va": "0x0046909F",
          "kind": "function_pointer_load"
        },
        {
          "module": "mss32.dll",
          "symbol": "_AIL_start_sample@4",
          "iat_va": "0x005522E0",
          "reference_va": "0x00466947",
          "kind": "jmp_import_thunk"
        }
      ],
      "priority": "Miles and Bink are early dependencies reached directly from WinMain. The five remaining pointer/thunk imports are also Miles/Bink. Offline COM/Winsock failure adapters are implemented and host-tested; multiplayer remains unsupported."
    },
    "fast_track_47607631262": {
      "workflow_run_id": 47607631262,
      "workflow_head": "f4b888f461b324742aabfeba8ba3e99e73d0115d",
      "conclusion": "success",
      "gate_a": "PASS: host tests and XEX2 build",
      "gate_g3": "skipped: private 512-record GM1 reference unavailable in runner",
      "gate_b": "skipped: private real MAP/full GM1 spot-check unavailable",
      "xenia_diagnostic": {
        "status": "NONBLACK_FRAME_UNVERIFIED",
        "resolution": "1280x720",
        "nonblack_pixel_ratio": 1,
        "unique_colors": 575,
        "scanner_warning": "19 Xenia-skipped instructions; results through those functions unreliable"
      },
      "xex": {
        "name": "StrongholdHD.xex",
        "bytes": 819200,
        "sha256": "1930f94e5889c17a69d50eb0d24147ac4b455acdf50e19b0c0f6c2d5e8d10a11"
      },
      "distribution_staging": {
        "name": "StrongholdHD-XEX2-FreeBoot.zip",
        "bytes": 356022,
        "sha256": "e6c5745e07b091e0b984c0ab8d04e99c26df676a37ea1b08b97d6c03ab1f404c",
        "scope": "CI staging artifact; no original game data"
      },
      "public_diagnostic_release": {
        "tag": "pre-4129-f4b888f461b324742aabfeba8ba3e99e73d0115d",
        "url": "https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/tag/pre-4129-f4b888f461b324742aabfeba8ba3e99e73d0115d",
        "prerelease": true,
        "asset": "StrongholdHD-DIAG-pre-N.zip"
      },
      "v1_release": "skipped by RELEASE-LOCK",
      "god": "not built; GOD evidence gate pending",
      "playable_game": false
    },
    "early_callsite_data": {
      "workflow_run_id": 47609470433,
      "workflow_head": "6307c9c74c22f6e4b8fc0dd84d0c158387152fe6",
      "status": "PASS",
      "artifact_id": 15970877093,
      "artifact_sha256": "175b88a34a4279088edc8fc7775871b18523101899d1bf28247f3db358da2875",
      "source_executable_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "guids": {
        "CLSID_DirectPlay": "D1EB6D20-8923-11D0-9D97-00A0C90A43CB",
        "IID_IDirectPlay4A": "0AB1C531-4745-11D1-A7A1-0000F803ABFC",
        "DirectPlayCreate_ServiceProvider": "5E4205C9-2491-2DB7-2C65-D111A7A80000"
      },
      "provider_guid_identity": "unresolved; do not assume standard TCP/IP provider",
      "string_data": {
        "AIL_redist_directory": "miles"
      },
      "iat_crosscheck": "PASS: all 12 selected IAT slots map to expected imported symbols",
      "scope": "Static PE data extraction; no COM object or DLL executed."
    },
    "offline_network_hle": {
      "status": "IMPLEMENTED_AND_HOST_TESTED",
      "registry": {
        "named_exports": 146,
        "ordinal_exports": 5,
        "total_non_clock": 151,
        "clock_exports": 9,
        "total_with_clock": 160
      },
      "exports": [
        "ole32!CoInitialize",
        "ole32!CoCreateInstance",
        "WSOCK32 ordinal 52 gethostbyname",
        "WSOCK32 ordinal 57 gethostname",
        "WSOCK32 ordinal 115 WSAStartup",
        "WSOCK32 ordinal 116 WSACleanup",
        "DPLAYX ordinal 1 DirectPlayCreate"
      ],
      "behavior": "Explicit offline-only failures; WSAStartup=10091 (WSASYSNOTREADY), gethostname=-1, gethostbyname=NULL, WSACleanup=-1, DirectPlayCreate=DPERR_UNAVAILABLE (0x887700FA) with null output, CoCreateInstance=REGDB_E_CLASSNOTREG (0x80040154) with null ppv, CoInitialize=S_OK/S_FALSE.",
      "test": {
        "workflow_run_id": 47611233912,
        "commit": "cbfdc7ddecc6ce1713364c74bb8957d909a542b8",
        "command": "bash tools/tests/run_hle_host_tests.sh",
        "result": "PASS: offline COM/Winsock/DirectPlay HLE ABI and registry tests"
      },
      "limitation": "No multiplayer/socket implementation; static caller skip paths are plausible but full original-game runtime not yet active."
    },
    "latest_xex_build": {
      "workflow_run_id": 47619383242,
      "commit": "b98f014c701fae0fbe50bf44a47e29b7a3deb7d1",
      "xex": "StrongholdHD.xex",
      "bytes": 815104,
      "sha256": "87c61b524212d0fccc0c354029157e57c01b18304929ecb2838857cf2223be08",
      "xex2_retail_check": "PASS",
      "title_id": "0x53545250",
      "xex_libraries": 2,
      "sections": 3,
      "build_artifact_id": 15974308592,
      "build_artifact_zip_sha256": "a46ec81a0d2cc407aff9d0b2841aa33ce9c641b9b2eb2a864f1c5aca3ecadce3",
      "distribution_artifact_id": 15974917661,
      "distribution_artifact_zip_bytes": 350809,
      "xenia_artifact_id": 15974877785,
      "xenia_artifact_zip_sha256": "701008078dec0814fdaf8903b7cbf611af0ad718b769ff7a119021fe793a1dd8",
      "xenia": {
        "process_survival_seconds": 15,
        "resolution": "1280x720",
        "nonblack_percent": 100,
        "unique_colors": 2,
        "classification": "NONBLACK_FRAME_UNVERIFIED_DIAGNOSTIC_HUD_ONLY",
        "gameplay_verified": false
      },
      "release_ledger": {
        "closed_gates": 1,
        "total_gates": 11,
        "g1_g9_complete": false,
        "release_authorized": false
      },
      "physical_console_test": false,
      "distribution_status": "CI staging artifact only; diagnostic/non-playable; not a public JTAG game release; original game data not bundled"
    },
    "media_asset_audit": {
      "status": "BLOCKED_MISSING_SOURCE_MEDIA",
      "source_archive": {
        "filename": "Stronghold HD.rar",
        "bytes": 132672590,
        "sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82"
      },
      "extracted_tree": {
        "files": 918,
        "bytes": 247952164,
        "manifest_sha256": "1c2815f3889c8afbb31761fc15565f31a9055e675c4d9dbe2e4d9751f0512cc4",
        "fx_directory_present": false,
        "miles_directory_present": false
      },
      "pe32_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "missing_media": {
        ".wav": {
          "unique_pe32_references": 1787,
          "files_present": 0
        },
        ".raw": {
          "unique_pe32_references": 45,
          "files_present": 0
        },
        ".bik": {
          "unique_pe32_references": 221,
          "files_present": 0
        }
      },
      "supporting_binaries": {
        "Mss32.dll": "2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd",
        "binkw32.dll": "ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48"
      },
      "static_audio_facts": {
        "redist_directory": "miles",
        "waveOutOpen": {
          "sample_rate_hz": 44100,
          "channels": 2,
          "bits_per_sample": 16,
          "pcm": true,
          "nonzero_return_disables_audio_flag": true
        },
        "minimum_sample_buffer_size": {
          "sample_rate_hz": 22050,
          "format_argument": 3,
          "minimum_clamp_bytes": 65536
        },
        "music": {
          "format": ".raw",
          "prefix": "fx/music/",
          "unique_refs": 45,
          "special_track": "german_easter1.raw uses sample type 5 and ADPCM block size 0x200"
        }
      },
      "report": "docs/STRONGHOLD_HD_MEDIA_ASSET_GAP_2026-12-06.md",
      "machine_report": "docs/STRONGHOLD_HD_MEDIA_ASSET_AUDIT_2026-12-06.json",
      "implication": "Full audio/video acceptance blocked until complete legitimate media assets are supplied. No synthetic substitutes. Audio-disabled/no-video fallback is plausible from static branches but not runtime-validated."
    },
    "offline_audio_hle": {
      "status": "IMPLEMENTED_AND_HOST_TESTED_FAIL_CLOSED",
      "source_files": [
        "xbox360/win32_hle.h",
        "xbox360/win32_hle.c",
        "xbox360/win32_hle_registry.c"
      ],
      "exports_bound": 34,
      "behavior": {
        "AIL_waveOutOpen": "returns MMSYSERR_ERROR (1), clears guest output handles; selects the observed audio-disabled flag branch",
        "AIL_set_redist_directory": "accepts the redist path without claiming audio playback",
        "AIL_startup": "initializes no device; no playback backend",
        "sample_stream_file_operations": "return null/failed/zero readiness; do not fabricate audio data"
      },
      "static_callsite": "PE32 caller 0x00468F70; waveOutOpen at 0x00468FD8 uses 44.1 kHz stereo 16-bit PCM; sample buffer minimum is clamped to 64 KiB; music streams are fx/music/*.raw.",
      "tests": {
        "workflow_run_id": 47617440157,
        "commit": "0694ab7051786d858684f12df7cf6daf65d548e2",
        "win32_hle": "PASS",
        "win32_hle_registry": "PASS",
        "warnings": "No compile warnings/errors in Gate-A; -Wall -Wextra -Werror -fanalyzer host suite passed"
      },
      "limitations": [
        "No audio is produced.",
        "No runtime execution of the original PE32 entrypoint.",
        "No XAudio2 integration.",
        "All source archive WAV/RAW/BIK media remain absent."
      ]
    },
    "offline_video_hle": {
      "status": "IMPLEMENTED_AND_HOST_TESTED_FAIL_CLOSED",
      "exports_bound": 11,
      "behavior": {
        "BinkOpen": "always returns NULL in no-video mode; source package has zero BIK files",
        "BinkOpenMiles": "returns NULL because no audio driver is available",
        "BinkSetSoundSystem": "returns failure (zero)",
        "BinkSetVolume": "null-safe no-op; non-null handle faults closed",
        "BinkWait": "returns not-ready for NULL; non-null handle faults closed",
        "BinkDoFrame_BinkPause_BinkCopyToBuffer": "return failure for NULL; non-null handle faults closed",
        "BinkClose_BinkNextFrame": "no-op for NULL; non-null handle faults closed",
        "BinkDDSurfaceType": "returns zero; renderer interaction remains unvalidated"
      },
      "static_evidence": {
        "bink_open_and_set_volume_callers": [
          "0x004083C0"
        ],
        "bink_open_calls": [
          "0x00408411",
          "0x0040842D"
        ],
        "immediate_set_volume_call": "0x0040843A",
        "frame_loop": "0x004084B0",
        "null_handle_guard": "[ESI+0x10] checked before frame operations",
        "close_guard": "0x00408320",
        "renderer_surface_type_calls": [
          "0x0045D4DA",
          "0x0045D595"
        ],
        "audio_driver_failure_branch": "0x00468FF7 -> 0x00469136 skips sample/stream initialization"
      },
      "tests": {
        "registry_test": "all 11 decorated Bink imports resolve",
        "abi_test": "all 11 Bink handlers, NULL open, immediate NULL BinkSetVolume, stdcall cleanup",
        "workflow_run_id": 47619383242,
        "commit": "b98f014c701fae0fbe50bf44a47e29b7a3deb7d1",
        "result": "PASS: Gate-A host test suite and -fanalyzer",
        "limitation": "No video decoder; BinkDDSurfaceType zero-return and actual no-video startup remain unvalidated"
      },
      "limitations": [
        "No Bink decoder or video rendering",
        "No BIK media files in supplied source archive",
        "BinkDDSurfaceType return-zero interaction unverified",
        "Non-null Bink handles intentionally fault closed",
        "No gameplay or physical-console validation"
      ]
    },
    "offline_optional_win32_hle": {
      "status": "IMPLEMENTED_AND_HOST_TESTED_FAIL_CLOSED",
      "exports_bound": 7,
      "handlers": {
        "GetOpenFileNameA": "FALSE/cancel; no dialog and no fabricated selected path",
        "GetSaveFileNameA": "FALSE/cancel; no dialog and no fabricated path",
        "RegOpenKeyExA": "ERROR_FILE_NOT_FOUND; clears output HKEY; matches optional GameSpy Arcade lookup failure branch",
        "RegQueryValueExA": "ERROR_FILE_NOT_FOUND; clears optional type/size outputs",
        "RegCloseKey": "ERROR_INVALID_HANDLE for any unexpected close after failed open",
        "ShellExecuteA": "SE_ERR_FNF; no external process launch",
        "CoUninitialize": "decrements per-thread COM init count maintained by CoInitialize"
      },
      "static_callsite_evidence": {
        "GetOpenFileNameA": [
          "0x0045F94A",
          "0x0045F98A",
          "0x0045FA0A"
        ],
        "GetSaveFileNameA": [
          "0x0045F9CA"
        ],
        "RegOpenKeyExA": "0x0046AF3E; HKCU\\\\Software\\\\GameSpy\\\\GameSpy Arcade",
        "RegQueryValueExA": "0x0046AF6A",
        "RegCloseKey": "0x0046AF77",
        "ShellExecuteA": "0x005311C1",
        "CoUninitialize": "0x004587E7"
      },
      "tests": {
        "registry_test": "all seven optional imports resolve to expected handlers",
        "abi_test": "dialog FALSE, registry failure/output clearing, ShellExecute failure, CoUninitialize count balancing",
        "first_run": 47618899040,
        "first_run_result": "FAILED_TEST_FIXTURE_ONLY",
        "failure_classification": "The test fixture supplied five stack arguments to six-argument RegQueryValueExA; adapter was not the cause.",
        "correction_commit": "ac7ed3d584c2a3e51056a8f19e79b5dd6aacd0ed",
        "successful_validation_run": 47619048745,
        "successful_validation_commit": "ac7ed3d584c2a3e51056a8f19e79b5dd6aacd0ed",
        "latest_regression_run": 47619383242,
        "latest_regression_result": "PASS"
      },
      "limitations": [
        "No real common-dialog UI",
        "No Windows registry or external shell process",
        "No XDK save path",
        "No original WinMain execution"
      ]
    },
    "latest_optional_hle_checkpoint": {
      "date": "2026-12-06",
      "code_status": "implemented; revalidation pending",
      "static_import_coverage": "182/185",
      "first_validation": {
        "workflow_run_id": 47618899040,
        "result": "failed",
        "failure": "RegQueryValueExA test fixture omitted the sixth stdcall argument; line 596 size-output assertion failed"
      },
      "fix": {
        "commit": "ac7ed3d584c2a3e51056a8f19e79b5dd6aacd0ed",
        "change": "corrected six-argument RegQueryValueExA stack fixture; code handler argument indices remain type=args[3], size=args[5]"
      },
      "next_validation": {
        "workflow_run_id": 47619048745,
        "status": "queued"
      }
    },
    "offline_shfolder_hle": {
      "status": "IMPLEMENTED_AND_HOST_TESTED_TITLE_LOCAL_STORAGE",
      "api": "SHFOLDER!SHGetFolderPathA",
      "exports_bound": 1,
      "observed_request": {
        "hwnd": 0,
        "nFolder": "CSIDL_PERSONAL|CSIDL_FLAG_CREATE",
        "value": "0x8005",
        "hToken": 0,
        "dwFlags": 0
      },
      "returned_path": "Game:\\userdata",
      "resulting_game_directory": "Game:\\userdata\\Stronghold\\",
      "storage_policy": "Title-local/per-install. Game: resolves to the current Freeboot title mount; follows HDD or USB where the game is installed. Not an XContent profile container.",
      "behavior": "Check configured path_exists; create through configured XDK directory callback if absent; write guest ANSI path and return S_OK only after directory exists. Return HRESULT_FROM_WIN32 on failure; no drive redirection.",
      "tests": {
        "successful_create": "PASS",
        "existing_directory_reuse": "PASS",
        "output_buffer_and_stdcall": "PASS",
        "access_denied_returns_0x80070005_without_fabricated_success": "PASS",
        "registry_binding": "PASS",
        "workflow_run_id": 47619383242,
        "commit": "b98f014c701fae0fbe50bf44a47e29b7a3deb7d1",
        "result": "PASS: Gate-A host test suite and -fanalyzer"
      },
      "limitations": [
        "No physical Freeboot HDD write/read test",
        "No profile isolation or XContent container",
        "If Game: mount is read-only, save-path initialization fails honestly"
      ]
    },
    "pcrecomp_bss_switch_table_audit": {
      "workflow_run_id": 47618899041,
      "commit": "946499c473bf10aaf89950b19899dcc256c19fbc",
      "status": "PASS",
      "artifact_id": 15974178332,
      "artifact_zip_sha256": "cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894",
      "allocator": {
        "function_va": "0x0043FFF0",
        "callee_va": "0x0045F270",
        "table_count": 4,
        "bytes_per_table": 128,
        "zero_fill": true
      },
      "dispatch_index_proof": {
        "mask": "AND CL,0x1F",
        "domain": [
          0,
          31
        ]
      },
      "tables": [
        {
          "base": "0x0071CC80",
          "entries": 32,
          "unique_targets": 32,
          "dispatch": "0x004402D4"
        },
        {
          "base": "0x007EC140",
          "entries": 32,
          "unique_targets": 32,
          "dispatch": "0x004402DB"
        },
        {
          "base": "0x0071CC00",
          "entries": 32,
          "unique_targets": 32,
          "dispatch": "0x00442B28"
        },
        {
          "base": "0x00641F80",
          "entries": 32,
          "unique_targets": 32,
          "dispatch": "0x00442B39"
        }
      ],
      "alias_seed_count": 128,
      "cfg_alias_root_check": {
        "targets": 128,
        "missing_rows": 0,
        "wrong_entry_kind": 0,
        "missing_entry_blocks": 0,
        "pass": true
      },
      "interpretation": "Bounds and target set are now verified for these four BSS switch tables. This does not resolve all 619 indirect call sites."
    },
    "pcrecomp_direct_call_closure_lift": {
      "workflow_run_id": 47618899056,
      "commit": "946499c473bf10aaf89950b19899dcc256c19fbc",
      "status": "HOST_COVERAGE_COMPILE_PASS_RESEARCH_ONLY",
      "artifact_id": 15975265625,
      "artifact_zip_sha256": "f007f6b129e9662b1faf35e338a0688833ba0123b7271a06c32f5ca662783b97",
      "catalog_functions": 7434,
      "reachable_direct_call_start_rows": 1411,
      "zero_todo_functions": 1394,
      "todo_functions": 17,
      "exception_functions": 0,
      "host_object_compile": "PASS (x86-64 ELF object)",
      "differential_status": "NOT_RUN_FOR_THE_FULL_CLOSURE",
      "production_linked": false,
      "interpretation": "1394 functions translated without RECOMP_TODO and compiled as a research object; 17 functions remain unsupported. This is not Xenon compilation, differential proof or production dispatch."
    }
  },
  "endian": {
    "source_guest": "x86 PE32 little-endian",
    "target_cpu": "Xenon PowerPC big-endian",
    "rule": "Keep x86 guest-memory loads/stores explicitly little-endian in the guest ABI; use target-native big-endian only for Xenon/XDK structures and APIs. Never mix the two access paths."
  },
  "gates": {
    "G1": {
      "status": "partial",
      "run_id": 47077452215,
      "note": "The historical inspection baseline is not full G1 closure. Current exact-source indexed-call byte audit is observational only; index domains/table extents, 509 register-indirect calls and remaining .text coverage are unresolved."
    },
    "G2": {
      "status": "pending"
    },
    "G3": {
      "status": "partial",
      "note": "1,394/1,411 direct-call closure functions are zero-TODO and host-object compiled; 17 unsupported functions remain. Not Xenon build, independent differential, production link or runtime proof.",
      "validation": {
        "run_id": 47612136477,
        "run_status": "cancelled_before_jobs",
        "patch_check": "NOT_RUN",
        "host_compile": "NOT_RUN"
      }
    },
    "G4": {
      "status": "pending"
    },
    "G5": {
      "status": "pending"
    },
    "G5b": {
      "status": "pending",
      "blocking": false
    },
    "G6": {
      "status": "pending",
      "note": "Base private HD/DE/2001 data stage remains hash-verified. Expanded optional add-on: 1,042 payload files / 114,146,017 bytes, ZIP 111,886,085 bytes SHA-256 ca5089c1a4ac9af6eb128396e7b0535a45efe9116a6aff4b118ee3c4792b89dd; ZIP CRC and all payload SHA-256 checks PASS. Includes HD help, DE HTML/PNG/CSS/TTF and 53 Super Castle Attack WAV files. These are not auto-loaded; current XEX has no HTML help/audio/video playback subsystem and still does not execute original game loop. G6 stays pending."
    },
    "G7": {
      "status": "pending"
    },
    "G8": {
      "status": "pending"
    },
    "G9": {
      "status": "pending"
    },
    "G10": {
      "status": "pending"
    }
  },
  "release": {
    "final_release_allowed": false,
    "playable": false,
    "jtag_package": "not_authorized_diagnostic_only",
    "god_package": "blocked",
    "hardware_acceptance": "not_tested",
    "constraints": [
      "Exactly one executable: StrongholdHD.xex",
      "No default.xex or helper XEX",
      "Do not describe diagnostic XEX2 or Xenia process survival as playable",
      "No GOD/STFS without a source-locked real sample and physical mount evidence",
      "Never equate 84 diagnostic XEX imports with the 185 original PE32 Win32 imports.",
      "Do not use the generic PCRecomp translator while it emits FAILED placeholder functions; production lifting must fail closed."
    ],
    "diagnostic_prerelease": {
      "url": "https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/tag/pre-4270-b928b1d5a1fcb31dbe72dd0717777127e9c6b175",
      "tag": "pre-4270-b928b1d5a1fcb31dbe72dd0717777127e9c6b175",
      "run_id": 47614374317,
      "archive": "StrongholdHD-DIAG-pre-N.zip",
      "bytes": 353629,
      "sha256": "1935f99f847e10365ad711709038cbea6bb224beda4f5abf700c4e941b41ecee",
      "status": "published_diagnostic_prerelease_not_jtag_game_release",
      "note": "Contains the diagnostic XEX2 and documentation only. The embedded StrongholdHD.xex is not the original game loop; no original game data or playable campaign is accepted."
    },
    "entrypoint_wired": false,
    "game_loop_executing": false,
    "jtag": "blocked",
    "god": "blocked"
  },
  "blockers": {
    "private_asset_ci": "Full Stronghold HD RAR extracted and locally SHA-256 manifested (918 files), but private source repository/immutable commit/manifest CI mount and STRONGHOLD_ASSET_READ_TOKEN are still absent.",
    "git_history_cleanup": "historical blobs still require controlled filter-repo and force-push",
    "physical_console": "no recorded RGH/JTAG/Aurora/controller/soak acceptance",
    "recompilation": "Direct-call closure host lift: 1,411 reachable functions; 1,394 zero-TODO host-compiled; 17 unsupported x87 arithmetic/transcendental and STI/INSB cases remain; 619 indirect CALL sites are outside this closure. Generated C/object are research-only and not Xenon XDK compiled or production-linked.",
    "jtag_release": "No original-game entrypoint/game-loop execution, playable menu-to-map/gameplay/controller evidence, or physical-console acceptance. Current pre-N ZIP is diagnostic only and is not a JTAG game release.",
    "gate_ledger_reconciliation": "STATE.json summarizes G1-G9 and M_GOD, while gates.status currently contains G1-G10 plus map/GM1 evidence and a different release-lock schema. Treat no cross-ledger closure as implied until the two ledgers are reconciled.",
    "hle_imports": "62/185 original PE imports remain unbound by the current HLE registry. Exact same-archive export-name matches exist for 46 of these in binkw32.dll (11), Mss32.dll (34) and shfolder.dll (1), but no guest DLL module loader/export resolver currently maps or executes them. The 16 without bundled export candidates are WSOCK32 ordinals 52/57/115/116, DPLAYX ordinal 1, KERNEL32 RaiseException/RtlUnwind, COMDLG32 GetSaveFileNameA/GetOpenFileNameA, ADVAPI32 RegQueryValueExA/RegCloseKey/RegOpenKeyExA, SHELL32 ShellExecuteA and OLE32 CoCreateInstance/CoUninitialize/CoInitialize. No empty or generic success stubs.",
    "game_logic": "CMake explicitly excludes the 20 stronghold_hd_lifts.c and 5 resource-lift prototypes; main.c only runs the asset probe. native_gameplay_bridge.c has abstract callback slots but no original engine callback host. The PE32 bootstrap remains dormant and the real entrypoint/game loop is not executed.",
    "guest_dll_loading": "Bounded registry/import binder and synthetic tests are implemented and passed Fast Track run 47595239850. Still does not load DLL files, order dependencies, execute DllMain, implement dynamic LoadLibrary/FreeLibrary, or follow forwarded exports. Bink/Miles import 239 Win32 APIs requiring semantic dependency audit; exact-name matches are not ABI/runtime proof.",
    "fast_track_ci": "Latest verified Fast Track run 47614374317 on b928b1d5a1fcb31dbe72dd0717777127e9c6b175: archive lock, host tests, x87_raw80 regression, XSDK build and XEX2 inspection PASS. Xenia process survives 15 seconds but shows only diagnostic HUD (0/5 core data; missing MLB/TEX/image). Gate-B and private GM1 reference skipped; v1.0 release skipped.",
    "archive_immutability": "44 owner-supplied RAR volumes remain pinned by Git blob SHA-1 in ARHIVE_LOCK.json. No original archive bytes, names, paths, or modes were modified by this repair.",
    "de_visual_assets": "Stronghold DE 720p SHBE pack and hashes are audited, and CampaignMap path is in startup preference. Private SHBE is not staged in public CI/JTAG package; no Xenia or physical-console rendering proof. Siege/victory/portraits/credits await real UI-state and sprite metadata.",
    "pcrecomp_startup_lift": "Startup slice run 47614374328 passed four-function zero-TODO host lift/object compile. Valid JSON report confirms research-only; no production dispatch, entrypoint or execution."
  },
  "ci": {
    "latest_known_failure": {
      "run_id": 47605785127,
      "failed_job": "GATE-A BUILD",
      "root_cause": "Sparse checkout omitted ARHIVE_LOCK.json and synthetic archive-lock test used no disposable lock fixture.",
      "status": "fix_committed_pending_ci"
    },
    "fixes_commits": [
      "9f934bf4445c03e64f456089074706e2e7af3a7b",
      "f1415930cbf76bb9ef6614983bbea33a9ab0a8c9"
    ],
    "verification": "Archive-only XEX packaging passed Fast Track run 47592392718: one embedded executable, no standalone XEX Release asset, XEX2 build/inspection PASS, Xenia smoke and screenshot PASS, ccache 74/74 hits. v1.0 remains skipped.",
    "latest_observed_run": {
      "run_id": 47607766167,
      "workflow": "Stronghold Xbox 360 Fast Track",
      "head": "3b178bf3e785c5c4c61a6c26550e2590d4eed9fa",
      "status": "in_progress",
      "jobs": {
        "archive_lock": "success",
        "smoke_and_aurora_packager": "success",
        "gate_a_host_tests_static_analysis_r101_xsdk_xex2_build": "success",
        "g3_private_gm1": "skipped_private_assets_unavailable",
        "gate_b_real_map_full_gm1": "skipped_private_assets_unavailable",
        "prep_release": "in_progress",
        "xenia_canary": "queued"
      },
      "artifact": {
        "id": 15970455504,
        "name": "StrongholdHD-build-3b178bf3e785c5c4c61a6c26550e2590d4eed9fa",
        "bytes": 365280,
        "sha256": "not_yet_extracted"
      }
    },
    "latest_successful_fast_track": {
      "run_id": 47595239850,
      "run_url": "https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47595239850",
      "commit": "e3e12945c293e4f23e56d7b78f68bb7561e05159",
      "conclusion": "success",
      "evidence": {
        "host_tests": "PASS, including guest_module_registry synthetic tests and game/*.c portable module regression loop",
        "static_analysis": "PASS",
        "xdk_xex2_build": "PASS",
        "xex2_inspection": "PASS; Title ID 0x53545250; 2 import libraries; 3 sections; 84 XEX imports",
        "xex_bytes": 819200,
        "xex_sha256": "2cc304b6b16f624d0f184b9c9352758b7af7e38d66dd13cda512896c9d327a41",
        "cache": "ccache 75/75 hits",
        "xenia": "exact XEX survived 15 seconds at 1280x720; screenshot captured and validated; 19 PPC instructions were skipped by Xenia, so execution results are not a game-playability proof",
        "xenia_screenshot_sha256": "bfe761235baead1d9cdadf7155b449aa540f776394d98160e5eb318c6af5ffbe",
        "distribution_zip_bytes": 356029,
        "distribution_zip_sha256": "2391feb6feaa6da8253227ae81b813e74b98acc92127bb07a690dc0e78da37fb",
        "distribution_package": "StrongholdHD-XEX2-FreeBoot.zip; ZIP integrity PASS; exactly one embedded StrongholdHD.xex; CI artifact/staging only, not a playable JTAG game release"
      },
      "skipped": "G3 private GM1 pixel comparison and GATE-B private real MAP/full GM1 spot-check skipped. Release lock: 1/11 gates closed; v1.0 skipped. Physical console acceptance absent."
    },
    "reuse_game_module_tests": {
      "run_id": 47594970761,
      "commit": "113cf1bfec267c833c60c209da7d90621d26ef06",
      "gate_a": "success",
      "note": "GATE-A host tests passed on the commit that added compilation of every game/*.c source against each game/tests/test_*.c. Xenia/Release-lock jobs were still in progress at last inspection."
    },
    "latest_pc_recomp_run": {
      "run_id": 47607603461,
      "commit": "b5708e3d09cb3d7ba576719ed75886d83f5990e1",
      "status": "in_progress",
      "job": "HD 1.11 exact PE32 → recursive CFG catalog"
    },
    "latest_startup_lift_run": {
      "run_id": 47607573521,
      "head": "9f753b76c124023c50a7fee4394750230e7d4632",
      "status": "success",
      "artifact_id": 15969624472,
      "artifact_name": "StrongholdHD-Startup-Lift-Smoke-9f753b76c124023c50a7fee4394750230e7d4632",
      "artifact_bytes": 77411,
      "checks": [
        "PE entrypoint/pre-CRT/CRT/WinMain four-function lift PASS",
        "zero TODO/missing-symbol fail-closed gate PASS",
        "host object compilation PASS"
      ]
    },
    "latest_pcrecomp_run": {
      "run_id": 47607603461,
      "head": "b5708e3d09cb3d7ba576719ed75886d83f5990e1",
      "status": "success",
      "artifact_id": 15970540485,
      "artifact_name": "StrongholdHD-PE32-CFG-b5708e3d09cb3d7ba576719ed75886d83f5990e1",
      "artifact_bytes": 26210922,
      "checks": [
        "exact HD 1.11 PE32 identity PASS",
        "recursive CFG catalog and extent audit PASS",
        "reviewed integer-only leaf differential PASS"
      ]
    },
    "latest_real_source_validation_push_run": 47617882871,
    "latest_real_source_validation_push_run_status": "in_progress",
    "latest_real_source_validation_push_run_note": "Run 47617882871 on CHANGELOG commit 50c1328ce0f2531f3674158a3c858e8c86e79900: source archive lock PASS; host fixture/packager smoke PASS; Gate-A host tests in progress at last poll; Gate-B and G3 private checks skipped because private CI asset repository variables/mount are not configured. Do not treat skipped CI jobs as local audit failure; local corpus evidence is separately attached.",
    "latest_real_source_validation_push_run_head": "382e4471afecd85b181a8c573a2cbdd2833de393"
  },
  "next_queue": [
    "Decode and CRC-check embedded MAP previews for the owner corpus; record per-map preview hashes and infer/verify the exact pixel format.",
    "Trace the original PE32 section-1002 consumer and prove how global record IDs select GM1 resource/entry and how offsets/parts affect placement.",
    "Build an independent offline renderer from the verified GM1 resources; compare output against the embedded MAP preview before wiring into Xenos.",
    "Continue 509 register-indirect CALL attribution, 10 unresolved indexed-jump bases and the 3.59% .text gap.",
    "Implement remaining x87 raw-80 semantics; keep STI/INSB fail-closed until guest I/O contract is proven.",
    "Integrate guest ABI/SEH/HLE dependencies and only then validate original PE32 entrypoint on Xenon."
  ],
  "updated_at": "2026-12-06",
  "asset_intake": {
    "status": "verified_locally_not_ci_mounted",
    "HD_archive_sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82",
    "HD_manifest_sha256": "7af9eb1b3e535ac808dcd22defadc165e07353a993ad69def30d651d6ebf0ee3",
    "Stronghold2001_archive_sha256": "8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95",
    "Stronghold2001_manifest_sha256": "cbedcb8d132622e705bb39082575a7ac6e5b1b00b44de22dafe3155bdec4af6b",
    "StrongholdDE_archive_sha256": "1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3",
    "StrongholdDE_manifest_sha256": "c70e71cd69dca69206e1783cec7fe8472ab518e542579f6905a1d5c71596b08a",
    "compatibility_report_sha256": "d2a23a25789713088bfcc3817c054abaa93ced7f1deb31964972700816e716c3",
    "map_csv_sha256": "7b048c7339f3772d5a60c51edb86a50f8b907a335a9995c0d667e1379ec4a141",
    "findings": "HD/2001: 54/54 common maps byte-identical; HD/DE: 95/104 common maps identical and 9 differ; HD/2001 GM1: 179/180 identical; HD/2001 TGX: 479/481 identical. DE archive has maps/help assets but no EXE/DLL.",
    "library_runtime_resources": {
      "status": "selected_and_locally_verified",
      "package": "Stronghold_HD_RU_Runtime_Text_V3.zip",
      "package_bytes": 77629,
      "package_sha256": "9700e6979fff146ea3041497360e430b42c74ebd90da0f05484f57058097d5d6",
      "manifest_entries": 9,
      "manifest_check": "PASS",
      "resources": [
        {
          "path": "data/sh.tex",
          "bytes": 201022,
          "sha256": "f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae",
          "verification": "PASS",
          "sections": 249,
          "physical_records": 2874,
          "russian_cyrillic_records": 2804,
          "untranslated_free_text_placeholders": 0
        },
        {
          "path": "data/stronghold.mlb",
          "bytes": 81526,
          "sha256": "704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55",
          "verification": "PASS",
          "physical_records": 384,
          "nonempty_russian_records": 209
        }
      ],
      "rejected_older_candidate": {
        "path": "Library root stronghold.mlb",
        "bytes": 80842,
        "sha256": "daa2951e04dc473d04e17e8f50c5493658c8acd083c70ec291e49bb7312222ed",
        "reason": "Superseded by validated 81,526-byte HD-layout candidate."
      },
      "shlc_warning": "Do not use locale_ru.shlc from the 2026-12-05 candidate package with this HD runtime: it targets a different 3,178-slot source corpus, while selected HD sh.tex has 2,874 indexed records.",
      "runtime_paths": [
        "game:/data/sh.tex",
        "game:/data/stronghold.mlb"
      ],
      "limitation": "Resource-file verification is not proof every game screen is wired to the runtime text reader or that the current XEX distribution includes these files."
    },
    "fresh_extraction": {
      "status": "PASS_libarchive_RAR5_extraction_and_local_SHA256_inventory",
      "extractor": "libarchive 3.7.4",
      "editions": [
        {
          "edition": "HD",
          "archive_bytes": 132672590,
          "archive_sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82",
          "files": 918,
          "extracted_bytes": 247952164,
          "private_manifest_sha256": "2cbb66d7cd9f507813aba931b7f37476b39b7d220eb0e89c8a60f58ce6374845"
        },
        {
          "edition": "2001",
          "archive_bytes": 91185404,
          "archive_sha256": "8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95",
          "files": 859,
          "extracted_bytes": 171999740,
          "private_manifest_sha256": "7fb03d39eb9edf351cf61cd307eabe8e29cf823f8d31a1603945f10c31e82dda"
        },
        {
          "edition": "DE",
          "archive_bytes": 166014178,
          "archive_sha256": "1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3",
          "files": 794,
          "extracted_bytes": 223897650,
          "private_manifest_sha256": "47f4ebf234d032ac35a0e1780fd0887af05b6f1037bbfeeb2c8517a216cd2367"
        },
        {
          "edition": "Streaming Assets",
          "archive_bytes": 8254261,
          "archive_sha256": "35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4",
          "files": 368,
          "extracted_bytes": 9106084,
          "private_manifest_sha256": "9f683e22113866258ad8c241737a16b504374a348a7a26d9d8acce46d1f8e3ec"
        }
      ],
      "comparisons": {
        "original_2001_to_hd": {
          "maps": {
            "original": 63,
            "hd": 179,
            "same_path_identical": 54,
            "renamed_identical_by_sha256": 9,
            "original_payloads_found_in_hd": "63/63"
          },
          "gm1": {
            "original": 180,
            "hd": 180,
            "same_path_identical": 179,
            "changed_same_path": 1
          },
          "tgx_gfx": {
            "original": 482,
            "hd": 513,
            "same_path_shared": 481,
            "identical": 479,
            "changed": 2
          },
          "tgx_gfx8": {
            "original": 21,
            "hd": 21,
            "identical": 21
          }
        },
        "hd_to_de_maps": {
          "hd": 179,
          "de": 173,
          "same_filename": 104,
          "identical": 95,
          "different": 9,
          "hd_only": 75,
          "de_only": 69
        }
      },
      "hd_executable": {
        "path": "Stronghold HD/Stronghold.exe",
        "bytes": 2787616,
        "sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
        "matches_pinned_source": true
      },
      "private_manifest_policy": "Per-file manifests are stored only in the private working directory; no proprietary payload or derived imagery was committed to public Git.",
      "ci_mount": "not_mounted"
    },
    "map_corpus_probe": {
      "status": "LOCAL_PASS_NOT_CI_ASSET_MOUNT",
      "probe_source_commit": "10a9bf8a3b68cdc95330eaaccfc586c991b7ded6",
      "workflow_run_id": 47593369286,
      "artifact_id": 15964060903,
      "binary_sha256": "3d832e7db638d9eb83f659d0032dd2d8845b68ad9eb039a4e5bbcbb69a32bef1",
      "total_maps": 415,
      "editions": {
        "2001": {
          "maps": 63,
          "passed": 63,
          "failed": 0
        },
        "HD": {
          "maps": 179,
          "passed": 179,
          "failed": 0
        },
        "DE": {
          "maps": 173,
          "passed": 173,
          "failed": 0
        }
      },
      "sections": {
        "1001": {
          "present": 415,
          "decode_ok": 415,
          "crc_ok": 415,
          "compression_type_1": 415,
          "uncompressed_bytes": 160800
        },
        "1002": {
          "present": 415,
          "decode_ok": 415,
          "crc_ok": 415,
          "compression_type_1": 415,
          "uncompressed_bytes": 160800
        },
        "1003": {
          "present": 415,
          "decode_ok": 415,
          "crc_ok": 415,
          "compression_type_1": 415,
          "uncompressed_bytes": 321600
        },
        "1036": {
          "present": 415,
          "decode_ok": 415,
          "crc_ok": 415,
          "compression_type_1": 415,
          "uncompressed_bytes": 160800
        },
        "1037": {
          "present": 415,
          "decode_ok": 415,
          "crc_ok": 415,
          "compression_type_1": 415,
          "uncompressed_bytes": 80400
        }
      },
      "map_file_bytes": {
        "min": 401691,
        "max": 1288061,
        "mean": 658893.8
      },
      "section_count_range": {
        "min": 78,
        "max": 96
      },
      "summary_file": "STRONGHOLD_MAP_CORPUS_PROBE_REPORT.md",
      "summary_sha256": "d3371686be5c8086f180eacd289f48f5eaf9d3c412ea69190465dfd62a3e3b50",
      "summary_json_sha256": "583ca1f7f0b540989553ed2086be2bee534903f928ab3988a0efa128b911624e",
      "local_only": true,
      "gate_G2_closed": false,
      "limitation": "The probe binary was built by GitHub Actions but proprietary MAP files were tested locally only. Editor screenshots, held-out evidence and per-map provenance/verdicts remain outstanding."
    },
    "integrated_stage": {
      "status": "PRIVATE_INTEGRATED_DATA_STAGE_PASS",
      "package": "StrongholdHD_Xbox360_Integrated_Stage.zip",
      "package_bytes": 220507727,
      "package_sha256": "d7fe263f80531a101c3b5d45dea59d993d3f177e71cb3ac87378643e6077426a",
      "xex_bytes": 831488,
      "xex_sha256": "3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1",
      "payload_files": 1016,
      "payload_bytes": 327324799,
      "payload_sha256_manifest": "PASS_all_files",
      "shbe_files": 6,
      "shbe_validation": "PASS_native_SHBE_v1_RGBA8_header_dimensions_payload_length_CRC32",
      "executable_inventory": [
        "StrongholdHD.xex"
      ],
      "public_repository_assets": "NONE",
      "runtime_acceptance": "NOT_CLAIMED"
    },
    "expanded_content_addon": {
      "status": "OPTIONAL_CONTENT_ADDON_VERIFIED",
      "package": "StrongholdHD_Optional_Content_Addon.zip",
      "package_bytes": 111886085,
      "package_sha256": "ca5089c1a4ac9af6eb128396e7b0535a45efe9116a6aff4b118ee3c4792b89dd",
      "payload_files": 1042,
      "payload_bytes": 114146017,
      "zip_entries": 1045,
      "zip_crc": "PASS",
      "per_file_sha256": "PASS_all_1042_payload_files",
      "content": {
        "hd_streaming_help_files": 368,
        "de_help_visual_files": 621,
        "stronghold2001_super_castle_attack_wav_files": 53
      },
      "runtime_status": "OPTIONAL_SOURCE_CONTENT_ONLY_NOT_AUTOLOADED",
      "excluded_video": "21 GitHub HD VIDEO volumes / 509536128 bytes; 174 VP8/WebM sources from prior audit; no native playback subsystem"
    },
    "github_source_archives": {
      "hd_volumes": 23,
      "hd_bytes": 561339346,
      "hd_video_volumes": 21,
      "hd_video_bytes": 509536128,
      "total_volumes": 44,
      "release_excluded": true
    },
    "real_source_validation_2026_12_06": {
      "status": "LOCAL_PRIVATE_SOURCE_VALIDATION_PASS",
      "archives": [
        {
          "file": "Stronghold HD.rar",
          "bytes": 132672590,
          "sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82",
          "extracted_files": 918,
          "extracted_bytes": 247952164,
          "gm1": 180,
          "map": 179,
          "tgx": 534
        },
        {
          "file": "Stronghold DE.rar",
          "bytes": 166014178,
          "sha256": "1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3",
          "extracted_files": 794,
          "extracted_bytes": 223897650,
          "map": 173
        },
        {
          "file": "Stronghold 2001.rar",
          "bytes": 91185404,
          "sha256": "8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95",
          "extracted_files": 859,
          "extracted_bytes": 171999740,
          "gm1": 199,
          "map": 63,
          "tgx": 503
        }
      ],
      "extraction": "Fresh libarchive RAR5 extraction; zero extraction errors; all original archive hashes match pinned values.",
      "private_inventory_report": {
        "file": "stronghold_private_source_audit.json",
        "sha256": "486c47aad6f063fd5a2894753424412e3b28a7d68d41c1eb8dbfd8f774f90b5b"
      },
      "map_corpus_probe": {
        "source_artifact_id": 15964060903,
        "binary_sha256": "3d832e7db638d9eb83f659d0032dd2d8845b68ad9eb039a4e5bbcbb69a32bef1",
        "report_file": "stronghold_real_map_corpus_probe.json",
        "report_sha256": "b43060e70e2a62769b3d478e882092ad8d7c29160e3497834c0edbfefb97f21a",
        "total_maps": 415,
        "passed": 415,
        "failed": 0,
        "editions": {
          "HD": {
            "maps": 179,
            "passed": 179
          },
          "DE": {
            "maps": 173,
            "passed": 173
          },
          "Stronghold2001": {
            "maps": 63,
            "passed": 63
          }
        },
        "sections": [
          1001,
          1002,
          1003,
          1036,
          1037
        ],
        "section_decodes": 2075,
        "crc_pass": 2075,
        "crc_fail": 0,
        "status": "PASS_LOCAL_REAL_SOURCE_MAP_CORPUS",
        "limitation": "Local evidence only; private sources are not mounted in GitHub Actions. MAP runtime integration and graphics not accepted."
      },
      "gm1_tile_land8": {
        "source": "Stronghold HD/gm/tile_land8.gm1",
        "bytes": 366384,
        "sha256": "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7",
        "type": 3,
        "records": 512,
        "valid_records": 512,
        "invalid_records": 0,
        "diamond_payload_bytes_each": 512,
        "diamond_payloads_valid": 512,
        "output_rgba_bytes": 983040,
        "output_rgba_sha256": "2aee8c5cbea3c6efaa18f790089fb24d6b898eaba28fd71e6b30453428707aee",
        "check_report": "stronghold_gm1_tile_land8_check.json",
        "check_report_sha256": "c9ddfa4c4bc5d932d1e4013c4eb26cf34c1e1fa602c4bfcac3a90ef4e7d8f484",
        "atlas_png": "stronghold_tile_land8_atlas.png",
        "atlas_png_sha256": "de93337eb1317651b44e9a5f2122351de56ed32c13ca4d77fdc5632f60402fff",
        "status": "PASS_SOURCE_RECORD_AND_BASE_DIAMOND_DECODE",
        "limitation": "Not the independent pinned-MIT pixel oracle comparison; does not close G3."
      },
      "representative_map": {
        "path": "HD/maps/mission0.map",
        "bytes": 713666,
        "sha256": "ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4",
        "sections": 78,
        "hd_de_2001_byte_identical": true
      }
    },
    "map_gm1_crosswalk_audit_2026_12_06": {
      "status": "CODE_AND_AGGREGATE_AUDIT_ONLY_RAW_VALUE_CROSSWALK_NOT_INDEPENDENTLY_VERIFIED",
      "source_file": "xbox360/map_gm1_crosswalk.c",
      "map_probe": "tools/research/map_corpus_probe.c",
      "mission0_hd_section_1002": {
        "element_width": 2,
        "element_count": 80400,
        "min": 0,
        "max": 6421,
        "zero_count": 30498,
        "distinct_count": 553,
        "decoded_bytes": 160800,
        "crc": "PASS"
      },
      "resource_ranges": [
        "LAND8 0-511",
        "CHEVRONS 512-1023",
        "SEA8 1024-2083",
        "CLIFFS 5717-5765",
        "LAND3 5838-6152",
        "GOODS 6215-7246"
      ],
      "evidence_limit": "Current probe reports aggregate statistics only; raw section-1002 values and per-value GM1 resource/local-record resolution were not emitted in this checkpoint.",
      "next": "Add raw bounded section-1002 extraction; compare all nonzero IDs to registry and real GM1 tables; add private fixture tests.",
      "raw_export_utility": {
        "status": "COMMITTED_NOT_YET_BUILT_OR_EXECUTED",
        "commit": "f9a8c4aa620aaf3101d1d71b6964e31243dd44c6",
        "cli": "map_corpus_probe <map-file> --dump-section-1002 <output-file>",
        "guard": "section 1002 only; exact 160800-byte output; production decoder and CRC required",
        "output": "raw little-endian 16-bit section bytes",
        "validation": "pending compile and execution on private owner MAP corpus"
      }
    },
    "local_gate_b_gm1_recheck_2026_12_06": {
      "status": "LOCAL_REAL_SOURCE_RECHECK_PASS_LIMITED_SCOPE",
      "map_corpus": {
        "total": 415,
        "passed": 415,
        "failed": 0,
        "by_variant": {
          "hd": "179/179",
          "de": "173/173",
          "stronghold_2001": "63/63"
        },
        "required_section_decodes": 2075,
        "required_section_crc_pass": 2075,
        "crc_fail": 0
      },
      "gm1_structure": {
        "file": "Stronghold HD/gm/tile_land8.gm1",
        "sha256": "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7",
        "entry_count": 512,
        "offsets_read_independently": 512,
        "base_diamond_ranges_in_bounds": 512,
        "unique_offsets": 368,
        "scope": "structure/bounds only; no pixel-level oracle"
      },
      "report": {
        "path": "/mnt/data/stronghold_gate_b_gm1_recheck.json",
        "bytes": 2423,
        "sha256": "7de482ccacb568498d60d0a950fe8c0cdbfab2d2fc38707ed58015f9b0b2cd96"
      },
      "ci_gate_b": "SKIPPED_PRIVATE_SOURCE_MOUNT_UNAVAILABLE",
      "g3_pixel_oracle": "OPEN_NOT_RUN",
      "semantic_map_1002_crosswalk": "OPEN_NOT_PROVEN",
      "runtime_g6_g7": "OPEN"
    },
    "gm1_independent_python_crosscheck_2026_12_06": {
      "status": "PASS_LIMITED_INDEPENDENT_PARSER_CROSSCHECK",
      "input": "Stronghold HD/gm/tile_land8.gm1",
      "input_bytes": 366384,
      "input_sha256": "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7",
      "records": 512,
      "decoded_records": 512,
      "pixels": 245760,
      "rgba_bytes": 983040,
      "rgba_sha256": "2aee8c5cbea3c6efaa18f790089fb24d6b898eaba28fd71e6b30453428707aee",
      "report": "stronghold_gm1_independent_python_check.json",
      "report_sha256": "aa2174dbe4aff94076c40932d7cc9027781598d5bab8171f948c14c2570f9b6b",
      "audit_note": "A follow-up independent recount confirmed 512 unique entry offsets AND 512 unique 512-byte diamond payloads. The earlier 368-unique-offset figure in a prior checkpoint was erroneous; do not reuse it.",
      "scope": "Independent table parsing and RGB555 diamond decoding only; not MIT oracle comparison; G3 remains open."
    }
  },
  "milestones": {
    "M-GOD": {
      "status": "pending",
      "note": "Awaiting a real source-locked GOD sample and physical NXE/Aurora mount-and-launch evidence."
    }
  },
  "library_retrieval": {
    "status": "retrieved_and_sha256_verified_in_current_session",
    "workspace_paths": {
      "hd": "/mnt/data/stronghold-private/Stronghold HD.rar",
      "stronghold_2001": "/mnt/data/stronghold-library/Stronghold 2001.rar",
      "definitive_edition": "/mnt/data/stronghold-library/Stronghold DE.rar",
      "streaming_assets": "/mnt/data/stronghold-library/Streaming Assets.rar",
      "extracted_hd_executable": "/mnt/data/stronghold-private/Stronghold.exe"
    },
    "verified_files": [
      {
        "file": "Stronghold HD.rar",
        "bytes": 132672590,
        "sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82"
      },
      {
        "file": "Stronghold 2001.rar",
        "bytes": 91185404,
        "sha256": "8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95"
      },
      {
        "file": "Stronghold DE.rar",
        "bytes": 166014178,
        "sha256": "1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3"
      },
      {
        "file": "Streaming Assets.rar",
        "bytes": 8254261,
        "sha256": "35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4"
      },
      {
        "file": "Stronghold.exe",
        "bytes": 2787616,
        "sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
      },
      {
        "file": "binkw32.dll",
        "bytes": 310835,
        "sha256": "ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48"
      },
      {
        "file": "Mss32.dll",
        "bytes": 348160,
        "sha256": "2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd"
      },
      {
        "file": "shfolder.dll",
        "bytes": 22800,
        "sha256": "fd3f175e7d31a16e116616ab29c1b672ae4ed08d397fac014d1279b969af3b68"
      },
      {
        "file": "unicows.dll",
        "bytes": 258352,
        "sha256": "f06f36fa03a5db4980c9d1120ada1d9e558515be73eff5b7cd34c48c0d9afd35"
      }
    ],
    "duplicate_input": {
      "file": "Stronghold HD_2.rar",
      "bytes": 132672590,
      "sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82",
      "note": "Byte-identical duplicate of Stronghold HD.rar; excluded from processing."
    },
    "examined_package": {
      "file": "Stronghold360-build-REV93.zip",
      "bytes": 2318873,
      "status": "historical_diagnostic_only_rejected_as_release_input",
      "note": "Contains multiple XEX files including default.xex and legacy/diagnostic targets; must not be copied into a JTAG/GOD release."
    },
    "ci_access": "not_mounted",
    "note": "Raw archive and executable hashes were recalculated in this session. Existing audit records complete extracted-file manifests and source comparisons; no fresh full RAR extraction was performed in this session. ChatGPT Library access does not make assets available to GitHub Actions.",
    "selected_packages": {
      "Stronghold_HD_RU_Runtime_Text_V3.zip": "verified; exact sh.tex and HD-layout stronghold.mlb selected",
      "Stronghold_Gamepad_Control_Core_v5_ActionCommit.zip": "host Release/ASan/UBSan tests all 7/7 PASS; integration pending",
      "Stronghold_Native_Integration_V1.zip": "source package reviewed; not yet integrated"
    },
    "bundled_dll_audit": {
      "status": "EXTRACTED_AND_SHA256_VERIFIED_LOCALLY",
      "archive": "Stronghold HD.rar",
      "executable_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "exact_export_matches": 46,
      "static_only": true,
      "runtime_load_tested": false
    }
  },
  "gamepad_candidate": {
    "package": "Stronghold_Gamepad_Control_Core_v5_ActionCommit.zip",
    "bytes": 49153,
    "sha256": "12a82acd3b27e1d7ca7028bc6a54a425b42a640a1627df782b4f08120617cbae",
    "status": "host_tested_not_integrated",
    "verification": {
      "release_ctest": "7/7 PASS",
      "asan_ctest": "7/7 PASS",
      "ubsan_ctest": "7/7 PASS"
    },
    "scope": "Platform-neutral C++11 core; deterministic replay, deadzones, input buffering, menus, focus, build/order preview and fail-closed native commit adapters.",
    "integration_blockers": [
      "Production XDK polling callback and Stronghold native action callbacks are not bound.",
      "The V5 control routing differs from the current user-approved mandate mapping (notably Y enters squad, D-pad/RT build routing); do not merge unchanged."
    ],
    "next": "Adapt the tested router to the approved Xbox mapping and bind only source-verified Stronghold callbacks."
  },
  "visual_assets": {
    "status": "DE_source_audited_and_five_720p_SHBE_assets_baked_locally; campaign_backdrop_path_added_to_primary_startup_search; runtime_artifact_not_publicly_staged",
    "source_archive": "Stronghold DE.rar",
    "source_archive_bytes": 166014178,
    "source_archive_sha256": "1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3",
    "extracted_file_count": 794,
    "extracted_bytes": 223897650,
    "source_manifest_sha256": "c70e71cd69dca69206e1783cec7fe8472ab518e542579f6905a1d5c71596b08a",
    "runtime_resolution": "1280x720 RGBA8 SHBE v1; 3,686,424 bytes each; FFmpeg 7.1.5; aspect-preserving Lanczos",
    "startup_preferred_asset": "game:/data/bake/de-campaign-map-720p.shbe",
    "fallback": "Original Stronghold 1 startup SHBE search order retained when DE file is absent.",
    "ready_assets": [
      {
        "source": "Images/CampaignMap.png",
        "path": "data/bake/de-campaign-map-720p.shbe",
        "sha256": "fe8ddfe8e982eb0d470972766497296f120f5c7bb4774c19ac133650f2a09c3d"
      },
      {
        "source": "Images/SiegeTrailMap.png",
        "path": "data/bake/de-siege-trail-map-720p.shbe",
        "sha256": "85a298f13c4a3aa3d5f17a4b7f0948e0c98b364a986bb0a6d1bc3ca3bbff470b"
      },
      {
        "source": "Images/SiegeTrailMap2.png",
        "path": "data/bake/de-siege-trail-map-2-720p.shbe",
        "sha256": "97bf0a348ed4c39e5d27e4ded64839f55c238c5fafd47debbbed937c8c753e89"
      },
      {
        "source": "Images/victory_banquet.png",
        "path": "data/bake/de-victory-banquet-720p.shbe",
        "sha256": "424b7ac0e2b15c66b876ac169e5698f97d3af3ec2220576b9fd1369b685530e4"
      },
      {
        "source": "Images/victory_military_small.png",
        "path": "data/bake/de-victory-military-720p.shbe",
        "sha256": "7bde5694b1eb09db3f68e356a254713fb219e7bae5149842982828902d88bd99"
      }
    ],
    "pack_zip": "StrongholdDE_Xbox360_VisualPack.zip",
    "pack_zip_bytes": 48559529,
    "pack_zip_sha256": "55f222732b9ea0504660c5d127f91e1e37ed4f5cea92d9d9e2d2118d23061515",
    "source_archive_immutable": true,
    "limitations": [
      "Only the campaign backdrop has been added to the primary startup search order; visual appearance on Xenia/console is not yet verified.",
      "Siege and victory SHBE assets are staged for future screen-state integration, not currently loaded by the primary target.",
      "DE credits sprite sheets lack verified sprite/frame metadata and remain reference-only.",
      "DE MAPs are not mixed into original HD campaign progression.",
      "Public CI/release package intentionally excludes proprietary DE artwork; local private staging is required."
    ],
    "next": "Stage data/bake/de-campaign-map-720p.shbe into the private JTAG data tree, then capture Xenia screenshot and verify Xenos texture budget; wire siege/victory backgrounds only after corresponding original UI states are recovered."
  },
  "session_checkpoint": {
    "date": "2026-12-06",
    "mandate": "MANDATE vFINAL-MAX",
    "source_archives_retrieved": true,
    "source_archive_hashes_verified": true,
    "real_map_corpus_probe": {
      "total": 415,
      "passed": 415,
      "failed": 0,
      "section_decodes": 2075,
      "crc_pass": 2075,
      "crc_fail": 0,
      "section1002_raw_dumps": 415,
      "section1002_crc_pass": 415,
      "section1002_bytes_per_map": 160800,
      "section1002_total_bytes": 66732000,
      "probe_binary_sha256": "cd681f958dfe26be555942c0fc00e62e4daf38d10f775c0e964d9bd6f9e841be"
    },
    "gm1_tile_land8": {
      "records": 512,
      "valid": 512,
      "decoded_rgba_sha256": "2aee8c5cbea3c6efaa18f790089fb24d6b898eaba28fd71e6b30453428707aee"
    },
    "xenia_visual_status": "UNCHANGED_DIAGNOSTIC_HUD_ONLY; no fresh Xenia runtime with game data mounted.",
    "gates_closed_this_session": [
      "LOCAL_REAL_SOURCE_MAP_CORPUS_AUDIT",
      "LOCAL_GM1_TILE_LAND8_BASE_DECODE",
      "SECTION1002_GLOBAL_TO_GM1_CROSSWALK",
      "G1_RUNTIME_BSS_SWITCH_TABLES"
    ],
    "release_decision": "BLOCKED; no playable release; runtime loading, original map rendering and physical-console gameplay remain unverified.",
    "next": "Decode and CRC-check embedded MAP previews with the new host probe, determine the preview pixel format, trace the retail section-1002 consumer, build an offline renderer from actual GM1 records and compare against the original preview. Only then wire proven layers into the persistent GM1 scene and Xenos renderer. Continue G1 indirect-call and .text recovery in parallel.",
    "section1002_crosswalk": {
      "status": "LOCAL_PASS",
      "distinct_nonzero_global_ids": 999,
      "mapped": 999,
      "unmapped": 0,
      "zero_id_valid": true,
      "actual_gm1_editions": [
        "HD",
        "2001"
      ],
      "report_sha256": "d50290a3298547d96a71082ee4fb7c45649c85f4f92c103a87e146029e854825"
    },
    "bss_switch_tables": {
      "status": "CI_PASS",
      "workflow_run_id": 47618899041,
      "artifact_id": 15974178332,
      "alias_roots": 128,
      "index_domain": "0..31",
      "tables": 4
    }
  },
  "session": {
    "date": "2026-12-06",
    "inspected_main_head": "aef3830d3b0665d7ce645ba2d42fd3a3bbefb03a",
    "latest_fast_track": {
      "run_id": 47607766167,
      "status": "in_progress",
      "head": "3b178bf3e785c5c4c61a6c26550e2590d4eed9fa",
      "gate_a": "success",
      "prep_release": "in_progress",
      "xenia": "queued"
    },
    "latest_pcrecomp": {
      "run_id": 47607603461,
      "status": "success",
      "head": "b5708e3d09cb3d7ba576719ed75886d83f5990e1",
      "integer_leaf_differential": "pass"
    },
    "latest_startup_lift": {
      "run_id": 47607573521,
      "status": "success",
      "head": "9f753b76c124023c50a7fee4394750230e7d4632",
      "host_object_compile": "pass"
    },
    "release": {
      "playable": false,
      "entrypoint_wired": false,
      "game_loop_executing": false,
      "jtag": "blocked",
      "god": "blocked",
      "physical_console": "not_tested"
    },
    "register_indirect_audit": {
      "status": "static_cfg_reaching_definition_partial",
      "report_sha256": "b821062a40b371b35bc35e4934fb3587f6e0372fed856668b071bb8858c14f09",
      "unique_sites": 509,
      "must_def": 360,
      "partial_path": 138,
      "multiple_definitions": 4,
      "candidate_table_bases": 7,
      "next": "Validate table contents from exact PE bytes."
    },
    "fast_track_latest_observed": {
      "run_id": 47610407104,
      "head": "ccec4e49253b40622ff42ec8dc7eb57998fac56f",
      "status": "cancelled",
      "jobs": 0,
      "note": "No jobs were created; no build or smoke evidence was produced."
    },
    "fast_track": {
      "run_id": 47610811441,
      "head": "447b9439a8c641fe33cf805579d6f6cddfefea89",
      "status": "success",
      "gate_a": "success",
      "xenia": "success",
      "prep_release": "success",
      "release_lock": "success",
      "v1_release": "skipped"
    }
  },
  "recon_latest": {
    "source_archive_sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82",
    "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
    "source_exe_bytes": 2787616,
    "sections": {
      "count": 4,
      "all_mapped": true,
      "names": [
        ".text",
        ".rdata",
        ".data",
        ".rsrc"
      ]
    },
    "imports": {
      "dll_descriptors": 14,
      "total": 185,
      "named": 180,
      "ordinal": 5,
      "identified": 185,
      "legacy_xex_import_count": 84
    },
    "base_relocations": {
      "present": false,
      "coff_relocs_stripped": true,
      "required_image_base": "0x00400000"
    },
    "pcrecomp": {
      "run_id": 47613972839,
      "source_head": "7f1310b80af13ea3baa172998bc30c7b3d8cc79a",
      "artifact_id": 15972797172,
      "artifact_sha256": "0987391d0ff794f5585e319c9c5236686b826238446694cd710c5eedfc8705fd",
      "revision": "904ac3129d0c9d05efbeec19a1dce6abbe7f5d26",
      "catalog_rows": 7434,
      "start_rows": 4168,
      "alias_rows": 3266,
      "instruction_records": 2059552,
      "recovered_code_bytes": 1330779,
      "code_bytes": 1380352,
      "coverage_pct": 96.41,
      "start_extent_audit": "PASS"
    },
    "markers": {
      "rows": 7434,
      "all_catalog_rows_marked": true
    },
    "control_flow": {
      "indirect_calls": 1095,
      "indirect_call_categories": {
        "absolute_memory_iat_candidate": 568,
        "register_indirect": 509,
        "base_plus_offset_vtable_or_struct_candidate": 11,
        "other_memory_indirect": 7
      },
      "indirect_jumps": 543,
      "indexed_switch_dispatch_sites": 499,
      "unique_switch_table_bases": 481,
      "table_bases_with_scanned_absolute_code_targets": 471,
      "table_bases_unverified": 10,
      "vtable_struct_call_candidates": 11,
      "register_indirect_calls_unresolved": 509
    },
    "numeric_nodes": {
      "x87": 809,
      "sse_sse2_candidates": 361
    },
    "overall_gate": "PARTIAL_NOT_CLOSED",
    "local_bundle": {
      "filename": "StrongholdHD_PE32_RECON_GATEA_2026-12-06.zip",
      "bytes": 3306062,
      "sha256": "1b79eafb992ca653de4e7f37a64755cb81871447be734901050a76abb3aa40f7",
      "not_committed_to_public_repo": true
    },
    "indirect_call_provenance_audit": {
      "date": "2026-12-06",
      "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "catalog_run_id": 47607603461,
      "catalog_artifact_id": 15970540485,
      "catalog_artifact_zip_sha256": "9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd",
      "functions_json_sha256": "f22ef55f1ddf18ea89ae1af27a86e0c74f7a2827b4886e71b07743e1f92d5afa",
      "unique_register_indirect_call_sites": 509,
      "bounded_local_scan": {
        "nearest_definition": 257,
        "no_local_definition": 252
      },
      "cfg_reaching_definitions": {
        "unique_must_def": 360,
        "partial_path": 138,
        "multiple_definitions": 4,
        "no_reaching_definition": 3,
        "no_owner_function": 2,
        "call_absent_from_owner_cfg": 2
      },
      "must_def_provenance": {
        "absolute_memory": 174,
        "base_offset_memory": 145,
        "indexed_memory": 16,
        "register_copy": 2,
        "prior_call_eax": 23
      },
      "indexed_function_table_candidate_sites": 16,
      "indexed_function_table_candidate_bases": 7,
      "report": "docs/STRONGHOLD_HD_REGISTER_INDIRECT_CALL_PROVENANCE_2026-12-06.md",
      "report_sha256": "b821062a40b371b35bc35e4934fb3587f6e0372fed856668b071bb8858c14f09",
      "status": "STATIC_CFG_REACHING_DEFINITION_PARTIAL_NOT_TARGET_RESOLUTION",
      "limitations": [
        "Catalog CFG only; no exact PE memory values/table extents/entries read.",
        "Base+offset sources are candidates, not proven vtables.",
        "138 sites have incomplete/cyclic predecessor coverage; 4 have multiple definitions.",
        "Ten indexed jump-table bases and 3.59% .text byte gap remain."
      ]
    }
  },
  "mandate_vfinal_max": {
    "version": "MANDATE vFINAL-MAX",
    "updated_at": "2026-12-06",
    "source_code_head_audited": "7f1310b80af13ea3baa172998bc30c7b3d8cc79a",
    "gates": {
      "G1": {
        "status": "partial",
        "note": "G1 remains PARTIAL: exact PE/import metadata, six embedded text switch tables and four runtime-initialized BSS switch tables are closed. Still open: 509 register-indirect CALL targets, 10 unresolved indexed jump-table bases, and 3.59% .text byte coverage gap.",
        "subgates": {
          "G1-PE-METADATA-IMPORTS": {
            "status": "closed",
            "evidence": "Exact source PE SHA verified; 4/4 sections mapped; 14 descriptors; 185/185 import identities resolved (180 by name + 5 ordinals); relocation directory absent and image base constraint recorded.",
            "artifact_sha256": "1b79eafb992ca653de4e7f37a64755cb81871447be734901050a76abb3aa40f7"
          },
          "G1-INDEXED-CALL-PE-BYTE-AUDIT-256": {
            "status": "ci_pass_observations_reviewed",
            "workflow_run_id": 47613972839,
            "source_commit": "7f1310b80af13ea3baa172998bc30c7b3d8cc79a",
            "artifact_id": 15972797172,
            "artifact_bytes": 26230436,
            "artifact_sha256": "0987391d0ff794f5585e319c9c5236686b826238446694cd710c5eedfc8705fd",
            "report_sha256": "446c3799b71f182cc982efc8f81b9ecf19e9f53caf401847ac202b8ea0e4a0c9",
            "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
            "observation": {
              "candidate_bases": 7,
              "sites": 16,
              "scan_window_entries": 256,
              "contiguous_code_pointer_prefix_lengths": {
                "0x00566028": 33,
                "0x00567080": 110,
                "0x0061B4C0": 108,
                "0x0061B6FC": 10,
                "0x00624F88": 40,
                "0x00624FD8": 20,
                "0x0062AAF8": 70
              },
              "same_block_index_comparisons": 0,
              "table_bounds_proven": false,
              "index_domains_proven": false,
              "note": "0x0061B4C0 has 118 code-looking catalog/function-extent targets across the 256-entry scan, but only 108 contiguous pointer entries before the first three non-code values."
            },
            "limitation": "Initial contiguous code-pointer prefixes and first-three-noncode transitions are observations, not proven extents or index domains. No indirect target dispatch is registered."
          },
          "G1-EMBEDDED-TEXT-SWITCH-TABLES": {
            "status": "closed",
            "evidence": {
              "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
              "exact_text_tables": 6,
              "positive_bias_tables": 4,
              "negative_bias_tables": 2,
              "exact_target_count": 20,
              "dispatches": [
                {
                  "base": "0x00536A18",
                  "dispatch": "0x00536A05",
                  "index_domain": "1..3",
                  "targets": [
                    "0x00536A28",
                    "0x00536A54",
                    "0x00536A78"
                  ]
                },
                {
                  "base": "0x00536B14",
                  "dispatch": "0x00536A0C",
                  "index_domain": "-4..-1",
                  "targets": [
                    "0x00536B14",
                    "0x00536B1C",
                    "0x00536B28",
                    "0x00536B3C"
                  ]
                },
                {
                  "base": "0x00536BA4",
                  "dispatch": "0x00536B99",
                  "index_domain": "1..3",
                  "targets": [
                    "0x00536BB4",
                    "0x00536BD8",
                    "0x00536C00"
                  ]
                },
                {
                  "base": "0x005421F8",
                  "dispatch": "0x005421E5",
                  "index_domain": "1..3",
                  "targets": [
                    "0x00542208",
                    "0x00542234",
                    "0x00542258"
                  ]
                },
                {
                  "base": "0x005422F4",
                  "dispatch": "0x005421EC",
                  "index_domain": "-4..-1",
                  "targets": [
                    "0x005422F4",
                    "0x005422FC",
                    "0x00542308",
                    "0x0054231C"
                  ]
                },
                {
                  "base": "0x00542384",
                  "dispatch": "0x00542379",
                  "index_domain": "1..3",
                  "targets": [
                    "0x00542394",
                    "0x005423B8",
                    "0x005423E0"
                  ]
                }
              ],
              "all_targets_are_cfg_basic_block_starts": true,
              "report_path": "conversation artifact /mnt/data/stronghold-intake/G1_JUMP_TABLE_AUDIT_2026-12-06.json",
              "report_bytes": 9331,
              "report_sha256": "8c542f2140c4210c6f5b0eb70fb58c1a44db3307e80182c10979cc8eac9e2054"
            },
            "note": "Six embedded .text switch-table bases closed only; four runtime-initialized BSS bases remain partial."
          },
          "G1-RUNTIME-BSS-SWITCH-TABLES": {
            "status": "closed",
            "workflow_run_id": 47618899041,
            "source_commit": "946499c473bf10aaf89950b19899dcc256c19fbc",
            "artifact_id": 15974178332,
            "artifact_zip_sha256": "cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894",
            "audit_json_sha256": "945cef68ff044d4bf24450495de7b509158dad1434240106c3505912aefec275",
            "alias_seed_json_sha256": "80ab00fe09663d974f6adcdff35538cc02dd6f1e9792570df3399350ef316a85",
            "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
            "allocation_function": "0x0043FFF0",
            "allocator_function": "0x0045F270",
            "bytes_per_table": 128,
            "entries_per_table": 32,
            "total_entries": 128,
            "tables": [
              {
                "base": "0x0071CC80",
                "dispatch": "0x004402D4",
                "index_domain": "0..31",
                "entries": 32,
                "unique_targets": 32
              },
              {
                "base": "0x007EC140",
                "dispatch": "0x004402DB",
                "index_domain": "0..31",
                "entries": 32,
                "unique_targets": 32
              },
              {
                "base": "0x0071CC00",
                "dispatch": "0x00442B28",
                "index_domain": "0..31",
                "entries": 32,
                "unique_targets": 32
              },
              {
                "base": "0x00641F80",
                "dispatch": "0x00442B39",
                "index_domain": "0..31",
                "entries": 32,
                "unique_targets": 32
              }
            ],
            "alias_roots_verified": 128,
            "all_targets_are_cfg_basic_block_starts": true,
            "missing_rows": 0,
            "wrong_entry_kind": 0,
            "missing_entry_blocks": 0,
            "correction": "The earlier index-64 interpretation was a register-tracking error: the high-bit branch tests BL; the indexed value is CL after AND CL,0x1F.",
            "evidence": {
              "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
              "workflow_run_id": 47618899041,
              "workflow_run_number": 25,
              "source_commit": "946499c473bf10aaf89950b19899dcc256c19fbc",
              "artifact_id": 15974178332,
              "artifact_bytes": 26267713,
              "artifact_sha256": "cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894",
              "audit_report": "bss-switch-table-audit.json",
              "tables": 4,
              "bytes_per_table": 128,
              "entries_per_table": 32,
              "total_initialized_entries": 128,
              "unique_targets": 128,
              "all_targets_at_decoded_text_instruction_boundaries": true,
              "dispatch_index": "AND CL, 0x1F; domain 0..31",
              "cfg_alias_root_check": "128/128 PASS; no missing rows, wrong entry kinds, or missing entry blocks",
              "local_artifact_recheck": "ZIP SHA-256 verified locally; archive contains 128 unique alias seeds and audit JSON."
            },
            "note": "Four zero-filled BSS switch arrays are fully bounded: each allocates 128 bytes, receives exactly 32 explicit DWORD initializers, and dispatches through an independently verified CL & 0x1F index domain (0..31). All 128 unique targets are exact .text instruction boundaries and pass CFG alias-root validation. The apparent index-64 discrepancy was a register-tracking error: a separate high-bit test uses BL; the dispatch index is masked CL. This closes only the four BSS tables, not all indirect CALLs or G1."
          },
          "G1-FULL-CFG-BYTE-COVERAGE": {
            "status": "partial",
            "evidence": {
              "cfg_run_id": 47618899041,
              "catalog_rows": 7557,
              "start_rows": 4168,
              "aliases": 3389,
              "instruction_records": 2066943,
              "covered_bytes": 1330779,
              "code_bytes": 1380352,
              "coverage_pct": 96.41
            },
            "note": "3.59% of .text bytes remain unreconciled."
          },
          "G1-INDIRECT-CALL-TARGET-ATTRIBUTION": {
            "status": "open",
            "evidence": {
              "global_indirect_call_sites": 1095,
              "register_indirect_calls_unresolved": 509,
              "vtable_struct_call_candidates": 11,
              "closure_reachable_indirect_call_sites": 619
            },
            "note": "Continue target/data-flow attribution for all register-indirect calls, vtables and callback/global pointers."
          }
        },
        "evidence": {
          "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
          "section_map": "4/4",
          "imports": "185/185; 84 belongs to previous diagnostic XEX2, not original PE32",
          "pcrecomp_catalog_run": 47618899041,
          "marker_rows": 7557,
          "cfg_byte_coverage_pct": 96.41,
          "indexed_switch_dispatch_sites": 499,
          "unique_switch_table_bases": 481,
          "tables_with_code_pointer_scan": 471,
          "unresolved_table_bases": 10,
          "indirect_call_sites": 1095,
          "register_indirect_calls_unresolved": 509,
          "vtable_struct_call_candidates": 11,
          "x87_sites": 809,
          "sse_sse2_candidates": 361,
          "instruction_records": 2066943,
          "bss_switch_tables_run": 47618899041,
          "bss_alias_roots": 128
        },
        "remaining": [
          "Resolve/data-flow 509 register-indirect CALL targets and distinguish vtables, callbacks and ordinary function pointers.",
          "Validate the 10 unresolved indexed-jump table bases; prove table extents and all targets.",
          "Recover and reconcile the remaining 3.59% of .text bytes, then close G1 only against the exact source hash."
        ],
        "artifact": {
          "filename": "StrongholdHD_PE32_RECON_GATEA_2026-12-06.zip",
          "bytes": 3306062,
          "sha256": "1b79eafb992ca653de4e7f37a64755cb81871447be734901050a76abb3aa40f7",
          "storage": "conversation artifact; not added to public repository"
        }
      },
      "G2": {
        "status": "pending",
        "note": "Blocked by strict order until G1 RECON is closed; hot-path game-loop/render/input marking not accepted yet."
      },
      "G3": {
        "status": "partial",
        "note": "Private GM1 input is now present locally: actual HD tile_land8.gm1 has 512/512 valid records and the native-equivalent 30x16 RGB555 base-diamond path was exercised into RGBA8. Independent pinned-MIT 512-record pixel oracle comparison remains NOT RUN; private CI mount remains unavailable. G3 partial.",
        "evidence": {
          "last_successful_closure_run": 47613972889,
          "artifact_id": 15972971687,
          "artifact_sha256": "802709668d7b8be01c718ab2004c63ff4affcbcb3bc83a779a1d31b0592a3780",
          "reachable_functions": 1411,
          "direct_call_references": 4979,
          "unique_direct_targets": 1409,
          "indirect_call_sites": 619,
          "zero_todo_functions": 1394,
          "unsupported_functions": 17,
          "exception_functions": 0,
          "generated_c_sha256": "e80ef6861aa96d278f36a7b3ebe3df2d7f483e7c87f90ddbd4d35b1dcdbc1c65",
          "host_object_sha256": "19fceaed8721cc14086b083260e93f6c5e5fc9a5a6fd1f74a3384ba5abd73da9",
          "host_object_compile": "PASS",
          "new_x87_helpers": [
            "stronghold_x87_fcom_st",
            "stronghold_x87_fcom_m32",
            "stronghold_x87_fcom_m64",
            "stronghold_x87_fcompp",
            "stronghold_x87_fldpi",
            "stronghold_x87_fnclex"
          ],
          "x87_host_regressions": "PASS in mandatory Gate-A run 47614374317",
          "remaining_todo_classes": [
            "FADD/FSUB/FMUL/FDIV and pop/reverse forms",
            "FPATAN",
            "FSQRT",
            "FPTAN",
            "FPREM1",
            "FCOS",
            "FSIN",
            "STI/INSB"
          ],
          "status": "research-only host object; not Xenon compile or runtime differential"
        }
      },
      "G4": {
        "status": "pending",
        "note": "Four-function startup slice (PE entrypoint, security-cookie helper, CRT startup, WinMain candidate) passed zero-TODO lift and host-object compilation in run 47614374328. The report explicitly records production_linked=false, dispatch_registered=false, entrypoint_wired=false and execution_ready=false. Research-only; no original WinMain/game loop execution."
      },
      "G5": {
        "status": "pending",
        "note": "Latest Fast Track run 47614850623: Xenia Canary process survived 15 seconds; viewport 1280x694 is nonblack (ratio 1.0) but contains only the diagnostic HUD/controller overlay (two colors; CORE DATA 0/5; MLB/TEX/image/menu/mission unavailable). No 10-minute original game loop or PC differential acceptance."
      },
      "G6": {
        "status": "pending",
        "note": "Base private HD/DE/2001 data stage remains hash-verified. Expanded optional add-on: 1,042 payload files / 114,146,017 bytes, ZIP 111,886,085 bytes SHA-256 ca5089c1a4ac9af6eb128396e7b0535a45efe9116a6aff4b118ee3c4792b89dd; ZIP CRC and all payload SHA-256 checks PASS. Includes HD help, DE HTML/PNG/CSS/TTF and 53 Super Castle Attack WAV files. These are not auto-loaded; current XEX has no HTML help/audio/video playback subsystem and still does not execute original game loop. G6 stays pending.",
        "validation": {
          "status": "LOCAL_SOURCE_PARSING_PASS_RUNTIME_GATE_OPEN",
          "map_corpus": "415/415 real MAP files; 2,075/2,075 selected section decompressions and CRC checks passed.",
          "gm1": "HD tile_land8.gm1 512/512 records validated and 512 base diamonds decoded.",
          "independent_g3_oracle": "NOT_RUN",
          "runtime_loading": "NOT_ACCEPTED",
          "note": "Real owner archives are now locally available and audited; this supersedes the earlier missing-local-source condition for MAP corpus spot-checks. It does not close G6 because current XEX has not consumed the data in its runtime."
        }
      },
      "G7": {
        "status": "pending",
        "note": "Latest Xenia capture run 47614850623 is a nonblack 1280x694 viewport with exactly two colors, but screenshot is only diagnostic HUD. No original Stronghold menu/map render or ≥55 fps evidence."
      },
      "G8": {
        "status": "pending",
        "note": "No complete original-game controller-only scenario acceptance."
      },
      "G9": {
        "status": "pending",
        "note": "Russian text resource validation exists; complete in-game screen coverage is unverified."
      },
      "G10": {
        "status": "pending",
        "note": "No integrated HDD/USB save/load or PC-save import acceptance."
      },
      "G11": {
        "status": "pending",
        "note": "Fast Track 47614850623 produced a distribution artifact whose nested StrongholdHD-XEX2-FreeBoot.zip is 357,792 bytes, SHA-256 69b0da042fad07e5471a514cf7a6546528d8291c02c5bf4b1fc713781a1d48c5, and contains exactly one StrongholdHD.xex (831,488 bytes; SHA-256 3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1). Xenia process survives 15 seconds but screenshot is diagnostic HUD only; no original PE32 entrypoint, menu/gameplay, or controller acceptance. This is not the mandated playable JTAG release."
      },
      "G12": {
        "status": "pending",
        "note": "No source-locked valid GOD/STFS sample or physical NXE/Aurora mount-and-launch proof."
      }
    },
    "next_step": "Continue G1 only: attribute remaining register-indirect CALL targets, validate 10 unresolved indexed-jump tables, and recover 3.59% .text byte gap. Keep entrypoint wiring and XEX integration disabled until exact-source closure and differential ABI validation.",
    "session_checkpoint": {
      "date": "2026-12-06",
      "inspected_main_head": "c5d3b9357955864b38be20af3fbb273eaf3e7194",
      "g1_256_audit": {
        "run_id": 47613194888,
        "artifact_id": 15971997862,
        "artifact_bytes": 26230436,
        "report_sha256": "446c3799b71f182cc982efc8f81b9ecf19e9f53caf401847ac202b8ea0e4a0c9",
        "candidate_bases": 7,
        "indexed_call_sites": 16,
        "window": 256,
        "observed_prefix_lengths": {
          "0x00566028": 33,
          "0x00567080": 110,
          "0x0061B4C0": 108,
          "0x0061B6FC": 10,
          "0x00624F88": 40,
          "0x00624FD8": 20,
          "0x0062AAF8": 70
        },
        "same_block_index_bounds": 0,
        "table_bounds_proven": false
      },
      "g3_latest": {
        "last_successful_closure_run": 47612769823,
        "reachable": 1411,
        "zero_todo": 1391,
        "todo": 20,
        "host_compile": "PASS (previous run)",
        "new_x87_helpers_added": true,
        "mandatory_raw80_tests_added": true,
        "rerun_current": "PCRecomp --check failed on one trailing newline in X87_FPU_METHOD; AUTO-FIX applied to patcher; CI retry pending"
      },
      "fast_track_latest_before_current_patch": {
        "run_id": 47612769822,
        "xex_bytes": 827392,
        "xex_sha256": "55ba19b16b421ef7d293b6151390074d3d4ea3329fa2d1fab8cc5b0aaa6f0e80",
        "title_id": "0x53545250",
        "xenia_process_survival_seconds": 15,
        "screenshot": "diagnostic scaffold; no original Stronghold screen",
        "playable": false
      },
      "no_gate_closed_in_this_checkpoint": true,
      "physical_console_test": false,
      "next": "verify patch --check and closure recompilation on new commit"
    },
    "journal_checkpoint": {
      "changelog_commit": "0c27a3a9d29b3e86dfb3843f975e92c2460bbfa1",
      "gates_commit": "57e75c1a19cf6110e61c178a66ecf3a6b8e78919",
      "note": "Six biased-table interpretations and four suspected zero-fill initialization paths are recorded as provisional only. G1 remains partial/open; no table registrations or gate closure."
    },
    "last_journal_entry": {
      "regression_fix_commit": "36c90bbfc8d2d0fba589a98c894548ad3330c093",
      "changelog_commit": "58dfd571f729dd9d3cd7c23e11cdc2869a624c37",
      "failed_run": 47612165858,
      "failed_job": 145964414616,
      "failure": "Gate-A sparse checkout omitted tools/recon/audit_stronghold_media_assets.py",
      "status": "guard_added; awaiting CI rerun"
    },
    "latest_verified_ci": {
      "cfg": {
        "run_id": 47613972839,
        "conclusion": "success",
        "artifact_id": 15972797172,
        "catalog_rows": 7434,
        "starts": 4168,
        "aliases": 3266,
        "instructions": 2059552,
        "coverage_pct": 96.41,
        "leaf_differential_cases": 2007,
        "leaf_differential": "PASS"
      },
      "direct_call_closure": {
        "run_id": 47613972889,
        "conclusion": "success",
        "artifact_id": 15972971687,
        "reachable": 1411,
        "zero_todo": 1394,
        "todo": 17,
        "exceptions": 0,
        "generated_c_sha256": "e80ef6861aa96d278f36a7b3ebe3df2d7f483e7c87f90ddbd4d35b1dcdbc1c65",
        "host_object_sha256": "19fceaed8721cc14086b083260e93f6c5e5fc9a5a6fd1f74a3384ba5abd73da9"
      },
      "startup_slice": {
        "run_id": 47613972906,
        "conclusion": "success",
        "artifact_id": 15972083882,
        "functions": 4,
        "todo": 0,
        "production_linked": false,
        "dispatch_registered": false,
        "entrypoint_wired": false,
        "execution_ready": false
      },
      "fast_track": {
        "run_id": 47613972862,
        "conclusion": "success",
        "xex_bytes": 831488,
        "xex_sha256": "3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1",
        "xenia_survival_seconds": 15,
        "xenia_visual_status": "BLACK_FRAME",
        "nonblack_pixel_ratio": 0,
        "final_release": "skipped",
        "diagnostic_prerelease": "published"
      },
      "indexed_call_scan": {
        "run_id": 47613194888,
        "conclusion": "success",
        "artifact_id": 15971997862,
        "artifact_zip_sha256": "e424d3eda003fa0bc95d7ab8a7722e43de975644d5849585a67c03ff3bbe7f3a",
        "audit_json_sha256": "446c3799b71f182cc982efc8f81b9ecf19e9f53caf401847ac202b8ea0e4a0c9"
      },
      "jump_table_audit": {
        "local_report_sha256": "8c542f2140c4210c6f5b0eb70fb58c1a44db3307e80182c10979cc8eac9e2054",
        "local_report_bytes": 9331,
        "text_switch_tables_closed": 6,
        "bss_tables_partial": 4
      }
    }
  },
  "last_sprint": {
    "date": "2026-12-06",
    "base_head": "132658c4dd0e78a935dde9400e915494418b5711",
    "fast_track_run_id": 47616976898,
    "conclusion": "success",
    "artifacts": {
      "build": 15973134106,
      "normalized": 15973633824,
      "distribution": 15973658625,
      "xenia_smoke": 15973169227
    },
    "xex": {
      "name": "StrongholdHD.xex",
      "bytes": 831488,
      "title_id": "0x53545250",
      "sha256": "3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1"
    },
    "distribution": {
      "outer_artifact_zip_sha256": "5f832b99fb884de541ae159f96ddb2e4ad4037e457bedcd75f642ee536a58b15",
      "inner_jtag_zip": "StrongholdHD-XEX2-FreeBoot.zip",
      "inner_bytes": 357795,
      "inner_sha256": "76067c03aba00ac53565504378bd093616b723fa32105f800261c77818b2706c",
      "embedded_xex_count": 1,
      "embedded_xex_sha256": "3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1"
    },
    "xenia": {
      "process_smoke": "PASS; Xenia Canary boot job completed",
      "capture_resolution": [
        1280,
        720
      ],
      "viewport": [
        1280,
        694
      ],
      "nonblack_ratio": 1,
      "unique_colors": 2,
      "interpretation": "diagnostic HUD only; CORE DATA 0/5, MLB/TEX missing, image not found, Russian fallback ЯЯ, menu catalog not loaded, mission text unavailable; no original gameplay verified"
    },
    "gates_closed": [],
    "blockers": [
      "G1 remains partial: 509 register-indirect CALL targets, 10 unresolved indexed jump-table bases and 3.59% .text coverage gap.",
      "G3 PCRecomp lift remains partial: 17 unsupported x87/STI/INS* functions; host object is not Xenon production link.",
      "MAP section-1002 crosswalk is local-data PASS only; embedded preview decoding, retail consumer trace and renderer comparison are not complete.",
      "G4/G5 and downstream runtime gates remain open; no physical console test."
    ],
    "next": "Run the new bounded MAP preview decoder against the 415 owner MAPs; establish pixel format and preview/GM1 rendering correspondence; trace retail section-1002 consumer."
  },
  "latest_verified_ci": {
    "workflow_run_id": 47616976898,
    "workflow_url": "https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47616976898",
    "workflow_status": "completed",
    "conclusion": "success",
    "code_commit": "8627e217d045ff8445087062e621721716ca9efc",
    "completed_at": "2026-12-06T06:17:53Z",
    "build_artifact_id": 15973134106,
    "build_artifact_zip_sha256": "1cb897a4e0e92be84c999bcb5c5de2f95e6dd8a1be3567782f066ac2dc4e9e1a",
    "xenia_artifact_id": 15973169227,
    "xenia_artifact_zip_sha256": "8d99ad8fa6c8355c964a4c2891318447a7fdb00945527f912332ccb650b7033d",
    "xex_sha256": "3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1",
    "xenia_screenshot_sha256": "925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33",
    "result": "XEX2 build and 15-second Xenia process survival PASS; visual output diagnostic-only, exactly 2 colors; no game rendering/playability."
  },
  "real_asset_checks": {
    "updated_at": "2026-12-06",
    "gate_b_spot_check": {
      "status": "PASS",
      "workflow_run_id": 47194590881,
      "job_id": 144569278817,
      "job_conclusion": "success",
      "commit": "5139011556901031c12a66f29cabb51c823f7f2b",
      "artifact_id": 15770830182,
      "artifact_sha256": "4ffde89da3e93c7db8f4e02888a7f59bf3e2802bd3463f05e6676e400c39d36f",
      "gm1": {
        "bytes": 366384,
        "sha256": "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7",
        "records": 512,
        "type": 3,
        "invalid": 0,
        "overlay_rle_decodes": 512
      },
      "map": {
        "bytes": 713666,
        "sha256": "ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4",
        "typed_layers": "7/7",
        "sections": {
          "1001": "decode+CRC PASS, 80,400 u16",
          "1036": "decode+CRC PASS, 80,400 u16",
          "1037": "decode+CRC PASS, 80,400 u8"
        },
        "geometry_tiles": 80400
      },
      "artifact_rechecked": true,
      "local_map_probe": {
        "sha256": "3d832e7db638d9eb83f659d0032dd2d8845b68ad9eb039a4e5bbcbb69a32bef1",
        "mission0_and_spot_check": "both decode/CRC PASS for sections 1001,1002,1003,1036,1037"
      }
    },
    "g3_independent_pixel_oracle": {
      "status": "PASS",
      "workflow_run_id": 47194590881,
      "job_id": 144569278780,
      "job_conclusion": "success",
      "commit": "5139011556901031c12a66f29cabb51c823f7f2b",
      "artifact_id": 15770196910,
      "artifact_sha256": "57a93f4ccc3d4ae419093a5e1897076283da4f1cd9fcea36c6f20704ced658ba",
      "reference_repository": "PodeCaradox/Gm1KonverterCrossPlatform",
      "reference_revision": "8402c8ddd232739052ef1de059a031a7b59fdc90",
      "input_sha256": "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7",
      "input_bytes": 366384,
      "records": 512,
      "exact_records": 512,
      "pixels_compared": 258240,
      "mismatches": 0,
      "artifact_local_recheck": {
        "zip_sha256": "4c9ea626fdfbf96f80c01c17441ebc02f77df3e3d68aa8aa5d048ed7c3d79b3e",
        "exact_records": 512,
        "pixels": 258240,
        "mismatches": 0
      }
    },
    "qualification": "Both requested technical checks passed in historical CI run 47194590881 and were locally rechecked from retained artifacts. That workflow's overall conclusion was FAILURE because its separate Gate-A job failed. Fast Track #4300 later skipped the optional jobs because the current immutable private-source CI mount is not configured. R93 remains open; these results do not prove current-HEAD CI reproducibility or runtime asset loading.",
    "section1002_crosswalk": {
      "status": "LOCAL_PASS",
      "source_archives": {
        "Stronghold HD.rar": {
          "bytes": 132672590,
          "sha256": "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82"
        },
        "Stronghold 2001.rar": {
          "bytes": 91185404,
          "sha256": "8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95"
        },
        "Stronghold DE.rar": {
          "bytes": 166014178,
          "sha256": "1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3"
        }
      },
      "probe": {
        "workflow_run_id": 47618533466,
        "source_commit": "f9a8c4aa620aaf3101d1d71b6964e31243dd44c6",
        "artifact_id": 15974029455,
        "artifact_zip_sha256": "66eefc7caed80c330c7f2d3d2770293674d9b87b038803f521122f4e43a071d5",
        "binary_sha256": "cd681f958dfe26be555942c0fc00e62e4daf38d10f775c0e964d9bd6f9e841be"
      },
      "maps": {
        "HD": 179,
        "Stronghold_2001": 63,
        "DE": 173,
        "total": 415,
        "passed": 415,
        "failed": 0
      },
      "section1002": {
        "bytes_per_map": 160800,
        "uint16_elements_per_map": 80400,
        "total_bytes": 66732000,
        "crc_pass": 415,
        "crc_fail": 0,
        "distinct_nonzero_global_ids": 999,
        "min_global_id": 1,
        "max_global_id": 6421,
        "unmapped_unique_ids": 0,
        "mapped_cells": 28217613,
        "zero_cells": 5344387,
        "zero_global_id_resolves_to": "tile_land8 local record 0"
      },
      "registry_ranges": [
        {
          "slot": 1,
          "resource": "tile_land8",
          "type": 3,
          "global_base": 0,
          "global_last": 511,
          "records": 512,
          "referenced_unique_ids": 61,
          "cells": 7110989
        },
        {
          "slot": 2,
          "resource": "tile_chevrons",
          "type": 5,
          "global_base": 512,
          "global_last": 1023,
          "records": 512,
          "referenced_unique_ids": 512,
          "cells": 8052643
        },
        {
          "slot": 4,
          "resource": "tile_sea8",
          "type": 3,
          "global_base": 1024,
          "global_last": 2083,
          "records": 1060,
          "referenced_unique_ids": 349,
          "cells": 3488088,
          "referenced_records_with_nonzero_part": 87
        },
        {
          "slot": 8,
          "resource": "tile_cliffs",
          "type": 5,
          "global_base": 5717,
          "global_last": 5765,
          "records": 49,
          "referenced_unique_ids": 31,
          "cells": 9156515
        },
        {
          "slot": 11,
          "resource": "tile_land3",
          "type": 3,
          "global_base": 5838,
          "global_last": 6152,
          "records": 315,
          "referenced_unique_ids": 15,
          "cells": 65
        },
        {
          "slot": 14,
          "resource": "tile_goods",
          "type": 3,
          "global_base": 6215,
          "global_last": 7246,
          "records": 1032,
          "referenced_unique_ids": 31,
          "cells": 409313,
          "referenced_records_with_nonzero_part": 23
        }
      ],
      "actual_gm1_files": {
        "tile_land8": {
          "bytes": 366384,
          "records": 512,
          "type": 3,
          "sha256": "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7"
        },
        "tile_chevrons": {
          "bytes": 509016,
          "records": 512,
          "type": 5,
          "sha256": "3922f7240d20eabf79153563d92275a191595841d2ab204a6cb3926c5dab113a"
        },
        "tile_sea8": {
          "bytes": 662276,
          "records": 1060,
          "type": 3,
          "sha256": "383689979c4b3cdb036d6370a0c900257a83047e47df8ea71022fb53f3cc6dad"
        },
        "tile_cliffs": {
          "bytes": 468144,
          "records": 49,
          "type": 5,
          "sha256": "0da3756a637e6c032648d241e0712204529d8014559116745aab94fbe0f7d63a"
        },
        "tile_land3": {
          "bytes": 334244,
          "records": 315,
          "type": 3,
          "sha256": "a35f3385045ff20af9e2cd9ecc9a0477e085bb45c4c8109051bbeb5e186a969d"
        },
        "tile_goods": {
          "bytes": 1053252,
          "records": 1032,
          "type": 3,
          "sha256": "098e1a60834da0d6aa8e838009f67d94fde73bc38a587cea67bb2e7d8f0bc4b7"
        }
      },
      "validation": {
        "all_999_nonzero_ids_resolve_to_actual_hd_and_2001_records": true,
        "all_referenced_entry_headers_and_payload_bounds_valid": true,
        "type5_payload_size_formula_pass": true,
        "all_six_resource_sha256_equal_between_hd_and_2001": true
      },
      "report_files": {
        "corpus_json": {
          "path": "/mnt/data/stronghold-intake/section1002_dumps/SECTION1002_CORPUS_AUDIT.json",
          "bytes": 512198,
          "sha256": "880442ecdd94fb0a2ab12d2bd39e2394c382d79bb4c71a55b7c05a8345c28433"
        },
        "crosswalk_json": {
          "path": "/mnt/data/stronghold-intake/section1002_dumps/SECTION1002_GM1_CROSSWALK_AUDIT.json",
          "bytes": 890753,
          "sha256": "d50290a3298547d96a71082ee4fb7c45649c85f4f92c103a87e146029e854825"
        },
        "crosswalk_csv": {
          "path": "/mnt/data/stronghold-intake/section1002_dumps/SECTION1002_GM1_CROSSWALK.csv",
          "bytes": 72619,
          "sha256": "18f198c311a90e23499a8788a8d3cd3018d4022a372cf1633148467a0eee32da"
        },
        "markdown": {
          "path": "/mnt/data/stronghold-intake/SECTION1002_GM1_CROSSWALK_AUDIT_2026-12-06.md",
          "sha256": "6e8211e9c3b30e5018c8aa97b4dd875d7c838d5bc2b4171f8fdf20b6042b9caa"
        }
      },
      "acceptance_limit": "Crosswalk and GM1 entry metadata/bounds only. Not a complete pixel decode of all referenced records, MAP preview comparison, retail consumer trace, or Xbox runtime loading."
    },
    "bss_switch_tables": {
      "status": "closed",
      "workflow_run_id": 47618899041,
      "source_commit": "946499c473bf10aaf89950b19899dcc256c19fbc",
      "artifact_id": 15974178332,
      "artifact_zip_sha256": "cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894",
      "audit_json_sha256": "945cef68ff044d4bf24450495de7b509158dad1434240106c3505912aefec275",
      "alias_seed_json_sha256": "80ab00fe09663d974f6adcdff35538cc02dd6f1e9792570df3399350ef316a85",
      "source_exe_sha256": "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0",
      "allocation_function": "0x0043FFF0",
      "allocator_function": "0x0045F270",
      "bytes_per_table": 128,
      "entries_per_table": 32,
      "total_entries": 128,
      "tables": [
        {
          "base": "0x0071CC80",
          "dispatch": "0x004402D4",
          "index_domain": "0..31",
          "entries": 32,
          "unique_targets": 32
        },
        {
          "base": "0x007EC140",
          "dispatch": "0x004402DB",
          "index_domain": "0..31",
          "entries": 32,
          "unique_targets": 32
        },
        {
          "base": "0x0071CC00",
          "dispatch": "0x00442B28",
          "index_domain": "0..31",
          "entries": 32,
          "unique_targets": 32
        },
        {
          "base": "0x00641F80",
          "dispatch": "0x00442B39",
          "index_domain": "0..31",
          "entries": 32,
          "unique_targets": 32
        }
      ],
      "alias_roots_verified": 128,
      "all_targets_are_cfg_basic_block_starts": true,
      "missing_rows": 0,
      "wrong_entry_kind": 0,
      "missing_entry_blocks": 0,
      "correction": "The earlier index-64 interpretation was a register-tracking error: the high-bit branch tests BL; the indexed value is CL after AND CL,0x1F."
    }
  }
}


## 2026-12-06 — Current-HEAD MAP probe host build checkpoint

- Re-read live `main`; actual HEAD at checkpoint was `8d1481867fca814a2f77345b9cb13b5f9b93f9d6`. Previous STATE checkpoint referenced `132658c4...` and was stale; synchronized.
- MAP host-probe workflow `47620217171` (#7) on exact HEAD completed SUCCESS. Job `145989383909`: strict C17 compile with `-O2 -Wall -Wextra -Werror -fanalyzer` PASS; synthetic MAP-container/section-decode regression PASS; invalid preview input remains fail-closed.
- Probe binary SHA-256: `133d7e39b1774b26dcded459da232603fe872aab664378510d83e933343e6180`. Artifact `15975665129`, ZIP SHA-256 `0abef29611d42b2e935c91907a13f9954c3df57f3440c1a1a41d176002b563aa`.
- Workflow compiled a generic host probe without proprietary inputs. It does **not** prove the 415 real MAP corpus ran in CI, nor that MAP/GM1 data is consumed by XEX or drawn by Xenos.
- Fast Track `47620217166` on this HEAD was pending at journal time. Previous STATE latest-CI fields predate this HEAD and must not be presented as validation of it.
- Next: collect current Fast Track result; then prioritize verified MAP preview/GM1 correspondence and an actual Xenos draw path. Persistent GM1 scene storage remains ownership/retention only, not rendering or gameplay.


## 2026-12-06 — Six-resource GM1 registry and edition identity audit

- Audited the six resources declared by the executable-derived MAP/GM1 registry against the actual private Stronghold HD and Stronghold 2001 source trees: `tile_land8` (512/type 3), `tile_chevrons` (512/type 5), `tile_sea8` (1,060/type 3), `tile_cliffs` (49/type 5), `tile_land3` (315/type 3), and `tile_goods` (1,032/type 3). Total registry span: 3,480 records.
- All six HD files have exact expected header record counts and types; all entry payload ranges are in-bounds and nonzero; all dimensions are nonzero; all offsets are unique within each file. No malformed table entries found.
- Stronghold 2001 copies of all six files are byte-for-byte identical to the HD copies (same size and SHA-256 for each). This strongly supports reusing these exact six data resources across the two editions, but does not establish full runtime semantics by itself.
- Report: `stronghold_hd_six_gm1_registry_audit.json`, 4,274 bytes, SHA-256 `7eefd290dae5a086e5d3b3e15f398f5df03929b57001d05ecac17f413c9c06f8`.
- Acceptance limit: header/table/payload-bound audit only. Not a complete pixel decode of all 3,480 records, not an independent MAP section-1002 value crosswalk, and not a runtime draw/load test. G3, Gate-B CI, G6 and G7 remain open.

## 2026-12-06 — Gate-A regression triage checkpoint

- Inspected Fast Track run `47620551214` on commit `7233aadcb15742d76c618b4e89ed07e5d43079ef`. Source archive lock and smoke/packager jobs passed; Gate-A stopped in `test_asset_probe` with `FAIL: MAP PKWARE-DCL decompression, palette preview, CRC, or bounds validation`. Static analysis, R101, XSDK/XEX2, G3, Gate-B and Xenia were skipped.
- Host log did not contain a branch-specific MAP fixture diagnostic, so the exact failing assertion is not yet isolated. Do not weaken the test or treat the commit as build-validated. Immediate engineering priority is instrumenting the fixture failure path and resolving the actual MAP preview regression before another XEX2 attempt.


## 2026-12-06 — MAP preview fixture diagnostic instrumentation

- Added explicit diagnostics for the previously silent early-failure branches in `test_map_preview_decoder`: fixture bitstream construction, compressed-size guard, stream header/tail, and successful decoder dimensions/CRC. Existing decoder-failure and pixel-output diagnostics remain intact.
- Test-only commit: `2fea8d2e59af99a98c0098ab7c9d93cfb2e78293`. No production decoder behavior was changed and no assertion was weakened.
- A workflow run for this exact commit has not yet been returned by the GitHub Actions run lookup. Therefore no claim is made that the instrumented test has executed or that Gate-A is repaired.


## 2026-12-06 — MAP preview fix and Gate-A/XEX2 recovery

- Follow-up source commit `c8f23f063d1e1aed569fbc6dd4c9ed4c7659fdb7` corrected MAP preview palette handling and thumbnail geometry. Fast Track run `47620616208` completed Gate-A successfully: host test suite, static checks, XSDK compilation and XEX2 retail inspection passed.
- Produced `StrongholdHD.xex`: 815,104 bytes; SHA-256 `aada7e5e6286b50f6b348d1c9b5aacddfef9247308f8601e8fb00b1a126e3224`; Title ID `0x53545250`. Build artifact ID `15975666114`, artifact ZIP digest `bbd26e90de4dbc826f1218ec92958e568f5f7aeb2c9c01737a93b8cd77ef7547`.
- Xenia Canary job was still queued at the last status query. Private-source Gate-B and G3 remained skipped. This is a diagnostic XEX2 build, not a playable release. v1.0 release job correctly skipped.


## 2026-12-06 — Stronghold DE asset reuse policy

- User preference: reuse Stronghold Definitive Edition (DE) MAP/GM1 resources where they are technically compatible and improve the port.
- Initial private-source inventory: DE contains 173 standalone `.map` files and zero standalone `.gm1` files. Sampled DE MAP headers begin with `0xffffffff` and contain offset-like little-endian fields; this resemblance is only a lead, not proof of Xbox/HD format compatibility.
- Added a strict compatibility rule: validate each candidate map with the production decoder, required section set, dimensions/layout, CRC, and complete section-1002 tile-ID resolution against verified GM1 registries before integrating. Search DE Unity bundles for embedded GM1-equivalent resources separately; do not assume standalone GM1 assets exist.
- No DE asset has been substituted into the runtime or declared compatible yet.


## 2026-12-06 — Fast Track Gate-A/XEX2/Xenia completion and DE ReadyAssets cross-check

- Re-read the current `STATE.json` and `CHANGELOG-AUTO.md` on `main`; repository head before this journal update was `47edb0a0b1238c5701895ce048141f615a1d23bf`.
- Fast Track run `47620616208` is now fully completed. Gate-A host tests, static analysis, R101, XSDK build and XEX2 inspection passed. Exact output: `StrongholdHD.xex`, 815,104 bytes, Title ID `0x53545250`, SHA-256 `aada7e5e6286b50f6b348d1c9b5aacddfef9247308f8601e8fb00b1a126e3224`.
- Xenia Canary job `145991032523` passed the process-survival check: the exact XEX remained active for 15 seconds with no fatal marker. The 1280x720 capture contains a 1280x694 game viewport, but the viewport has exactly **2 colors**. Its status is `NONBLACK_FRAME_UNVERIFIED`; this is not evidence of a rendered Stronghold menu, map, or gameplay. Screenshot SHA-256 `925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33`; smoke artifact `15975786271`, ZIP SHA-256 `296cf3a7f7f870227a35cc46c0507abe4aa04fd1299b837648d450d381a437f6`.
- PREP-RELEASE and RELEASE-LOCK jobs passed; v1.0 publication correctly remained skipped. Gate-B and G3 jobs were skipped because private asset CI configuration is unavailable. No gameplay or release gate is closed by this run.
- Cross-checked owner Library ReadyAssets README/manifest: 78 unique DE MAP payloads are staged under the optional `StrongholdDE/maps` variant path; another 95 DE MAPs are exact SHA-256 aliases of HD maps. DE remains optional and excluded from default lookup. This confirms staged provenance/duplicate identity, **not** production MAP decoder/CRC/section-1002 semantic compatibility. No standalone DE GM1 files are listed.
- The current execution runtime did not contain the extracted DE archive bytes under `/mnt/data`; therefore this session did not run the 173 per-file DE MAP decoder pass and makes no new per-file compatibility claim. Next: restore/materialize owner archive bytes privately, run production decoder and section-1002 crosswalk over all 173 DE MAPs, then continue G3 MIT oracle. Do not add owner assets to the public repository.
- Port status remains diagnostic-only and non-playable; Xenia visual/gameplay acceptance, G1 full CFG, G2-G12 remain open as recorded in `STATE.json`.


## 2026-12-06 — DE MAP corpus production-probe audit and section inventory

- Materialized the owner-authorized `Stronghold DE.rar` privately from the Library and verified its SHA-256: `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` (166,014,178 bytes). No proprietary source assets were added to the public repository.
- Audited all 173 standalone DE MAP files with the existing `map_corpus_probe` production decoder. All 173/173 passed decompression and CRC for sections 1001, 1002, 1003, 1036 and 1037 (865/865 section checks); no parser failures.
- Cross-checked the ReadyAssets manifest: all 95 claimed DE→HD aliases match by SHA-256 and size; the remaining 78 are DE-only payloads. No duplicate SHA groups were found among the 173 DE files.
- Independently inventoried each MAP directory table without modifying assets: 97 section IDs occur across the corpus. The 78 DE-only maps contain additional IDs beyond the five decoded sections; section 1096 occurs in all 78, and DE-only IDs 2013, 2015, 2016, 2025 and 2099 occur in 73/78. These additional sections have **not** been decoded or semantically identified. This is a concrete compatibility blocker, not evidence that DE maps are drop-in replacements.
- Private audit reports: `DE_MAP_SELECTED_SECTION_AUDIT_2026-12-06.json` (188,111 bytes; SHA-256 `f6896055431af1f1dffd8f49220bea6fc4a80b3d00d4e77658f6dd3fc3ba5a6a`) and `DE_MAP_SECTION_INVENTORY_2026-12-06.json` (277,911 bytes; SHA-256 `0b4d467fb6ecb19e6738dd5fa6b2e7532140b2915b83a848058492450be7823d`). Both remain private/local; no game data is published.
- Decision: keep all DE-only maps out of default runtime lookup. Next gate is decode/schema/semantic validation of every runtime-required section, especially 1096 and 2013/2015/2016/2025/2099, then mission/object validation and complete section-1002→GM1 consumption. Continue using verified HD as baseline/fallback; Stronghold 2001 remains secondary only.

## 2026-12-06 — Fast Track #4422 Gate-A/XEX2 checkpoint

- Fast Track run `47621641246` on commit `92110cd05274be96fe4f58e3bd58712d82752ca7` completed Gate-A successfully: host tests, static analysis, R101, XSDK and XEX2 checks passed. Prep-release, release-lock and diagnostic pre-release packaging also passed; v1.0 release correctly remained skipped.
- Built `StrongholdHD.xex`: 815,104 bytes; Title ID `0x53545250`; SHA-256 `aada7e5e6286b50f6b348d1c9b5aacddfef9247308f8601e8fb00b1a126e3224`. Build artifact ID `15976215246`; artifact ZIP SHA-256 `90ff298173b715e0e042aed141c6616ce952e620af6d0493567a9e974285d078`.
- Gate-B and G3 were skipped because the private CI asset repository is not configured. Xenia Canary was queued at the time of this journal checkpoint. The XEX remains diagnostic-only; this run does not demonstrate original game loop, menu, map rendering or gameplay.


## 2026-12-06 — Требование владельца: полная функциональная паритетность Stronghold HD на Xbox 360

Владелец установил обязательный критерий конечного результата: нативный порт на Xbox 360 должен по игровому содержанию и поведению максимально точно соответствовать оригинальному Stronghold HD; запуск и полноценный игровой цикл, музыка и звуковые эффекты, русские тексты, русская озвучка, а также полностью геймпадное управление с простой, понятной и комфортной стратегической UX-моделью.

### Приёмочные требования (не считать выполненными без доказательств)
- Сохранить оригинальную игровую логику Stronghold HD через PE32-рекомпиляцию и HLE, без подмены игры демонстрацией или переписанными заглушками.
- Функциональный паритет: кампании/миссии, меню, карта, строительство, экономика, юниты, бой, AI, события, пауза, настройки, сохранение/загрузка и переходы.
- Аудио: музыка, интерфейсные звуки, игровые эффекты и голосовые реплики; корректные микширование, пауза/возобновление и отсутствие пропусков. Русская озвучка принимается только при наличии проверенных русских voice assets или созданного/лицензированного русского дубля; наличие английских WAV само по себе не подтверждает русскую озвучку.
- Локализация: русский текст во всех меню, подсказках, сообщениях, кампаниях и доступных экранах; кириллица корректно отображается всеми используемыми шрифтами.
- Геймпад: 100% сценариев доступны с Xbox 360 Controller; единая, простая и комфортная схема стратегии, контекстные подсказки на русском, переназначение кнопок, корректные dead zones, тап/удержание и отсутствие обязательных клавиатуры/мыши.
- Совместимость и производительность: стабильность на Xenia и физической Freeboot/RGH/JTAG-консоли; целевые 720p/60, память ≤440 MiB и ограничения Xenos из мандата.
- Регрессия: сравнение контрольных игровых сценариев с PC Stronghold HD; визуальные, игровые, аудио и сохранения-трейсы; длительные тесты, а не только 15-секундный запуск процесса.

### Политика ассетов
Приоритет использования: DE-ресурсы — если доказана совместимость; HD — эталонная база и fallback; Stronghold 2001 — только вторичный fallback/референс. Ни один DE MAP/GM1 не подключать в runtime лишь по совпадению сигнатуры/CRC: обязательны форматная проверка, семантический crosswalk, декодирование и визуальная проверка. Русская озвучка — отдельный ресурсный/локализационный поток, её наличие не предполагать.

### Текущая граница доказательств
Текущий XEX остаётся диагностическим. Успешный XEX2 build и 15-секундное выживание процесса в Xenia не доказывают запуск оригинальной игры. Gate-B CI и независимый G3 MIT pixel oracle остаются открытыми/неподтверждёнными в текущем контрольном состоянии; G1 частичный, G2–G12 не закрыты. Никаких обещаний 100% результата по одному только журналу: каждый критерий закрывается артефактом, логом и воспроизводимым тестом.

### Следующий порядок работ
1. Стабилизировать основной путь Gate-A → XEX2 → Xenia smoke.
2. Закрыть G1 и G2, затем доказать Xenon-рекомпиляцию оригинального игрового hot path (G3).
3. Реальный оригинальный entrypoint и игровой цикл (G4–G5).
4. Подключить проверенные DE-first/HD-fallback MAP/GM1 и полный asset manifest; затем Xenos-рендер (G6–G7).
5. Отдельно интегрировать русский текст, шрифты и русскую озвучку, музыку/эффекты.
6. Завершить UX геймпада, сейвы, длительные Xenia и физические консольные тесты, затем JTAG/GOD.

## 2026-12-06 — 100% Stronghold HD fidelity acceptance requirements locked

The owner explicitly requires the native Xbox 360 port to match original Stronghold HD 100% in gameplay and presentation, boot reliably, reproduce original music/audio, provide complete Russian text and Russian voice-over wherever the source edition contains/required it, and offer simple, comfortable, intuitive full-controller RTS operation.

Recorded a traceable release-acceptance contract in `STATE.json` covering:
- original campaign/gameplay systems and progression;
- original graphics, menus, HUD, maps, units, effects and frame pacing;
- music, ambience, UI/gameplay SFX and correct audio triggers;
- Russian UI/help/tooltips/mission text/glyph coverage;
- Russian voice assets and synchronization where such source assets exist (no invented availability);
- complete controller-only UX including menus, map, building, unit commands, camera, zoom, dialogs and save/load;
- save/load, storage behavior and PC save import;
- stability, <=440 MiB target, 720p performance gate and physical-console verification;
- single-XEX JTAG/GOD packaging and Aurora installation.

Acceptance policy: no 100% or full-release claim without reproducible test evidence for each area on Xenia and physical Xbox 360 hardware. Diagnostic HUD, process survival, static resource audits and skipped CI jobs are not acceptance evidence.

Status: requirements locked; implementation and full runtime/hardware acceptance remain OPEN. Existing diagnostic XEX is not a playable release. DE-first/HD-fallback/2001-secondary asset policy remains in force, with compatibility proven per resource before use.


## 2026-12-06 — DE/HD quality-based resource substitution and full-fidelity policy

The owner reconfirmed that the Xbox 360 native port must match Stronghold HD completely in gameplay, presentation, audio, Russian localization and controller-only operation. Resource substitution is permitted and encouraged only when it measurably improves quality without breaking HD semantics or runtime compatibility.

- Selection order: verified higher-quality Stronghold DE asset first; Stronghold HD as authoritative baseline/per-resource fallback; Stronghold 2001 only as secondary fallback/reference.
- Quality comparison must cover native resolution/detail, pixel fidelity, palette/alpha/color space, atlas geometry, dimensions, animation/multipart records, compression/CRC, all referenced IDs, mission/object semantics and actual Xenos upload/performance cost.
- No DE replacement based only on filename, signature or superficial similarity. Each candidate requires deterministic decode, semantic mapping, visual comparison to HD and runtime validation. Prefer offline deterministic conversion; preserve source and output SHA-256 plus conversion recipe.
- Audio acceptance includes original music, ambience and SFX through the real runtime audio path. Russian voice-over remains an explicit open requirement pending verified Russian voice assets or a separately created/licensed Russian dub; non-Russian WAVs do not satisfy it.
- Full gamepad UX must be tested end-to-end from boot through campaign, map, construction, commands, camera, dialogs and save/load.
- Status remains OPEN: this is a locked acceptance policy, not evidence that these features are implemented. The current XEX is still diagnostic-only; no 100% claim is permitted without Xenia and physical Xbox 360 evidence.


## 2026-12-06 — DE MAP full-section decode and GM1 crosswalk closed at corpus level

- Used the existing compiled production `map_corpus_probe` binary (SHA-256 `3d832e7db638d9eb83f659d0032dd2d8845b68ad9eb039a4e5bbcbb69a32bef1`) to invoke its `stronghold_map_container_parse` and `stronghold_map_directory_decode_section` symbols against every DE MAP. Only a private copy's ELF PIE loader flag was cleared to load the existing symbols; no decoder code or source MAP bytes were changed.
- Full corpus result: 173/173 MAPs parsed; **15,798/15,798 directory sections** decoded to declared lengths; **7,039/7,039 compressed sections passed embedded CRC32**; 8,759 raw sections passed bounds/length validation; zero parse/decode failures.
- Section-1002→GM1 crosswalk: 13,909,200 serialized cells, 1,648,396 zero cells, 12,260,804 nonzero cells, 999 distinct nonzero global IDs, **zero unmapped references** across the six validated HD GM1 ranges.
- The 78 DE-only payloads remain semantically unresolved despite structural integrity. Section 1096 occurs in all 78; IDs 2013, 2015, 2016, 2025 and 2099 occur in 73. These IDs are outside the documented Sourcehold 1000–1136 section catalogue except 1096, which is itself undocumented there. No mission/object interpretation or runtime use is inferred from CRC success.
- Full private report: `DE_MAP_FULL_SECTION_AUDIT_2026-12-06.json`, 49,044 bytes, SHA-256 `2c020e2a9c624c4c94bd80396c2d236680cdf0e4123a751780c9f62518b0f5e0`. Proprietary MAP data remains private and is not included in the repository.
- Decision: corpus-level MAP structural/CRC and section-1002 GM1 crosswalk checks are now PASS. DE-only sections remain fail-closed pending semantic reverse engineering, original HD consumer comparison, mission/object validation and Xenos visual/runtime tests. No DE runtime promotion yet; keep HD fallback and 2001 secondary.

## 2026-12-06 — Xenia result for Fast Track #4422

- Exact XEX remained active in Xenia Canary for the required 15-second smoke interval with no fatal marker. The client viewport was nonblack at all three capture samples, but contained exactly **2 colors** across 1280×694 pixels (mean RGB 20.0642/27.9282/35.7921). Status remains `NONBLACK_FRAME_UNVERIFIED`: this is diagnostic HUD/background, not a rendered Stronghold menu, map or gameplay.
- Screenshot SHA-256 `925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33`; Xenia smoke artifact ID `15975573778`, ZIP SHA-256 `895731d34719df041f88ccf2b151970c9d04f4f34e47985fedaa11fd05e06aa2`.


## 2026-12-06 — HD baseline MAP corpus and DE/HD content comparison

- Extracted the owner-provided HD archive privately and verified its SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`. Audited all 179 HD MAPs with the same production decoder: 15,774/15,774 sections decoded; 6,860/6,860 compressed sections passed CRC; 8,914 raw sections passed bounds/length checks; zero failures.
- Both corpora resolve all 999 distinct nonzero section-1002 GM1 IDs with zero unmapped references. HD: 11,992,331 nonzero cells; DE: 12,260,804. All 90 section IDs found in HD also occur in DE. DE adds seven IDs absent from every HD MAP: 1096 (78 maps), 1101 (67), 2013/2015/2016/2025/2099 (73 each). Their semantics remain unknown.
- Compared nine DE-only payloads whose basenames also exist in HD. All nine differ in sections 1001, 1002, 1006 and 1036; section 1008 is byte-identical in all nine; 1004 in seven; 1005 in five; 1003 in three; 1037 in four. These are content variants, not blanket drop-in replacements. The other 69 DE-only maps have no same-basename HD counterpart.
- Private reports: HD corpus audit SHA-256 `7bbb8b1a5fe4939a53ddcea8264ef6f8c744d7af8c64b6ee7308dc58a5fcf95e`; DE full audit SHA-256 `5c6fd0af4fef6df55a665c83f965e49b79b27838619a4f9838c45b5d3cd982e9`; combined comparison SHA-256 `530270a5ea97275d8d7f41e14e4680e3698554dca7df3a98b27a9a5c3333cec0`; same-name pair report SHA-256 `082278f4b847007670506071166a029bac03fb932caf3856e9b792bb18923448`. All remain private/local.
- Decision: full MAP structural/CRC and GM1 crosswalk checks are PASS for both editions, but DE-only section semantics and same-name mission content differences remain open. No default DE replacement. Trace original HD MAP section consumer, classify the seven extra DE IDs, and validate map rendering/gameplay before any per-resource verdict.

## 2026-12-06 — Fast Track #4427 Xenia canary result

- Run `47622039760` completed successfully: Gate-A host tests/static analysis/R101/XSDK/XEX2, prep-release, release-lock and diagnostic pre-release passed. Gate-B and G3 skipped because the private asset CI mount is unavailable. The exact `StrongholdHD.xex` remains 815,104 bytes with SHA-256 `aada7e5e6286b50f6b348d1c9b5aacddfef9247308f8601e8fb00b1a126e3224`.
- Xenia Canary kept the exact XEX alive for 15 seconds. The 1280×694 client viewport is nonblack, but contains exactly **2 colors**; status `NONBLACK_FRAME_UNVERIFIED`. This is not a Stronghold menu/map/gameplay frame. Screenshot SHA-256 `925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33`; Xenia artifact ID `15976575625`, ZIP SHA-256 `c4857b2b09b9e2dd25276a0f2649fdaa8dd6a734efedaee2a20ab158539c90ae`.

## 2026-12-06 — DE MAP/GM1 source search completed; Unity asset boundary identified

- Re-opened the owner Library archives and inspected the DE RAR directory records directly. Stronghold DE.rar is 166,014,178 bytes (SHA-256 1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3); its payload is a supplemental corpus of 173 .map, 212 .png, 405 .html, 2 .css and 2 .ttf files plus directory records. No .gm1, Unity .assets, .resS, or AssetBundle files are present. Streaming Assets.rar is only HTML/PNG/CSS/TTF help content and contains no GM1.
- Re-checked all 190 visible Library entries for Unity runtime asset names (resources.assets, resources.assets.resS, globalgamemanagers.assets, sharedassets*.assets, *.bundle, UnityPlayer) and found none. The existing StrongholdDE_Xbox360_VisualPack.zip contains baked SHBE backgrounds/reference PNGs, not GM1 or original gameplay atlases.
- GitHub code search found no public Stronghold DE .gm1 payload. It did identify public Unity extraction/modding evidence for Stronghold 1 Definitive Edition: resources.assets contains texture atlases such as AllTileSprites.png, anims1Sprites.png, body*Sprites.png, and treeSprites.png; this is Unity Texture2D/Sprite content, not the legacy Stronghold .gm1 container. Separate Crusader-DE mod repositories are not treated as Stronghold 1 DE source assets.
- SteamDB's public depot inventory for Stronghold: Definitive Edition identifies a Unity data directory (Stronghold 1 Definitive Edition_Data) with resources.assets, resources.assets.resS, globalgamemanagers.assets, globalgamemanagers.assets.resS, UnityPlayer.dll, alongside PNG/TXT/WAV/WebM/HTML content. The currently supplied DE RAR is therefore not a complete installed-game asset set. The actual DE sprite atlases must be extracted from the installed Unity data files using UnityPy/AssetRipper, preserving Sprite rect/pivot/packing metadata and source Texture2D references.
- DE MAP extraction package was produced: 173 unchanged MAP payloads, ZIP 92,868,364 bytes, SHA-256 5d4bd54ed5e00b43741ea69586ff1555fd7812f99afbbeb08253680c9574e8c6. This is a research/source package only; no map was promoted into runtime and no compatibility gate closed.
- Per-resource disposition: DE MAP = OFFLINE_CONVERT/candidate pending full required-section and mission/object semantic validation; DE native GM1 = REJECT (not present in the supplied archive and not the native DE asset model); DE Unity Texture2D atlases = OFFLINE_CONVERT candidate only after extraction, sprite metadata recovery, pixel-oracle comparison and Xenos budget checks; HD GM1 remains the current fallback.
- Exact missing source for the next extraction stage: full installed Stronghold 1 Definitive Edition_Data directory, especially resources.assets + resources.assets.resS, globalgamemanagers.assets + .resS, and relevant sharedassets*.assets + .resS. No Unity runtime/code port is authorized; extract textures and metadata only. No code/assets changed in the game repository and no release gate closed.


## 2026-12-06 — DE primary BC7 atlas sidecar recovered; 19/19 pixel decodes PASS

- The 20-volume `ARHIVE/resources.assets.part01.rar` … `part20.rar` RAR5 set passed full 7-Zip CRC testing and extracted exactly one file: `resources.assets.resS`, 1,141,102,800 bytes, SHA-256 `b1be1f22cf61a5a1e0a8b7c33d41ad0ab57dba5c5e54f8b1d29581dc3bec9b69`.
- DE full-resource audit run `47630127213` completed SUCCESS on source commit `0c647c1904f5eeb9f830decae3b1ca56569b8f50`. UnityPy 1.25.4 parsed 4 `.assets`, 3 `.resS`, 153 Texture2D, 83,203 Sprite and 765 AudioClip objects. All 83,203 Sprite records parsed without errors and all non-null local texture references resolved.
- All 19 main 4K/8K BC7 atlas Texture2D payloads decoded successfully. Their ranges total 1,140,850,688 bytes, are all within the sidecar, have zero overlaps and 252,112 bytes of prefix/alignment gaps. Report SHA-256 `5d4adbbebf193a170b38e38ca73f81ae2e7eb99cb0ff0d40e030c4b63845a16e`; metadata/log artifact `15978999871`, 7,474,211 bytes, ZIP SHA-256 `521944bd58b931725ad94b42b831b04c3c16675471dc6439c7b4748a78c58f47`.
- Reconfirmed the Sprite suffix candidates: `tile_land8` 512/512, `tile_chevrons` 512/512 and `tile_goods` 1,032/1,032 contiguous 1-based suffixes. `tile_sea8`, `tile_cliffs` and `tile_land3` remain partial/expanded relative to legacy GM1 record ranges. No pixel-to-GM1 crosswalk has yet been accepted.
- The 765 DE AudioClip ranges validated and extracted to WAV with zero errors (76,130,512 bytes; 1,119.345785 seconds); this is still not a full campaign soundtrack and is not runtime-wired.
- `ARHIVE/Resources.rar` was also RAR5-tested and extracted (Unity built-in resource files). It is now registered as `DE_BUILTIN_RESOURCES`; source-lock run `47630717353` passed. The 72 multipart source volumes plus this one-file archive are source inputs only and remain excluded from release packages.
- Added deterministic Sprite crop export to `audit_de_unity_assets.py` for `tile_land8`, `tile_chevrons`, `tile_goods`, `tile_sea8`, `tile_cliffs` and `tile_land3`. Follow-up run `47630649511` is processing the PNG crop/metadata artifact for visual and pixel/geometry crosswalk work.
- No DE art was promoted into the runtime. No gameplay/release gate was closed. The earlier "missing resources.assets.resS" checkpoint is superseded by this verified extraction/decode result.


## 11. DE Sprite crop export and index-candidate audit — 2026-12-06

The follow-up DE Unity audit completed successfully in GitHub Actions run `47630963482` (job `146023157709`, source commit `e00c18154e7f1ffa300d3a696a1bd1a0765b9a48`). The classifier unit test, all three RAR5 integrity checks, extraction, UnityPy scan, primary BC7 decode, Sprite/GM1 candidate report and artifact upload all passed.

- Exported **2,056/2,056 Sprite PNG crops**, zero errors: `tile_land8` 512, `tile_chevrons` 512, `tile_goods` 1,032. Total PNG payload: 17,364,048 bytes. Crops are research artifacts only and are not committed to the source repository or runtime.
- Artifact ID `15979359637`, 25,480,116 bytes, SHA-256 `29806c0ca6a5a52bac34abe94aa9018e70264c797eada0f52f364de255907821`. Included report JSON (135,163,145 bytes; SHA-256 `65c5c8f85c55e5422943a689c8c7776f4114cf91b6184d4e0bfda36825c7fa8e`), candidate index JSON (9,241 bytes; SHA-256 `a5850b8bcb82dcbfd1221526916631e70238c82afcf3af6e50a9f313b0e6a354`) and Sprite crop manifest (2,064,977 bytes; SHA-256 `ebb690af60fddb5e530f87b01b72647a0c32028e76f83e9d5c94490bced85ba3`).
- The numeric classifier confirms exact contiguous 1-based suffix coverage for three groups: `tile_land8` 512/512 → candidate GM1 range 0–511; `tile_chevrons` 512/512 → 512–1023; `tile_goods` 1,032/1,032 → 6215–7246. All remain `INDEX_CANDIDATE_NOT_PROVEN`; suffix count equality is not proof of per-record mapping.
- Partial/expanded groups remain non-direct: `tile_sea8` 1,159 sprites vs 1,060 legacy records (705 expected suffixes missing; 804 outside the expected range); `tile_cliffs` 65 vs 49 (1 missing; 17 outside); `tile_land3` 195 vs 315 (120 missing).
- The selected crops include exact Unity Sprite rect, pivot, offset, atlas rect offset, UV transform, Texture2D name, PNG dimensions and RGBA hashes. This metadata is required to derive the correct geometry transform; no SpriteAtlas pointer or alpha-texture pointer is assumed where Unity metadata reports null.
- Preliminary same-index nearest-neighbor/crop probing against the existing 512-record HD `tile_land8.gm1` oracle did **not** validate direct pixel identity. This limited probe is not a semantic rejection: the DE Sprite crops are 64×37–41 with their own pivots/offsets, while the HD GM1 oracle images are 30×16–18 with tile offsets. A proper geometry-aware per-record crosswalk is still required.
- HD GM1 remains the runtime fallback. DE Sprite groups are `OFFLINE_CONVERT_CANDIDATE_PENDING_GEOMETRY_AWARE_PIXEL_AND_MAP_SEMANTIC_CROSSWALK`; no DE art has been promoted. G2/G3/G6 and all gameplay/release gates remain open.

The earlier crop-export follow-up reference to run `47630649511` is superseded: that attempt failed on a YAML folded-command invocation; the corrected workflow run `47630963482` is the successful artifact-producing run.


## 2026-12-06 — DE MAP section-1002 global-ID crosswalk PASS

- Independently decoded section 1002 from all 173 DE MAPs in `Stronghold_DE_MAPs_only.zip` (SHA-256 `5d4bd54ed5e00b43741ea69586ff1555fd7812f99afbbeb08253680c9574e8c6`). Result: 173/173 pass decompression and CRC; 13,909,200 uint16 cells; 1,000 unique values including zero; range 0–6,421; zero unmapped values.
- All values map into the six HD GM1 global-ID domains. Unique IDs/cells: tile_land8 62 / 4,908,086; tile_chevrons 512 / 3,487,652; tile_sea8 349 / 821,206; tile_cliffs 31 / 4,587,938; tile_land3 15 / 20; tile_goods 31 / 104,298.
- Probe provenance: `map_corpus_probe` SHA-256 `133d7e39b1774b26dcded459da232603fe872aab664378510d83e933343e6180`, artifact `15975665129`, source commit `8d1481867fca814a2f77345b9cb13b5f9b93f9d6`; synthetic regression test PASS. Per-map JSON report: 88,191 bytes, SHA-256 `89ff11ac1829fe84911b52ab20e60abc5e3e9033d691e6d58e356692e5cdd8ec`.
- This confirms the DE MAP global-ID ranges, not the Unity Sprite suffix-to-GM1 local-record mapping. Sprite groups remain unproven index candidates; geometry-aware pixel/semantic crosswalk is still required. No runtime promotion and no gameplay/release gate closure.

## 12. HD GM1 pixel-crosswalk audit — 2026-12-06 — SUCCESS

- Corrected the first CI attempt's missing NumPy dependency. Run `47632061445` failed before extraction; run `47632258767` then completed SUCCESS with all 13 audit steps passing.
- The run tested all four source RAR sets, extracted the DE Unity data and the HD archive's 180 `.gm1` files, parsed the DE Unity assets, decoded all 19 primary BC7 atlases, exported all 3,475 selected DE Sprite crops, and ran the HD GM1 comparison. Temporary crops and raw GM1 records were removed before artifact upload.
- Artifact ID `15979594369`, 7,983,448 bytes, SHA-256 `38daeca7452a6c1fc130e79ad5c171a425840eec773e48d393721412953d2cc4`. Crosswalk JSON: 379,909 bytes, SHA-256 `b98e01e49340cf0542ab95dc28087b6a59e691f056caf61c8f8dbc3a2a22446b`. Artifact contains metadata, hashes, comparison metrics and RAR logs only; no raw HD GM1 payloads or DE crop payloads.
- Verified HD GM1 inputs:
  - `tile_land8.gm1`: 366,384 bytes, SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`, type 3, 512 records.
  - `tile_chevrons.gm1`: 509,016 bytes, SHA-256 `3922f7240d20eabf79153563d92275a191595841d2ab204a6cb3926c5dab113a`, type 5, 512 records.
  - `tile_goods.gm1`: 1,053,252 bytes, SHA-256 `098e1a60834da0d6aa8e838009f67d94fde73bc38a587cea67bb2e7d8f0bc4b7`, type 3, 1,032 records.
- `tile_land8`: same-index RGBA MAE 34.25 vs 39.88 mean shuffled baseline (14.1% better); fitted global candidate transform is crop x=3,y=4,width60 followed by 2× downscale to 30px. Alpha IoU mean 0.751. Exact RGBA matches: 0/512.
- `tile_chevrons`: same-index RGBA MAE 46.60 vs 53.56 mean shuffled baseline (13.0% better). All 32 deterministic random permutations scored worse (empirical p≈0.0303). Alpha IoU mean 0.662. Exact RGBA matches: 0/512. Best simple orientation varies across records.
- These results support a **statistical index-order signal** for `tile_land8` and `tile_chevrons`, not an accepted runtime global-ID crosswalk. Pixel differences, scaling, pivot/offset semantics and actual MAP scene rendering remain unresolved.
- `tile_goods`: all 1,032 DE Sprites and GM1 records are present, but the GM1 resource is multipart (258 roots); individual-part/group composition has not yet been pixel-audited.
- No DE art was promoted into the runtime. HD GM1 remains fallback. G2/G3/G6 and all gameplay/release gates remain open.


## 13. Per-record DE/HD GM1 geometry probe — 2026-12-06 — SHELL FIX COMMITTED, CI RERUNNING

- Added `compare_de_sprites_to_hd_gm1.py`, its synthetic geometry regression test, and `export_gm1_sprite_probe.c`. The probe compares 2,056 DE Sprite crops against 2,056 HD GM1 records across `tile_land8`, `tile_chevrons`, and `tile_goods`.
- The validated `dump_c_tiles` output remains the `tile_land8` pixel oracle (base diamond plus TGX overlay); a metadata companion preserves type, dimensions, offsets, part/parts, tile offset, direction, horizontal offset and part width. `tile_chevrons` uses type-5 ARGB1555 decode. `tile_goods` is exported as individual type-3 overlay parts; full 258-root multipart composition is not yet implemented.
- The C exporters completed successfully in run `47633366954`: 512 `tile_land8`, 512 `tile_chevrons`, and 1,032 `tile_goods` records were exported. The geometry comparison then failed because the workflow command contained doubled backslashes, so Python received none of the required arguments.
- CI failures and corrections:
  - `47633020906` and `47633051336`: GCC `-Werror=misleading-indentation` in `export_gm1_sprite_probe.c`; corrected in `60919bd2558ab95a2546a96b76a47baeebf8c5d7`.
  - `47633051321`: escaped Bash array expansion in the focused workflow; corrected in `a1e3fc90caa5923dbcaf0b2ca8a0989effba7131`.
  - Tile-land8 C manifest uses `index`, not `record`; corrected in `55c7c65b9a71ed84c04e7585acd7690144ba7f69`.
  - Geometry probe command line continuations were doubled; replaced with single-line invocations in full workflow commit `3a9ee27277966e0e029146fc15bbe05be658c395` and focused workflow commit `539ca91aae184bcd3527191025cdb171e61dd028`.
- Corrected runs: full resource audit `47633795488` is IN_PROGRESS; focused crosswalk `47633808743` is PENDING. The per-record report has not yet been accepted.
- No DE assets are promoted. HD GM1 remains fallback; G2/G3/G6 and all gameplay/release gates remain open.


## 2026-12-06 — Expanded HD source-media audit v2 and PE-to-Miles coverage

- Re-verified the expanded 23-volume `ARHIVE/Stronghold HD.part01.rar` … `part23.rar` source set: 561,339,346 stored bytes; RAR5 test and extraction PASS; 2,913 files / 815,099,160 bytes.
- Audit v2 corrected the prior speech-directory count: **1,251** `fx/speech/*.wav` files / 224,572,082 bytes, plus 682 other FX WAV files / 17,436,292 bytes, totals 1,933. Every WAV header is valid RIFF/WAVE; language and event mapping are still not proven.
- 41 RAW files / 301,611,820 bytes are present. The exact PE has 45 unique RAW name references; all 41 supplied files are referenced and four are absent: `demopiece 22k.raw`, `german_easter1.raw`, `stainedglass3.raw`, `strhld2_22k.raw`.
- Static source callsite: HD guest function `0x00467A80` invokes `AIL_open_stream` at `0x00467BE0` with HDIGDRIVER from `[EBX+0x04]`, filename from the caller argument at `[ESP+0x14]`, and `stream_mem=0`; it later sets stream volume, loop count and starts the stream. No sample format is set explicitly in this path. RAW encoding is therefore **not proven** and must not be guessed as PCM.
- 95 BIK files / 74,163,216 bytes pass ffprobe 95/95 (485.724958 sec total); 41 contain Bink Audio RDFT (22,050 Hz; 36 stereo/5 mono), 54 are video-only. The exact PE contains 221 unique BIK name references; complete per-name coverage remains open.
- Artifact v2: run `47632881547`, artifact `15980521790`, ZIP 336,764 bytes, SHA-256 `3b5e89260c0d973aed8d067887f95c8ef81b37d477c7f7aad9b43a396ccda025`; audit JSON SHA-256 `fe93f7014d412ec3fb2a05e6359099b10f576321b39627b30c5aedda8aedb130`; Miles sidecar SHA-256 `49aabfc99fbd3be21c01431a46a5de5259012db2abbf7c003d9dcbef76c1388a`. Artifact is metadata/logs only; no game payload uploaded.
- Local staging tool `tools/release/stage_hd_owner_media.py` validates exact source hashes and safe target paths. This checkpoint did not stage audio/video into the runtime or package any media. G6 remains open.
- AUTO-FIX status: current main contains the intentional media audit dependencies in `paths.yaml` and the Fast Track smoke sparse checkout. The prior completed Fast Track run `47633531237` stopped at checkout-manifest verification before XSDK; no XEX was emitted in that run. Current HEAD CI runs: Stronghold Xbox 360 Fast Track 47634165467 in_progress.
- DE geometry probe: previous full audit `47633366954` failed before geometry comparison because the workflow passed malformed shell continuation/CLI flags; current `de-full-resource-audit.yml` has a single-line corrected invocation. No DE Sprite family is promoted; HD GM1 remains fallback pending pixel/semantic evidence.
- No gameplay/release gate closed. G1 remains partial; G2/G4/G5/G7–G12 remain open, G3 partial, and G6 pending.


## 2026-12-06 — Documentation checksum typo correction

- Corrected the SHA-256 displayed for the smaller Library `Stronghold HD.rar` in the superseding media-source note. The authoritative SHA-256 is `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`.
- No source asset, runtime code, XEX or gate state changed. G6 remains pending.


## 2026-12-06 — Gate-A XEX2 rebuild, Xenia diagnostic result and public-repository security guard

### Verified XEX2 build (Fast Track #4613)

- Fast Track run `47634450690`, source commit `f4b7375a30aed30ec4d14bf41d0c7cff745b5c96`, completed SUCCESS.
- Host tests, `-fanalyzer`, R101, pinned XSDK build and XEX2 retail check all PASS. Host test log: 7 tests, all PASS.
- `StrongholdHD.xex`: 815,104 bytes; SHA-256 `aada7e5e6286b50f6b348d1c9b5aacddfef9247308f8601e8fb00b1a126e3224`; Title ID `0x53545250`; 2 import libraries / 3 PE sections. R101: 84 XEX imports, zero NAND/flash references. XEX inspection and the extracted build archive agree byte-for-byte.
- Build artifact `15980912547`, ZIP 357,141 bytes, SHA-256 `a373e630e67fddf166c7b0d91400373fef18348be5e7b0b7bd3a677bdfc43c67`.
- Normalized XEX artifact `15981107620`, ZIP 347,186 bytes, SHA-256 `4e432e32a770edc88b754eb34e2910c57d199ce0d1b2e9868f3b3b99f9bf8932`.
- Staged distribution artifact `15981665596`, ZIP 351,547 bytes, SHA-256 `17416e6c3b655d523bdb98f032b8df057ca705f06cc883a0f6d2582d5c86b640`. Its nested `StrongholdHD-XEX2-FreeBoot.zip` SHA-256 is `e33f816878a7efde3ca2666a673eb713c06e6a54a8d72120dccf10c301a718de`; extracted inventory contains exactly one `StrongholdHD/StrongholdHD.xex` (815,104 bytes), plus README, changelog and checksum manifest. It includes no original game data and is explicitly pre-N CI staging, not v1.0 or a complete playable game.

### Xenia result (same exact XEX hash)

- Xenia Canary pinned revision `60622f4`; run `47634450690`, Xenia artifact `15981332884`, 28,153 bytes, ZIP SHA-256 `3494c8b50bfd6013bf45a1a4c3f74f79f30555955368caf7292886105a1ed0a3`.
- Exact XEX remained active 15 seconds, no recognized fatal marker. Capture 1280×720; measured client viewport 1280×694, non-black ratio 100%, **2 unique colors**. Screenshot SHA-256 `925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33`.
- Visual verdict `NONBLACK_FRAME_UNVERIFIED`. The frame shows only the diagnostic asset-probe HUD: `CORE DATA 0/5`, `MLB MISSING`, `TEX MISSING`, `IMAGE NOT FOUND`. It is not the original Stronghold menu, map or gameplay. No G4/G5/G7/G11 closure is permitted.

### Release lock and security guard

- Release-Lock job `146035554245` completed successfully as a ledger validation: `1/11` ledger gates closed; G1–G9 contour incomplete; `final_release_authorized=false`. v1.0 and diagnostic pre-N publication jobs were SKIPPED in this run.
- Repository remains PUBLIC. Existing pre-N diagnostic prerelease remains exposed; it is not the playable JTAG release.
- Security commit `cce94e95436424a1ee548d9dba222f7a4b1f2f49` adds fail-closed workflow conditions: XEX artifact upload, Xenia Canary and PREP-RELEASE are private-repository-only; G3 reference also requires private repository plus private asset mount.
- Follow-up run `47634815356` on security commit `cce94e9` completed SUCCESS: source archive lock, host smoke and Gate-A all PASS; XEX upload, Xenia, PREP-RELEASE, Release-Lock and publication jobs were SKIPPED by the public-repository guard. The XEX build output hash in that run matches the previously verified `aada7e5e...` binary; no XEX/private payload artifact was uploaded from this run.
- No current gate closure, no original game-loop execution, no audio/video runtime integration, no physical Freeboot/RGH test, no JTAG/GOD release. G1 remains partial, G3 partial, G6 pending, others pending.


## 2026-12-06 — Fast Track #4615 verification on current main

- Verified branch head `be4f553dff64544500edb49d56de1eaa288b91a4` and repository visibility `public`.
- Fast Track run `47635183072` completed SUCCESS. Owner archive lock verified all 73 pinned RAR volume identities; smoke-first passed; Gate-A host tests, static analysis, R101 and XSDK XEX2 build passed.
- XEX artifact upload was skipped by the private-repository guard. Gate-B and G3 were skipped because private source assets are not mounted; Xenia, PREP-RELEASE, Release-Lock and both publication jobs were skipped by the public-repository guard.
- Run produced no artifacts. It does not provide a fresh XEX hash artifact, runtime/Xenia evidence, or any media payload. The previously audited XEX remains diagnostic-only and not a playable Stronghold build.
- STATE.json now records this exact run and its skip reasons. No gate was closed; release authorization remains false.


## 2026-12-06 — Final-release publication request assessed; release remains blocked

- User requested uploading the boot XEX and all remaining files as a finished release.
- Re-checked the current repository and the SEH implementation. The existing `win32_seh` code is a bounded, read-only FS:[0] registration-chain walker; it does not implement `RaiseException`, `RtlUnwind`, handler search/disposition, scope-table interpretation, or the unwind phase.
- The exact-PE audit documents two `RaiseException` callsites and three calls through the `RtlUnwind` thunk. Returning success from stubs would skip required guest control flow and is not acceptable.
- Current XEX evidence remains diagnostic-only: its Xenia frame was a two-colour asset-probe HUD with core data 0/5, not the original game menu/map/gameplay. The last Release-Lock evidence remains 1/11 gates closed and `final_release_authorized=false`.
- Repository remains public. No attempt was made to bypass the private-only upload/Xenia/release guard or expose proprietary game code/assets. No XEX, media payload, release tag or “finished” release was published.
- STATE.json records this decision and the concrete G4 work still required. No gate was closed.

## 2026-12-06 — W05 SEH runtime attachment audit / Fast Track #4619

- Verified current `main`: `52a95d013eb9422d05867204b3303f703c7cdda8`.
- Fast Track #4619 / run `47636185264`: SUCCESS overall. Source archive lock (73 volumes), Smoke First, Gate-A host tests, `-fanalyzer`, R101, and XSDK/XEX2 build passed. Gate-B, G3, Xenia, PREP-RELEASE, publication, and Release-Lock jobs were skipped by the public-repository guard. No artifacts were created; no gates closed.
- Corrected an earlier SEH assumption after direct source inspection: `xbox360/win32_hle_runtime.c` already allocates and initializes one guest NT_TIB page, writes `ExceptionList=0xFFFFFFFF` and `Self`, and `stronghold_win32_hle_runtime_attach_cpu` assigns `cpu->fs_base` to that TIB. `xbox360/tests/test_win32_hle_runtime.c` verifies the TIB fields, FS-relative access, and address-space reservation.
- TIB `StackBase`/`StackLimit` remain zero deliberately because the runtime has not established verified guest stack ownership. This is a real existing infrastructure capability, not a complete SEH implementation.
- `RaiseException` and `RtlUnwind` remain unresolved. The registration walker remains read-only; handler search, disposition execution, MSVC scope-table interpretation, exception/context construction, unwind restoration, nested-frame semantics, and exact-PE runtime tests remain open.
- No XEX artifact was uploaded; no playable release was published; G4 remains OPEN.

## 2026-12-06 — DE→HD GM1 geometry-audit crash fixed

- Inspected failed runs `47633795488` and `47633808743`. Both reached geometry comparison and failed because the tile-land8 branch expected CSV field `index`.
- Actual `dump_c_tiles` output header is `record,width,height,rgba_bytes`; filenames are `c_group_0000.rgba` through `c_group_0511.rgba`. This was a schema mismatch, not a GM1 decode or sprite-pixel failure.
- Added `normalize_tile_land8_manifest`: requires `record`, validates numeric sequential order from 0, maps each record to `c_group_%04d.rgba`, and fails closed on schema/order drift.
- Added regression coverage for valid first/last record mapping and rejection of out-of-order records.
- Commits: `b30e8c2`, `b2e4469`, `9571164`, `543de5f`.
- CI triggered from initial fix commit: DE full audit `47636612133`, Fast Track `47636612152`, focused DE→HD crosswalk `47636612216`. These runs were in progress/pending at checkpoint and do not test the final helper/test-hardening commits. Exact-HEAD CI confirmation remains outstanding.
- No resource mapping was accepted, no assets were promoted to runtime, and no gate was closed. This is a research-pipeline reliability fix only.


## 2026-12-06 — DE→HD GM1 crosswalk test fixture newline defect fixed

- Inspected failed DE full resource audit run 47636650733 and its job log. The classifier test passed; the HD GM1 comparison test failed before archive extraction or pixel comparison.
- Root cause: `tools/tests/test_compare_de_sprites_to_hd_gm1.py` wrote literal backslash+n sequences into the temporary CSV instead of newline characters. `csv.DictReader` therefore did not receive the expected `record` header/rows; the normalizer was not at fault.
- Applied minimal test-only correction: CSV fixture now uses actual Python newline escapes. Production comparison code and runtime sources were not changed.
- Fix commit: `395c6d2004bac436d094db7bc0d6ede7fcc3af5b`; updated test blob SHA: `de6b155a961fc588da904a1ef96a56c43aa680ec`.
- Verification boundary: the GitHub connector returned no push workflow runs for this commit at journal time. The corrected test is NOT yet CI-verified; DE archive extraction, sprite export and pixel crosswalk remain unrun after the fix. No gameplay/release gate closed.
- Next: verify CI on the exact fix commit, then continue with the actual SEH runtime blocker. Do not treat this fixture repair as game progress or a gate closure.


## 2026-12-06 — GM1 regression fixture completed to the full 512-record contract

- Re-inspected exact CI logs from runs `47637104623` and `47637104638`. Both failed before archive extraction or pixel comparison at the same regression fixture.
- The first newline-only correction in commit `395c6d2` exposed the second fixture defect: only records 0 and 511 were supplied, while the production normalizer correctly requires sequential record order beginning at 0. The failure was `record order mismatch: 511 != 1`.
- Updated `tools/tests/test_compare_de_sprites_to_hd_gm1.py` to generate all 512 rows (0..511) using real Python newline escapes. The test checks full row count, first/last generated filenames, PASS status, and a fail-closed out-of-order input.
- Production `compare_de_sprites_to_hd_gm1.py` was not changed; its contiguous-order validation remains intact.
- Fix commit: `b2f7f7e56e12066ca38da76fc17b3b923b3781d2`; test blob SHA: `09909026979538f01244d7eb08334d6f397abaa8`.
- Exact-commit CI currently: focused crosswalk `47637653023` pending/no jobs returned; Fast Track `47637653036` in progress; DE full resource audit `47637653054` in progress (job `146044439911`). Artifacts not yet available. The fix is source-verified but not yet CI-verified.
- Fast Track on the previous test-failing commit `395c6d2` had a successful Gate-A build: XEX2 `StrongholdHD.xex`, 815,104 bytes, SHA-256 `aada7e5e6286b50f6b348d1c9b5aacddfef9247308f8601e8fb00b1a126e3224`; host tests, static analysis, R101 and XSDK build passed. That binary is not accepted as playable.
- Re-audited SEH sources: `xbox360/win32_seh.c` only snapshots/validates the FS:[0] registration chain; it does not dispatch handlers or unwind. `win32_hle_registry.c` does not register `RaiseException` or `RtlUnwind`. `pe32_bootstrap.c` leaves `execution_ready=false` until the entry-point function is registered (the experimental generated startup slice is absent from the production build).
- G4 remains OPEN; no original game main/menu/map execution is proven. No runtime or release gate was closed.


## 2026-12-06 — Experimental Xenon startup-slice build path corrected

- Source inspection found that the four-function PCRecomp startup slice is present in `xbox360/stronghold_hd_startup_slice.c`, but the production Fast Track CMake command leaves `STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE=OFF`; the standard `StrongholdHD.xex` therefore does not compile or register those functions.
- Found a second build defect: the optional CMake branch searched for `recomp_pcrecomp_abi_guestmem.h` under `xbox360/`, while the actual pinned header is `tools/experimental/pcrecomp_abi/recomp_pcrecomp_abi_guestmem.h`. Enabling the option would fail at configure time.
- Fixed the CMake existence check and added the actual ABI include directory conditionally to every target that shares the experimental startup sources. Default production configuration remains unchanged (option OFF).
- Added an isolated Fast Track XSDK build of the four-function startup slice using the option ON. It checks XEX2 magic and deletes the experimental output; it does not replace, package, or publish the production XEX.
- Fixed the new workflow shell continuations before CI execution. Commits: CMake `b50c3ba9e6129a7bc98f0e336a28dd7ce07bb55f`; workflow initial `faf7b43f2c61b18c7700030ab852f1f4e3795224`; shell correction `7bd9c52e8d7c92e72acf67ad58d51e394166b967`.
- Exact-head Fast Track run for `7bd9c52e`: `47638075105`, pending at checkpoint. The experimental XSDK compile is NOT yet verified.
- Corrected `docs/STRONGHOLD_HD_STARTUP_SLICE_PRODUCTION_REGISTRATION_2026-12-06.md`: it now explicitly says the four functions are not in the default production XEX and that `execution_ready` remains false.
- The four-function slice is not the 1,411-function call closure. The remaining 619 indirect CALL sites, unresolved audio/video/HLE imports and full SEH are still blockers. No G4 or release gate closed.


## 2026-12-06 — Full GM1 TYPE_TILE component audit reconciled; TIB stack bounds verified

### GM1 pixel crosswalk and metadata report

- Corrected `tools/research/export_gm1_sprite_probe.c` so TYPE_TILE records export the complete per-record component: 512-byte RGB555 base diamond prefix plus the RLE overlay. The output manifest stores decoded canvas dimensions, including `tile_offset_y`.
- The full DE resource audit `47638978114` successfully compared 1,032 `tile_goods` records. Mean alpha IoU is 0.947405; 1,032/1,032 are >=0.80 and 965/1,032 are >=0.90. The 258 groups of four records pass contiguous part metadata validation. The DE Sprite/group association remains `CANDIDATE_ORDER_ONLY_NOT_PROVEN`; no global ID mapping was accepted.
- The detailed geometry report also records `tile_land8` mean IoU 0.871471 (512/512 >=0.80; 434 >=0.85) and `tile_chevrons` mean IoU 0.737327 (0/512 >=0.80). No direct replacement or runtime promotion follows from these geometric scores.
- The first audit artifact contained a stale summary row for tile_goods. Added `tools/research/merge_gm1_component_probe.py`, its fail-closed regression test, and a workflow merge step. The merge validates source GM1 SHA-256, 1,032 sequential per-record rows, 258 four-part groups, metric ranges, and the non-promotion policy.
- DE full resource audit run `47639740142` completed SUCCESS. Merge test output: `PASS: GM1 component report merge validation and non-promotion policy`. Final metadata-only artifact: `15983697222`, 8,418,231 bytes, ZIP SHA-256 `95be2862258a6d37335c9a61807adf48dd709d9a7e5996c2f23b1cb3d25f9bb2`. The summary JSON now states `PER_RECORD_BASE_PLUS_OVERLAY_PIXEL_AUDIT_COMPLETE_NOT_RUNTIME_ACCEPTED`, with `runtime_promotion=false` and `release_promotion=false`. The artifact contains metadata, reports, manifests and logs, not extracted PNG or raw game asset payloads.

### TIB stack metadata and SEH boundary

- Added `stronghold_win32_hle_runtime_set_stack_bounds`; it writes the verified main-thread stack range to NT_TIB StackBase/StackLimit at offsets 0x04/0x08, checks page alignment and guest-memory coverage, and rejects a conflicting second range.
- PE bootstrap publishes its already-reserved stack `[0x03000000, 0x03100000)`. Runtime and bootstrap host tests verify the TIB fields and ESP range.
- The SEH registration-chain walker now requires valid TIB bounds and CPU ESP inside the stack, and rejects mapped-but-out-of-stack records. Regression tests also cover missing bounds, malformed metadata, overlap, cycles and depth limits.
- Corrected the runtime test's synthetic stack to `[0x01000000, 0x01100000)` and moved its ESP values into that range (commit `7ea6023a4ba81772142d9b33dc11240679de2534`).
- Fast Track run `47639740090` completed SUCCESS on commit `7ef839108bc15e1f4b84d64b3a03807e47ba689d`: host test suite, `-fanalyzer`, R101, standard XSDK/XEX2 build, and the isolated experimental startup-slice XSDK compile all passed.
- Standard XEX2: `StrongholdHD.xex`, 819,200 bytes, Title ID `0x53545250`, SHA-256 `f60edde2ec518de9f3fc1a582eea5f1df3e2691cd36546e740d01f2aa05678a0`.
- Experimental four-function startup slice XEX2: 860,160 bytes, SHA-256 `5bd404bf7381287bc475e5f4e58a0fd01147639fb8c5af1b12b1f806c8d9508e`; its separate scratch output was removed after inspection. The default production build still keeps `STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE=OFF`.

### Actual entrypoint and release boundary

- Direct source inspection of `xbox360/main.c` shows the current XEX `main()` opens the GPU/text subsystem, runs `stronghold_asset_probe()`, and enters the native diagnostic/asset renderer. It does not call `stronghold_pe32_bootstrap_load()` or dispatch the original PE entry/WinMain.
- The four-function PCRecomp slice remains experimental and incomplete. The direct-call closure is a lower bound of 1,411 functions with 619 indirect CALL sites; unresolved imports include RaiseException and Bink/Miles/SHFOLDER services.
- The SEH implementation is still groundwork: TIB/FS attachment and bounded registration-chain inspection exist, but EXCEPTION_RECORD/CONTEXT construction, handler search/invocation, MSVC scope-table interpretation, nested-frame semantics, RtlUnwind and RaiseException dispatch are not implemented. Both imports remain unbound.
- Gate-A is green. Gate-B, G3, Xenia Canary, original PE main/menu/map execution and all gameplay/release gates remain open or skipped. No playable release is claimed or published.


## 2026-12-06 — W05: Windows x86 exception-state guest ABI materializer added

- Added `stronghold_win32_seh_materialize_exception_state` in `xbox360/win32_seh.c`.
- It serializes the x86 Windows `EXCEPTION_RECORD` (80 bytes / 0x50) and 32-bit `CONTEXT` (716 bytes / 0x2CC) into caller-provided guest addresses. The exception record supports up to 15 DWORD parameters. The CONTEXT advertises only `CONTEXT_i386 | CONTEXT_CONTROL | CONTEXT_INTEGER | CONTEXT_SEGMENTS` (`0x00010007`); debug and floating/extended state are zero and are not claimed.
- The writer validates 4-byte alignment, full guest-memory coverage, nested-record mapping, parameter count and record/context non-overlap before writing. `ExceptionAddress` is supplied explicitly: it cannot be safely inferred from the post-CALL EIP alone.
- Added exact field-mapping and fail-closed regression cases to `xbox360/tests/test_win32_seh.c`; wired this test into mandatory `tools/tests/run_hle_host_tests.sh`.
- Windows ABI references: Microsoft Learn [x86 CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context-r2) and [EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record). The x86 CONTEXT sequence includes the 112-byte FLOATING_SAVE_AREA and 512-byte ExtendedRegisters tail; those areas are not advertised by this CPU snapshot.
- Exact-code Fast Track run `47643074880` (#4674) is pending at checkpoint. No test pass is claimed until that run completes.
- This is state serialization only. It does not allocate these objects, execute a handler, parse MSVC scope tables, implement search/disposition, perform `RtlUnwind`, restore the guest stack/registers, or bind either import. G4 remains OPEN; no gate closed.

### Latest predecessor Fast Track baseline

- Fast Track run `47640260356` (#4670), source commit `a99762926c0b599bf82e026d8bc749f711d85b32`, completed SUCCESS: 73-volume source archive lock, Smoke First, host tests, `-fanalyzer`, R101 and XSDK/XEX2 build passed.
- Standard `StrongholdHD.xex`: 819,200 bytes, Title ID `0x53545250`, SHA-256 `f60edde2ec518de9f3fc1a582eea5f1df3e2691cd36546e740d01f2aa05678a0`. Experimental four-function startup slice also compiled (860,160 bytes; SHA-256 `5bd404bf7381287bc475e5f4e58a0fd01147639fb8c5af1b12b1f806c8d9508e`) but remains opt-in and was not the production XEX.
- No workflow artifacts were produced. Gate-B, G3, Xenia and release/publication jobs were skipped by the public/private-asset guards. This predecessor run does not test the newly added exception serializer.


## 2026-12-06 — Current HEAD sync: EH3 audit + Fast Track #4805

- Main HEAD is `669a88dc6c58cc5342ea51db69527ed2417847bb`.
- EH3 audit run `47651839039` (audit #15) passed on this exact HEAD. The locked `Stronghold.exe` SHA-256 remains `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Verified EH3 metadata: 47 FuncInfo magic hits, 40 valid FuncInfo records, 40 byte-verified frame-handler stubs, 60 unwind actions, 5 catch-handler entries, 3 tail-jump targets; 109 total exact seed records.
- Fast Track #4805 run `47651839058` passed owner archive lock, Smoke First, host tests, `-fanalyzer`, R101 and XSDK/XEX2 build.
- Current standard XEX2: `StrongholdHD.xex`, 835,584 bytes, Title ID `0x53545250`, SHA-256 `28d065710a9d29ccbe5c44f78cc32d1e6c4a3f325642496c6053d57e3dc761e2`.
- Experimental startup-slice build: 880,640 bytes, SHA-256 `9365598b548384950eee819fe96ecf675cacb1ecd6ecf3c239c47008205ea80d`; still compile-only/experimental.
- The current public-repository security guard still skips XEX upload, Xenia, release preparation and publication. There is no workflow artifact for the exact current HEAD, so no current XEX download link is claimed.
- `RaiseException` and `RtlUnwind` are now registered and dispatched through the guest SEH implementation; G4 is therefore **partial/open**, not an unresolved-import blocker. Exact original-PE startup and gameplay remain unverified.
- Next technical gate: exact 109-record EH3 seed closure and exact-PE startup at entrypoint `0x005394D4`, fail-closed on missing lifted targets.


## 2026-12-06 — PCRecomp final-instruction AUTO-FIX checkpoint

- Direct-call closure run 47654682254 reached 1,559 reachable functions / 1,557 zero-TODO / 2 TODO / 0 translation exceptions. The two blocking functions were isolated to three instruction classes: fimul dword ptr [esp+0x20] at 0x004035D0, plus sti and two insb instructions at 0x00536990.
- Applied minimal semantic fixes:
  - xbox360/x87.c and xbox360/x87.h: added stronghold_x87_fiarith_m32() for signed 32-bit integer x87 memory arithmetic; fimul now maps to STRONGHOLD_X87_OP_MUL rather than a float-memory approximation.
  - third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py: added fimul translation and explicit sti/cli IF-bit handling.
  - xbox360/recomp_cpu.c and xbox360/recomp_cpu.h: added stronghold_x86_insb() as an explicit fail-closed unsupported-I/O primitive with status 0xC0E90001; no fabricated input byte or silent no-op.
  - xbox360/tests/test_x87.c: added signed integer multiply coverage for positive/negative operands and memory-fault behavior.
- Fresh closure workflow 47655668372 is pending against workflow commit d64b076d29e92416dd80db999b339f4ceef15618. No G3/G4 gate is closed until the fresh report proves zero TODO and the isolated closure XEX link succeeds.
- The closure workflow now uploads isolated XEX link/inspection logs even on failure, so the next link error can be diagnosed without repeating the full research pass.
- Source/runtime release remains unchanged: no DE asset promotion, no production entrypoint wiring, no JTAG/GOD release claim.


## 2026-12-06 — PCRecomp generator-path AUTO-FIX

- Root cause of repeated 2-TODO closure reports identified: `tools/patch_pcrecomp_lifter_for_xenon.py` regenerates `third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py` from pinned upstream and was overwriting the final instruction fixes.
- Corrective fix is now in the generator itself (commit e46d629a425d9d3e6b43167e0fc24a3011e225d7d3): generated lifter preserves FIMUL, INSB and explicit STI/CLI IF semantics.
- Closure workflow now verifies the generated lifter contains all four required patterns before generating the closure and enforces 1559/1559 zero-TODO, 0 TODO, 0 exceptions.
- Fresh generator-backed closure run 47656512069 is pending. Prior run 47655668372 reported 1559 reachable / 1557 zero-TODO / 2 TODO because the generator had overwritten the fixes; that report is retained as historical diagnosis, not current gate evidence.
- No production release, runtime asset promotion or gameplay gate changed.


## 2026-12-06 — PCRecomp final generator anchor AUTO-FIX

- Fresh closure `47656738727` proved the remaining issue was not FIMUL or INSB: the regenerated lifter still lost the STI pattern after `patch_pcrecomp_lifter_for_xenon.py` completed.
- The generator's prior STI/CLI insertion depended on an upstream `prefetch` text anchor. This was replaced by a deterministic unique `# control flow` anchor applied after all structural rewrites, followed by final 4-pattern self-validation before file write.
- Required generated patterns are now checked inside the generator and again by CI: FIMUL helper, STI IF-set, CLI IF-clear, INSB fail-closed helper.
- Fresh closure run `47656912676` is pending on generator commit `ffa1b935b0e49fe0f669e4409adabf0102872e0c`. No G3/G4 gate is closed until the complete closure and isolated XEX evidence passes.


## 2026-12-06 — Xenon PPC closure link and exact-call dispatch coverage

- Ledger synchronized to main HEAD `d1d4796a6652c6f0c5faa543a6acd26a8e2c3651`; last successful code Fast Track `47659909561` on `89b2d8fbeee9da8a99945a1c04342246fac4aa95`. Later commits are documentation/status-only.
- Gate-A passed: Smoke First, 73-volume owner lock, host tests, static analysis, R101 and XSDK/XEX2. Sorted-dispatch 1,559-target stress and full-closure fail-closed policy tests passed.
- Standard `StrongholdHD.xex`: 851,968 bytes, Title ID `0x53545250`, SHA-256 `7931fceb342cee7d792e1c3e6b0600759d8181d9bba2fcccd70029784145992c`.
- Four-function PE entry/CRT/WinMain candidate slice: XSDK compile-only, 892,928 bytes, SHA-256 `faf14a3fcf6694386d471e7995f169721e33b60e0208a7809a68dcc0882a04d2`; research only.
- Direct-call closure run `47659482710`: 1,559/1,559 lifted, zero TODO, zero exceptions; host object SHA `50767739e2d88a652a350e03095f4c4d68119b4e062d6968372928d749efbfd8`; Xenon PPC object SHA `a8e2471e2030a35563610d38102a2885fbc74b83ac0347d2ae2372ffe2034f67`; isolated XEX2 link 8,392,704 bytes, SHA `92854df3caac9e7c39ca6fe7e85c8606c45cdc6a6403c8ac0c9e9d0ce80b2933`.
- Closure is coverage-only, not differential or production-linked; 627 indirect CALL sites remain. CFG coverage 96.41%, 10 indexed jump bases and 3.59% .text gap remain.
- Metadata-only closure artifact `15991174787` rechecked: 12,429 bytes; report, EH audit, catalog manifest and XEX link/inspection logs only. No binary or lifted C included.
- Default XEX remains the diagnostic asset-probe build. Isolated full-closure XEX has not run in Xenia or hardware.
- Repository public: Gate-B/G3 pixel oracle, Xenia, JTAG, release prep and v1.0 publication skipped. JTAG run `47660049037` skipped; no JTAG ZIP or GOD/STFS package.
- `RaiseException` and `RtlUnwind` have explicit KERNEL32 registry entries/tests; old 183/185 audit must be rerun. DLL loading, forwarders and DllMain remain open.
- Release lock FALSE; no playable game, 10-minute Xenia soak, full controller flow, full Russian UI, saves, physical Freeboot/RGH launch or GOD mount is claimed.

## 2026-12-06 — Continue from verified HD source archive: Miles RAW music path audit

- The verified 23-volume `Stronghold HD.part01.rar` … `part23.rar` source set remains the **immutable base**. No source media was replaced, rewritten, or promoted.
- CI run `47632881547` passed: RAR CRC, extraction, existing media inventory, unit tests, and exact PE/Miles callsite audit all PASS.
- Audit artifact: `stronghold-hd-source-media-audit`, artifact `15980521790`, SHA-256 `3b5e89260c0d973aed8d067887f95c8ef81b37d477c7f7aad9b43a396ccda025`.
- Exact `Stronghold.exe` identity remains 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Exact PE contains **45** unique `fx\\music\\*.raw` references; verified source archive contains **41** music RAW files. All 41 archive files are referenced by the PE; coverage is **41/45**. No unreferenced RAW files were found.
- Four PE-referenced music files are still missing from the verified archive: `demopiece 22k.raw`, `german_easter1.raw`, `stainedglass3.raw`, `strhld2_22k.raw`.
- Exact Miles stream path is pinned: `AIL_open_stream@12` at VA `0x00467BE0`, then `AIL_set_stream_volume@8` at `0x00467C71`, `AIL_set_stream_loop_count@8` at `0x00467C8B`, and `AIL_start_stream@4` at `0x00467C96`.
- This path does **not** explicitly set PCM format. RAW codec/sample rate/channel/bit depth/endianness remain **NOT PROVEN**. File-size alignment is not treated as proof of PCM.
- Policy: continue adding only verified metadata/sidecars to this immutable base; do not replace source RAW/WAV/BIK payloads until the format and playback path are proven.


## 2026-12-06 — Fast Track #5041 PASS; exact PE imports 185/185

### Latest native build (exact tested HEAD)

- Fast Track run [47663462509](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47663462509) completed **SUCCESS** on `2dc0fb5700748bc1725ab8e627f21e5092fca4ca`.
- Owner archive lock (73 pinned source archives): PASS; Smoke First: PASS.
- Gate-A: complete host test suite PASS, static analysis `-fanalyzer` PASS, R101 PASS, pinned XSDK/XEX2 build PASS.
- Standard `StrongholdHD.xex`: 851,968 bytes, Title ID `0x53545250`, SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`. R101 reported 254 source files, one XEX, 84 XEX imports, NAND=0 and Flash=0.
- Experimental four-function startup slice separately compiled: 892,928 bytes, SHA-256 `443fd903e73160009537feb0acf66db79897f8c818628a5bf74f4525537d5145`. It is research-only/compile-only and is not the production XEX.
- The new mouse-movement coalescing change in the guest Win32 queue is included in the passing HEAD. This does not prove the original game's menu/input loop.

### Exact source PE32 import and CFG recovery

- PCRecomp CFG workflow [47663240178](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47663240178), run #72, completed **SUCCESS** on source commit `e913315f6b757173a3d216acdd1bc2eabc003233`.
- Exact source `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Exact import audit passed **185/185**, 14 modules, zero unresolved names or ordinals. Audit covers the 205-entry named HLE registry, five explicit ordinal entries and nine separate clock mappings.
- Root cause fixed: the PE imports four WSOCK32 functions by **name**, not solely by ordinal. Added explicit named aliases for `gethostbyname`, `gethostname`, `WSAStartup` and `WSACleanup`, retaining the four ordinal aliases and `DPLAYX#1`. The adapters deliberately choose offline failure paths and are not a network implementation.
- Corrected the named-export count to 205 and restored the expected tail ordering of `RaiseException`/`RtlUnwind`; host tests caught and verified both index/count regressions.
- CFG workflow also passed four BSS switch arrays/128 dispatch targets, recursive function/basic-block recovery, alias-root checks, catalog extent/startup bounds, seven indexed-call table candidates and the reviewed integer leaf differential test.
- Exact static symbol resolution is **not** proof of semantic ABI equivalence, DLL loading, forwarding, `DllMain` or gameplay execution.

### Release boundary

- Gate-B real MAP spot-check and G3 512-record private pixel oracle: skipped by public/private-asset guard.
- Xenia, Release-Lock, release preparation and publication: skipped by public guard. XEX and private assets were not uploaded; no downloadable artifact was created by this run.
- Mission 1 build run `47663462517` was still pending at the journal checkpoint; no result is claimed.
- No original PE entry/CRT/WinMain/game loop in Xenia, original gameplay, physical Freeboot/RGH launch, JTAG launch or GOD mount is claimed. No gates were closed.

## 2026-12-06 — Fast Track #5042 + Mission 1 build #133; exact runtime boundary audited

### Verified CI on current code HEAD

- Current tested source revision: `db504bfdecb906993919d12fbe5225d90b00f4cb`.
- Fast Track run [47663870668](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47663870668), #5042, completed **SUCCESS** on that exact revision.
- Owner archive lock: 73/73 pinned RAR identities PASS. Smoke First PASS. Gate-A host tests PASS, static analysis `-fanalyzer` PASS, R101 PASS, XSDK/XEX2 build and retail inspection PASS.
- Standard `StrongholdHD.xex`: 851,968 bytes, Title ID `0x53545250`, SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`.
- Experimental four-function startup slice separately compiles (892,928 bytes, SHA-256 `443fd903e73160009537feb0acf66db79897f8c818628a5bf74f4525537d5145`) but remains compile-only research output, not the production XEX.
- Gate-B, G3, Xenia, release preparation, Release-Lock, diagnostic publication, v1.0 publication and binary artifact upload were all SKIPPED by the public-repository/private-asset guard. No build artifact was uploaded.

### Separate Mission 1 native build

- Mission 1 build run [47663870674](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47663870674), #133, completed **SUCCESS** on the same source revision.
- Native XEX2 build, retail inspection and Aurora folder package assembly passed. The package ZIP was assembled inside CI; the upload step was skipped because the repository remains public.
- Internal build-log identities: XEX SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`; `Stronghold360_Aurora_XEX2.zip` SHA-256 `8da21b26b2703bf925ab3e12e2c727330d377f685b350fa163dd24c32889f5a7`.
- The assembled package contains the XEX, Russian installation instructions and an empty placeholder for the user's own legally obtained game data. It does not contain original game assets or the Windows executable.

### Mission 1 source audit — what the build actually does

- With `STRONGHOLD_MISSION1_BOOT=1`, `xbox360/main.c` requests `game:/GameData/maps/mission1.map`, attempts to parse the real MAP into `StrongholdMapWorld`, checks the HD GM1 registry, loads Russian brief/hint strings from `sh.tex`, and renders the source MAP preview when those files are present.
- The raw MAP world loader decodes and CRC-checks sections 1001, 1002, 1003, 1004, 1005, 1006, 1008, 1036, 1037 and 1045. The public type contract deliberately retains their values as typed raw fields until game semantics are proven.
- The native XAM/gamepad loop updates camera/cursor and pad-command state. However, the main loop does **not** instantiate `StrongholdRtsSimulation`, `StrongholdInventory`, a unit roster or a `StrongholdNativeGameplayHost`; it does not call `stronghold_native_gameplay_dispatch`. The source explicitly logs `RTS_HOST=NOT_ATTACHED` when pad commands fire.
- The NativeGameplayBridge and RTS simulation modules are present and have host regression tests, but their production callbacks are not attached to this Mission 1 runtime. Building IDs/costs, initial inventory, terrain buildability and unit/object roster must come from verified mission data. Do not seed fictional costs, water/slope classifications, units or resources to make the demo look playable.
- The default production XEX still does not dispatch the original PE32 entry/CRT/WinMain. The full closure and four-function startup slice remain opt-in/experimental and disabled by default.

### Acceptance boundary / next action

- Current output is a **Mission 1 MAP-preview + native controller/camera development build**, not a playable RTS campaign or 1:1 port.
- G1 remains partial (627 indirect CALLs; 10 indexed dispatch bases; 3.59% of `.text` unreconciled). G2/G3/G4/G5/G6/G8 and physical-console/release acceptance remain open or partial. No gate was closed.
- Next technical dependency: recover mission-start resource/object data and verify exact MAP field semantics before attaching the existing RTS simulation/bridge. In parallel continue indirect-call attribution and experimental PE startup/DLL lifecycle proof.
- Repository remains public; private-only upload/runtime/release guards remain active. No XEX, proprietary asset payload, diagnostic release tag or finished release was published.
- STATE.json now records the exact Fast Track/Mission 1 run IDs, build hashes, package boundary and the explicit `RTS_HOST=NOT_ATTACHED` runtime finding.

## 2026-12-06 — Fast Track #5044 / Mission 1 #135; original MAP section 1015 xref audit

### Exact-head CI verification

- Fast Track [47667037219](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47667037219), #5044, passed on source commit `9f55ca286fba97fc125e217a40a2b43a33011f9d`: 73-volume source lock, Smoke First, host tests, `-fanalyzer`, R101, XSDK/XEX2 build and retail inspection.
- Production `StrongholdHD.xex`: 851,968 bytes, Title ID `0x53545250`, SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`. Xenia static scan reports 29 skipped instructions; affected-function Xenia behavior is not reliable.
- Gate-B, G3, Xenia Canary, PREP-RELEASE, Release-Lock, both publication jobs and binary upload were SKIPPED by public-repository/private-asset guards. Run generated no artifacts and closed no gates.
- Mission 1 build [47667037207](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47667037207), #135, passed native XEX2 build and Aurora folder ZIP assembly on the same source revision. ZIP SHA-256 `fb280c3118e018959240acb04b0054af4b1111d07f6d280a641c2ba0337faaa7`; upload was SKIPPED by the public-repository guard. No Xenia or physical-console validation was run.

### New original executable / MAP source audit

- Reverified the owner-supplied original `Stronghold.exe`: 2,787,616 bytes, PE32/i386, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Added `docs/MISSION1_MAP_SECTION1015_AUDIT_2026-12-06.md` and committed it in `7609191d5fca43955a2e546319971c1cb4635144`. The document records exact dispatcher/loader/registry xrefs for MAP section ID `0x3F7` (decimal 1015), without storing proprietary executable or MAP bytes.
- The original dispatcher at `0x004DCB6C` selects descriptor table `0x00629A28` for section 1015. The bounded loader path at `0x004E4036` passes an explicit `0x3E8` (1000) upper bound to `0x004DC9E0`; a related initialization path calls `0x004DCE60`. Runtime code at `0x004E474C` searches a `0x208)-byte-stride section descriptor registry via `0x004DEC40` and matches ID 1015 at descriptor offset `+0x24`.
- Independently decompressed section 1015 and checked inner CRCs for six owner-supplied maps: mission0, mission1, mission2, mission3, mission10 and mission17. All six sections are exactly 1,566,000 uncompressed bytes; stored sizes range from 13,990 to 36,950 bytes. The `1,566,000 / 1000 = 1,566` fixed-stride segmentation is a candidate consistent with the PE loader bound.
- Candidate 1,566-byte slots with any nonzero data: mission0 54/1000, mission1 21/1000, mission2 41/1000, mission3 30/1000, mission10 141/1000, mission17 151/1000. This does **not** prove each slot is an entity record or identify any object fields.
- Added machine-readable local metadata-only report `StrongholdHD_Mission1_MAP_Section1015_Audit_2026-12-06.json`, 13,631 bytes, SHA-256 `6b7ca14320026a7beb12c813b9605e31ea70c43b48170e2cc1b0006a32e3e7d3`. It contains only file/section identities, CRC outcomes, PE xrefs, and candidate slot sparsity; no game payload.
- No starting inventory, building/unit type, owner, coordinate, health or state semantics are claimed. The values in the section-specific descriptor table are recorded without assigning meanings. Do not attach the production RTS host or populate synthetic game state from this hypothesis.

### Acceptance boundary

- Mission 1 runtime still has `RTS_HOST=NOT_ATTACHED`; simulation, inventory, build queue and unit roster are not instantiated by the main loop. Original PE entry/CRT/WinMain is not dispatched by the default production XEX.
- This audit is source-level reverse engineering only. No resource or gameplay code was changed, no gate was closed, and no release artifact was uploaded. Repository remains public and private-only release guards remain active.
- STATE.json now records Fast Track #5044, Mission 1 #135, current XEX/package hashes and the section-1015 audit. All gate statuses remain unchanged.

## 2026-12-06 — Fast Track #5047 on audit head; Mission 1 #136 package build

- Fast Track run [47669111930](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47669111930), #5047, completed **SUCCESS** on source commit `57bdb92269de1212998dda1a090eb67f5dc1e7b3` (the section-1015 audit documentation + state/changelog head).
- Owner archive lock 73/73 PASS; Smoke First PASS; host tests PASS; static analysis `-fanalyzer` PASS; R101 PASS; XSDK/XEX2 and retail inspection PASS.
- `StrongholdHD.xex`: 851,968 bytes, Title ID `0x53545250`, SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`.
- The experimental startup slice compiled but remains research-only, not the production XEX. Gate-B, G3, Xenia, PREP-RELEASE, Release-Lock, both publish paths and artifact upload were SKIPPED by the public repository guard. No artifacts were returned and no gates closed.
- Mission 1 build [47669020027](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47669020027), #136, completed **SUCCESS** on commit `7609191d5fca43955a2e546319971c1cb4635144`: native XEX2 build and Aurora folder ZIP assembly passed. XEX: 851,968 bytes / SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`. Aurora ZIP SHA-256 `4ceb4337672ff2bdee3ee216070b2fb5a235d21ce781c3a97b0558b5bdb0541f`. Binary upload was skipped; no artifact was returned.
- Mission 1 follow-up build #138, run `47669111964`, was in progress on source commit `57bdb92269de1212998dda1a090eb67f5dc1e7b3` when this checkpoint was written. No result is claimed yet.
- This is still a MAP-preview/controller development build. Mission 1 main loop logs `RTS_HOST=NOT_ATTACHED`; it does not instantiate the simulation, inventory, build queue or units, and it does not dispatch the original PE32 entry/CRT/WinMain. No Xenia or physical Freeboot/RGH evidence exists.
- `STATE.json` now records #5047, #136, current XEX/package hashes and the #138 pending run. The MAP section-1015 audit remains metadata-only: no guessed fields, no runtime promotion, no release claim.


## 2026-12-07 — Live main/CI reconciliation; no gameplay gate closure

- Audited exact main source HEAD `d25c7d929e8d4ef4ab60b31ef41947753d8dc086` against `STATE.json`, `CHANGELOG-AUTO.md`, and the authoritative `gates.status` ledger. The prior state checkpoint was stale: Mission 1 run #138 had already completed SUCCESS, and the current exact-head runs are now #5049 and #140.
- Fast Track #5049 ([run 47669503346](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47669503346)) completed **SUCCESS** on `d25c7d929e8d4ef4ab60b31ef41947753d8dc086`. Owner archive lock 73/73, Smoke First, host tests, `-fanalyzer`, R101, XSDK build and XEX2 retail inspection passed.
- Exact production-named build output: `StrongholdHD.xex`, 851,968 bytes, Title ID `0x53545250`, SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`; XEX2 inspection: 2 libraries, 3 sections, 84 XEX import references, R101 count exactly one XEX. The 84 XEX imports are not the 185 original PE32 Win32 imports.
- Experimental four-function startup slice also compiled under XSDK (892,928 bytes; SHA-256 `443fd903e73160009537feb0acf66db79897f8c818628a5bf74f4525537d5145`), but remains compile-only research output and is not the production XEX or proof of original WinMain execution.
- Mission 1 build #140 ([run 47669503341](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47669503341)) completed **SUCCESS** on the same exact commit. Aurora folder ZIP was assembled in CI: `Stronghold360_Aurora_XEX2.zip`, SHA-256 `6565536938b322d26426cb62ec5a6c855ca5de00a32f13ddf02da02561ed4644`. It contains `StrongholdHD.xex`, Russian installation instructions and an empty placeholder for the owner's own data; no proprietary game assets or Windows executable are included. The upload step was skipped by the public-repository guard.
- Fast Track GATE-B and private 512-record G3 oracle, Xenia, release preparation, release-lock and publication were **SKIPPED** because the repository remains public. The Actions artifact lists for both exact-head runs are empty; no downloadable XEX/ZIP is available from these runs.
- Runtime boundary unchanged: default XEX does not dispatch the original PE32 entry/CRT/WinMain; Mission 1 remains MAP-preview/native-input development runtime with `RTS_HOST=NOT_ATTACHED`. No 10-minute original-game Xenia soak, differential replay, full gameplay, physical Freeboot/RGH test, JTAG acceptance or GOD/STFS package is claimed.
- Gate ledger unchanged: **no G1–G12 gate closed**. G1 remains partial (509 unresolved register-indirect CALLs, 10 indexed-jump bases and 3.59% `.text` gap); G3 remains partial and is not differentially/production accepted. The next gate stays G1 RECON. STATE and `gates.status` were updated to this exact evidence; no source-code change or gameplay promotion was made.


## 2026-12-07 — MAP section-1015 object-pool cross-reference audit

- Added `docs/MISSION1_MAP_SECTION1015_OBJECT_POOL_AUDIT_2026-12-07.md` (SHA-256 `ac9efa8efbb7700b2c8506addefc995fcf36dfb8be598d90d50a732d8ca1d185`) with original-PE xrefs and six-map validation.
- Added a local metadata-only machine report `StrongholdHD_MAP_Section1015_ObjectPool_Audit_2026-12-07.json` (15,984 bytes; SHA-256 `74df8ebf0b8fcd6451d5b7bf2dc65dc4535b5e581c3ce0b70cd85a6832ca9a2b`). No proprietary executable or MAP payload bytes were added to the public repository.
- Verified six owner-supplied MAP section-1015 payloads after PKWARE-DCL decompression; all six inner CRC32 checks pass, and each payload is exactly 1,566,000 bytes.
- Cross-referenced the original PE runtime object pool: base `0x00AE7178`, object addressing `index * 0x414`, record length 1,044 bytes, and exact span `1,500 * 0x414 = 1,566,000` bytes. The PE also scans 0x208-byte section descriptors and maps 100 WORD masks to object ordinals.
- **Correction:** the previous 1,566-byte candidate slot hypothesis (`1,566,000 / 1000`) is withdrawn. The loader's 1000 argument is a selection/upper-bound parameter, not proof of a record stride.
- Evidence supports a high-confidence structural correlation between MAP section 1015 and a 1,500-slot runtime object pool. Direct loader-to-pool copying, every field's meaning, pointer/handle fix-ups and auxiliary reconstruction remain unproven. Nonzero-slot counts are occupancy statistics, not live entity counts.
- Fast Track #5050 (run `47691791127`) passed archive lock, Smoke First, host tests, `-fanalyzer`, R101, XSDK/XEX2 build and retail XEX inspection on source head `0c9d8c82226465cd89ce8dc71daad595532f7dd9`. Mission 1 build #141 (run `47691791066`) passed native XEX2 build and Aurora package assembly. XEX hash: `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`; Aurora ZIP hash: `226298df00153d5cc26914449b5df9241dff1647e9ba217e5b660a0fc0622206`.
- XEX/ZIP upload, private G3 and Gate-B, Xenia, Release-Lock and publication were skipped by the public-repository guard. No downloadable artifacts were returned; no Xenia or physical-console gameplay test was run.
- No G1–G12 gate closed. G1 remains partial; G6 remains pending. Next: trace the exact 1015 loader-to-object-pool write path, without implementing guessed typed fields or promoting runtime state.


## 2026-12-07 — MAP section-1015 allocator / reset / consumer trace; exact-head CI

- Added `docs/MISSION1_MAP_SECTION1015_LOAD_PATH_TRACE_2026-12-07.md` (SHA-256 `c7f2367b6a0c51e442b89b5571df5063f2764cc713a44cd19c4e1f37b04a8ef1`), metadata-only.
- Traced `0x004FE0E0`: scans 0x414-stride object slots, index 1 through 1499, initializes record metadata and calls `0x004FBCF0`.
- Traced `0x004FE400`: reset/cleanup path zeroes a 0x414-byte record via `0x0045F270`; this is not a MAP bulk loader.
- Traced `0x004E62A6`: descriptor-driven path allocates runtime records and registers them through `0x004E5A20`.
- Reconfirmed section 1015 dispatch: `0x004E72C0` enumerates descriptor masks; `0x004E7635` dispatches to `0x004DEB40`; that callback reads existing records and updates spatial bookkeeping, with no observed 1,566,000-byte bulk copy.
- The producer that reads/decompresses section 1015 into the pool, or any reconstruction pass that populates it, remains unidentified. No typed MAP parser or runtime loader change was made. G1 remains partial; no gate closed.
- Fast Track #5051 (run `47692839949`, source `e2fa35f6a4893e815ea231b3a7b6be5ebccf4aea`) completed SUCCESS: 73 pinned archives, Smoke First host fixtures, host tests, `-fanalyzer`, R101, XSDK/XEX2 build and retail inspection all PASS. XEX: 851,968 bytes, SHA-256 `02f396bd0758daded54ba6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`, Title ID `0x53545250`.
- Mission 1 build #142 (run `47692839811`, same source) completed SUCCESS and assembled `Stronghold360_Aurora_XEX2.zip`; logged SHA-256 `12d661f8039fa4f308f90cff4fbebf73b42fc2024abe110013bbc5bf76e5dbbb`. The package was not uploaded and was not externally extracted.
- G3, Gate-B, Xenia, Release-Lock, publication and artifact upload were skipped by the public-repository guard. No playable-game, Xenia, or physical-console validation is claimed.


## 2026-12-07 — Exact PE object-pool BSS audit + compile-guard regression

- Added metadata-only `docs/STRONGHOLD_HD_OBJECT_POOL_BSS_AUDIT_2026-12-07.md` and JSON. Original PE `.data` has VirtualSize `0x010DD240` but raw SizeOfData `0x000DA000`; pool `0x00AE7178..0x00C656A8` is inside the zero-fill virtual tail, not file-backed raw bytes.
- Pool span is exactly 1,566,000 bytes = 1,500 records x `0x414`; the original loop at `0x0044DD30` iterates 1,499 records from slot 1. This confirms storage class and indexing only; the section-1015 producer/writer is still unknown. No typed parser or runtime change.
- Added regression assertions to `tools/tests/test_full_closure_boot_policy.py`: no obsolete `runtime_full_closure_thread_running` identifier; the input bridge must require fault-free and non-exited main-thread closure state.
- Previous validated evidence remains: Fast Track #5073 PASS, full closure #116 PASS (1,586/1,586 zero-TODO, Xenon PPC object and isolated link), Mission 1 #164 PASS. Production XEX 851,968 bytes SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`; Aurora ZIP assembled in CI SHA-256 `d487dcc23cb7cbf0be394fb87c2a6312e29764098dff76e35f3958409163241d`.
- Xenia standalone, Gate-B/G3 private oracle, release uploads and hardware tests remain blocked/unverified. No G1–G12 gate closed and no playable release is claimed.


## 2026-12-07 — Exact-head native build / in-job Xenia smoke #5078; register-indirect CFG research

- Fast Track #5078 ([run 47696087401](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47696087401)) completed **SUCCESS** on source commit `62d85b38be888c5c2a46940a8cd31525884d4556`: 73/73 archive identities, Smoke First, host tests, `-fanalyzer`, R101, XSDK/XEX2 and retail inspection PASS.
- The native production-named `StrongholdHD.xex` remains 851,968 bytes, Title ID `0x53545250`, SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`. XEX2 inspection: 2 libraries / 3 sections / 84 diagnostic XEX import references.
- Xenia ran inline within Gate-A and the process survived 15 seconds (`XENIA_INLINE_PRIMARY_BOOT_SURVIVAL_PASS: 15s`). This is only process survival, not proof of original PE entry, original WinMain, gameplay, a 10-minute soak, or differential equivalence.
- Mission 1 build #169 ([run 47696087465](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47696087465)) completed SUCCESS and assembled `Stronghold360_Aurora_XEX2.zip`, SHA-256 `2453fd0f2d756cde52f7ceb37167bcc4993090154db7177ee7694553b977f08b`. Upload was skipped by the public-repository guard. It still contains only the XEX, installation notes and the owner's empty game-data placeholder.
- Gate-B, private G3 pixel oracle, Release-Lock and publication remain SKIPPED by the public guard. Both exact-head Actions artifact lists are empty. No JTAG/GOD package or physical console validation is available.
- New metadata-only research report `docs/REGISTER_INDIRECT_CALL_CFG_AUDIT_2026-12-07.md` was added. An accompanying local bundle contains a conservative CFG reaching-definitions analyzer and 12 host tests. Against the exact locked PE32 identity, local result: 509 register-indirect CALL sites; 207 exact IAT identities / 28 symbols; 238 non-IAT candidates; 5 conflicting paths; 59 unknown/partial paths; zero ownerless sites. Host tests 12/12 PASS. Bundle SHA-256 `c4c2c147eb25a0697249358044f566b38cc7044d2685f691bc142df88db8b27c`; JSON report SHA-256 `465cd08f0e75cec201c7381fd21457fbb0afe72fec81a14c4542343da7ea33b1`.
- The analyzer is **local metadata research only**, not yet exact-head CI verified and not yet promoted into runtime or production dispatch. It does not close G1. The 5 conflicts and 59 unknown paths remain open, and the 647 indirect CALL sites in the latest 1,586-function closure remain a separate, broader closure count. Do not add these two counts or imply they are identical inventories.
- No G1–G12 gate closed. The full closure remains 1,586/1,586 zero-TODO with Xenon PPC compile / isolated link evidence, but is not differential or production-linked. The production XEX still does not prove original game startup. Next: CI-validate the new analyzer, resolve conflicts/partial paths, then continue the remaining indirect calls / indexed control flow / .text gap.


## 2026-12-07 — WideCharToMultiByte HLE and reverse code-page tests

- Added \`WideCharToMultiByte\` as a Kernel32 HLE export on the CP1251 / CP437 / UTF-8 profile.
- Implemented Windows-style sizing calls, \`cchWideChar = -1\` NUL inclusion, explicit-length behavior, caller-supplied default bytes, \`lpUsedDefaultChar\`, UTF-16 surrogate decoding, UTF-8 supplementary-plane output, strict \`WC_ERR_INVALID_CHARS\`, and insufficient-buffer / invalid-parameter error reporting.
- Added host tests for Russian CP1251 round-trip output, custom default-byte reporting, UTF-8 surrogate-pair encoding, strict invalid-surrogate failure, undersized output buffers, and synthetic Kernel32 export discovery.
- Kept the fixed terminal \`GetProcAddress\`, \`RaiseException\`, and \`RtlUnwind\` registry slots in their previous relative positions.
- Validation boundary: source changes are committed to the existing PR branch and await exact-head CI. This does not prove execution through the original game's resolver or game startup. Eight recovered Kernel32 dynamic exports remain incomplete.


## 2026-12-07 — Unicode environment block ownership

- Added \`GetEnvironmentStringsW\` / \`FreeEnvironmentStringsW\` Kernel32 exports.
- The W block is built from the existing title CP1251 MULTI_SZ through guest-memory reads and the tested CP1251 decoder; the resulting UTF-16 block includes the double-NUL terminator and resides in the guest process heap.
- Added separate W-block ownership state and reference counting. A foreign or stale pointer is rejected; the final matching free releases the guest allocation.
- Added host tests for UTF-16 contents, double-NUL termination, repeated acquisition, reference decrement, final release and invalid-pointer rejection; added synthetic Kernel32 export assertions.
- Validation boundary: exact-head CI is required. The source does not prove execution through the original resolver, and six recovered Kernel32 dynamic exports remain incomplete.


## 2026-12-07 — Unicode NLS compatibility subset

- Added \`GetLocaleInfoW\`, \`LCMapStringW\`, \`GetStringTypeW\` and \`CompareStringW\` Kernel32 exports.
- Implemented wide-character guest-memory readers, Russian/English locale text conversion to UTF-16, Unicode numeric locale values, basic Latin/Cyrillic case mapping, CTYPE1 flags, and simple case-insensitive UTF-16 comparison.
- Added host coverage for Russian native locale text, LOCALE_RETURN_NUMBER, Cyrillic lowercasing, CTYPE1 class output and Russian case-insensitive comparison; added synthetic export assertions.
- Scope is intentionally explicit: full Windows linguistic collation/sort keys, complex multi-codepoint case mappings, CTYPE2/CTYPE3 and complete NLS database parity remain out of scope.
- Exact-head CI is required; this source state is not a game-startup or release proof. Only CreateFileW and WriteConsoleW remain from the recovered dynamic Kernel32 API list.


## 2026-12-07 — Wide file paths and console output

- Added \`CreateFileW\` using checked UTF-16 guest memory, exact CP1251 path encoding, the existing root-confined VFS normalization, injected open/close callbacks and the same synthetic guest HANDLE contract as \`CreateFileA\`.
- Added \`WriteConsoleW\` using checked UTF-16 guest memory, CP1251 output conversion, stdout/stderr-only handle validation, the existing injected console sink, partial-write reporting and explicit \`ERROR_NO_UNICODE_TRANSLATION\` for unrepresentable characters.
- Added file-HLE tests for W path routing, unmappable-path rejection, Russian \`Привет\` console output, WCHAR count reporting and rejection of surrogate pairs before the backend; added synthetic PE export assertions.
- Updated the named HLE registry count to 217. The three terminal resolver/exception exports retain their order.
- Scope boundary: W filesystem paths and console output are CP1251 compatibility profiles, not full-Unicode platform APIs. This commit still requires exact-head host/static/build CI and does not prove original game startup or full gameplay.


## 2026-12-07 — PE32 bootstrap teardown stack-frame correction

- PPC disassembly showed \`stronghold_pe32_bootstrap_destroy\` emitted a 0x10A320-byte stack frame because \`(StrongholdPe32Bootstrap){0}\` materialized a temporary copy of the large runtime structure.
- The Xenia access violation occurred at the function prologue (\`stwux r1,r1,r0\`), before \`free(guest_arena)\`; it was a stack-frame overflow, not a heap-free failure.
- Replaced the aggregate assignment with \`memset(bootstrap, 0, sizeof(*bootstrap))\`, and extended the host bootstrap lifecycle test to verify cleared state and repeated destroy.
- Added exact PPC disassembly inspection to the full-closure CI: the destroy frame must be positive and no larger than 64 KiB, and the aggregate temporary must not reappear.
- Exact-head Xenia must still confirm the PE boot markers and dispatch survival; this correction is not yet a playable-game or release pass.


## 2026-12-07 — Gamepad V7 original-PE input bridge

- Added WM_MOUSEWHEEL host injection with signed delta coalescing and bounded queue behavior.
- Routed LT zoom-cycle and LT+RS-Y fine-zoom gestures through the original PE's USER32 message queue.
- Right stick now also holds the Win32 arrow keys for original-game camera panning; D-pad remains arrow navigation.
- Back and B both route Escape; A remains left mouse and held RT now routes right mouse for selection/order/context operations. Existing Start/Enter, X/Space and Y/Tab mappings are retained.
- Added host regressions for positive/negative wheel deltas, cursor coordinates and cumulative wheel coalescing.
- This improves the low-level input channel, but does not claim that every Stronghold building, economy, squad or campaign action is fully mapped/accepted by the original guest. Full gameplay acceptance still depends on runtime and physical-console validation.


## 2026-12-07 — Full-closure runtime smoke logging

- The XSDK logger was inspected: \`xsdk_log_write\` emits to Xenia DbgPrint only when \`dbgprint.txt\` is present beside the title XEX. The prior smoke staged the title without this opt-in and then searched for a title file that may not be creatable through the NT-only HLE file surface.
- The full-closure Xenia staging now creates \`dbgprint.txt\`; the smoke reads PE boot/fault/dispatch markers from Xenia stdout.
- Added a rate-limited heartbeat every 65,536 original PE dispatches. The 40-second acceptance gate requires at least one nonzero heartbeat, a successful PE bootstrap and main-thread marker, and no guest or emulator crash signature.
- This replaces the impossible requirement for a live RTS process to log a graceful \`STOPPED\` marker merely because the external smoke timeout ends. It does not claim gameplay acceptance; it proves the guest dispatcher continues executing.


## 2026-12-07 — MessageBoxA accepts bounded Win32 ANSI strings

- Added a dedicated bounded ANSI reader for \`MessageBoxA\`; unlike path/class-name readers, it preserves all non-NUL bytes, including CR/LF and CP1251 text bytes.
- Switched only the \`MessageBoxA\` text and caption parameters to the ANSI reader. Other APIs retain their stricter printable-ASCII input contracts.
- Added a USER32 host regression for the exact CRT-style \`Runtime Error!\r\n\` shape plus CP1251 bytes, while retaining bounded NUL-termination and stdcall stack checks.
- Exact-head full-closure Xenia previously reached \`MessageBoxA\` after PE boot and faulted because the generic ASCII reader rejected bytes beyond the initial printable prefix. This patch addresses that input-validation fault; it does not yet prove the title's startup sequence completes.


## 2026-12-07 — Bounded nested guest-dispatch trace

- Replaced the hard-coded recompiler dispatch-depth literal with the named 1,024-depth limit and recorded the attempted guest VA/depth when that guard fires.
- Added a 64-entry allocation-free ring of nested guest function VAs to the guest CPU state; the full-closure fault logger prints the innermost call-chain tail.
- Added a host regression that deliberately reaches the dispatch-depth guard and verifies target VA, depth and trace order.
- This is diagnostic instrumentation for the first original-PE runtime stack-overflow fault; the next Xenia pass must identify the cycle/deep chain before any recursion or stack policy is changed.


## 2026-12-07 — Active nested-call stack capture

- Kept the monotonic dispatch history ring, and added a separate allocation-free 64-level active nested-call trace indexed by current dispatch depth.
- The full-closure fault logger now emits FULL_CLOSURE_ACTIVE_CALL records for the innermost active frames; unlike the history ring these records represent calls that have not yet returned.
- Extended the dispatch guard regression to verify the active stack slot is populated at the fault boundary.
- No dispatch-depth policy was relaxed.


## 2026-12-07 — Win32 heap failure diagnostics for original PE startup

- Captured the last HeapCreate arguments/result/failure predicate and process-heap arena metadata in the HLE context.
- Captured the last HeapAlloc handle/flags/size/result, resolved arena geometry, block count and exact fail-closed reason.
- Full-closure runtime fault logs now print both records so MSVC CRT per-thread-data allocation failures can be traced to heap initialization, handle resolution, flags, capacity or memory writes.
- Extended host heap tests to verify success and invalid-handle diagnostics. Allocation behavior and returned Win32 values are unchanged.

## 2026-12-07 — Reuse verified PC game source and make Xenia boot diagnostics reachable

- The direct-call closure workflow consumes the owner-supplied Stronghold HD 1.11 PC archive as the authoritative game source: it extracts the exact PE32 executable (2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`) and stages original `sh.tex`, `stronghold.mlb`, and the available `gm/gfx/gfx8/fx/maps/help/binks` data directories beside the Xbox 360 XEX.
- Fixed the Xenia CI step so Vulkan/Xvfb/7-Zip prerequisites are installed once during source extraction instead of repeating `apt-get update` inside the 8-minute emulator step. Added a 15-minute outer step limit, bounded AppImage download, and explicit stage markers; the emulator soak window is now 120 seconds.
- The previous Xenia run timed out before producing its host/title logs and did not prove PE boot. This change only makes the exact PC-source boot attempt diagnosable; it does not mark original-game startup or gameplay as passed.

## 2026-12-08 — Full-closure CRT heap/TLS fault telemetry

- Compared the exact 1.11 PE32 CFG around the repeated runtime dispatch trace. The observed 0x0053EFAC → 0x0053EE7E → TLS → 0x00539E75 → 0x00548306 → 0x0053F384 cycle is the CRT per-thread-data allocation path. Static CFG review noted a 532-byte private-heap request in this path; the later runtime heap telemetry isolated the concrete failing call as a separate 24-byte HeapAlloc with flags=0 (see run #146 and the metadata-capacity fix below).
- Corrected the generic fault-stack labels to neutral stack-word names. A word value of 0x0000000C at the 0x0053F384 frame prolog is a local-frame size argument, not a MessageBoxA text pointer. A separate earlier exception trace at the generated HLE address 0x018181D0 remains distinct and is not conflated with this CRT trace.
- Added fault-time snapshots for process/private guest-heap geometry, free/used block counts, total/largest free spans, private heap handles, TLS slot usage, current TLS-thread last-error and the last exact HeapCreate/HeapAlloc arguments/results/failure code.
- This was diagnostic instrumentation only. Subsequent full-closure run #146 reached the same CRT path and captured a 24-byte HeapAlloc failure on private heap 0x48450001 with a full 64-entry block table despite 61,024 bytes free; this identified metadata exhaustion, corrected in the following entry. No gameplay, real-console boot, JTAG/GOD, or release gate is claimed.

## 2026-12-08 — Fix CRT private-heap metadata exhaustion

- Xenia full-closure run #146 identified the exact cause of the CRT allocation failure: private heap 0x48450001 had a 64-entry metadata table completely full while 61,024 guest bytes remained free. A further small allocation failed because the allocator could not split the free block without another metadata entry; this was not guest-memory exhaustion.
- Increased per-private-heap block metadata capacity from 64 to 256 entries (b687e04bb7ed7c99b0a2643b5f70daacc61d2ae5).
- Added a regression to `test_win32_hle_heap.c`: create a private heap, perform 128 allocations of 16 bytes, assert the block table advances beyond 64 entries, then free all allocations in reverse order (adef37643691db37799281e9e1e1e29a20e996f2).
- Wired that previously unexecuted heap test into the mandatory `tools/tests/run_hle_host_tests.sh` suite (1ee6a8e6c81d2d1846008ebdb3ddbeb946cd37a3). On Fast Track #5142, the host-test and static-analysis steps passed; XEX build and the new full-closure/Xenia check were still running at the last inspection. The 256-entry fix is not yet a verified PC-PE boot and no Xbox release gate is claimed.

## 2026-12-08 — Instrument CRT TLS bootstrap rather than enlarging the heap blindly

- The 256-entry heap-table change passed its 128-allocation host regression, but full PC PE Xenia run #147 still filled the table (256/256) with 56,424 guest bytes free and hit dispatch depth 1024. This proves metadata capacity alone is not the root fix; further blind increases are stopped.
- Disassembled the original PC CFG around CRT startup: 0x005392F4 calls TLS initialisation at 0x0053F15C; the per-thread-data path includes 0x0053EFAC, TLS resolver helpers 0x0053EE7E/0x0053EE07, PTD allocation 0x00539E75 (0x214 = 532 bytes), and the CRT heap path at 0x00548306. Run #147's fault snapshot recorded one allocated TLS slot and last error 87.
- Added HLE fault-time diagnostics for TlsAlloc/TlsGetValue/TlsSetValue arguments/results, TLS slot values, dynamic GetProcAddress module/name/result, and the original guest TLS globals 0x0063F2E0/0x0063F2E4. Added host regressions for successful TLS allocation/get/set and invalid-index behavior. Capturing GetProcAddress even on invalid module handles is included.
- Full-closure Xenia rerun #152 (47914655995) is running with these diagnostics. No gameplay, physical console, JTAG/GOD, or release gate is claimed.

## 2026-12-08 — Add missing Kernel32 EncodePointer/DecodePointer exports for CRT bootstrap

- Exact full-closure Xenia run #153 on source commit `45806c448c9912d89976c3c77d87dd7dde8cee59` reached the original PE entry/CRT path but failed the dynamic `GetProcAddress("DecodePointer")` request: module `0x01800000` returned `0`. The fault snapshot then showed PTD TLS index `0xFFFFFFFF`, 1,050 invalid `TlsGetValue` calls, and dispatch depth 1,024 / stack overflow. This supersedes the earlier hypothesis that the 256-entry private-heap metadata table was the remaining root cause; no further blind heap growth is warranted.
- Added real stdcall-compatible `EncodePointer` and `DecodePointer` handlers using one stable process-context reversible 32-bit mask, then exposed both from the named Kernel32 HLE registry and synthetic guest PE export image. New registry entries are append-only so existing import indices remain unchanged; named export count is now 219.
- Added host ABI regressions for pointer and NULL round trips, stdcall return/stack cleanup, synthetic Kernel32 export discovery and actual synthetic-dispatch invocation. Updated the dynamic API inventory with the observed CRT dependency and the compatibility/security boundary of the mask.
- CI/Xenia verification of this fix is pending. No G1–G12 gate is closed by this source change alone; original CRT/WinMain execution, gameplay, physical console, JTAG and GOD remain unproven.

### AUTO-FIX follow-up — preserve legacy registry offset assertions

- First exact-head host run after the pointer-export patch passed `win32_hle`, `win32_hle_heap` and `win32_hle_seh`, then failed a stale registry assertion that hard-coded `RaiseException`/`RtlUnwind` as the final two entries.
- The implementation remains append-only: the two existing stub addresses are unchanged. With 219 total named exports they are at indices `NAMED_EXPORTS - 4` and `NAMED_EXPORTS - 3`; the new `EncodePointer`/`DecodePointer` exports occupy the final two slots. Updated the test's derived expectations only; no runtime binding addresses or HLE semantics changed.
- This is a test-oracle correction, not a gate closure. The exact-head suite is being rerun.

## 2026-12-08 — AUTO-FIX: preserve raw Stronghold FLS fallback pointers

- Extracted the owner-provided `/Stronghold HD/Stronghold HD.rar` locally and verified the embedded `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Parsed the actual PE32 Optional Header: `IMAGE_DIRECTORY_ENTRY_TLS` (index 9) is absent (`RVA=0,size=0`). The earlier hypothesis that `0x0063F2E0` is a static TLS `AddressOfIndex` is rejected; this writable `.data` dword starts as `0xFFFFFFFF`.
- Disassembled the original runtime path. At `0x0053F15C`, Stronghold probes `FlsAlloc/FlsGetValue/FlsSetValue/FlsFree`; because the synthetic Kernel32 export set lacks these FLS exports, the game installs its local fallback allocator thunk at `0x0053EE75`, which wraps imported `TlsAlloc`. The common resolver at `0x0053EE07` then obtains `DecodePointer` and applies it to that raw, unencoded fallback function pointer before the indirect call.
- Replaced both `EncodePointer` and `DecodePointer` with ABI-correct identity transforms, preserving the raw 32-bit guest pointer and stdcall stack behavior. Added regressions for the exact `0x0053EE75` fallback thunk, `TlsAlloc` stub `0xF0000050`, guest data pointer, NULL, synthetic export dispatch, and intentional absence of all four FLS exports.
- The previous full-closure Xenia attempt on `baf8707` resolved `GetProcAddress("DecodePointer")` but failed with PTD index `0xFFFFFFFF`. This is an evidence-led correction, not yet runtime-accepted; rerun host suite, XSDK/XEX2, and the original-PE Xenia closure before changing any gate state.


## 2026-12-08 — AUTO-FIX: export InitializeCriticalSectionAndSpinCount

- Exact PE32 analysis showed the CRT dynamically resolves `KERNEL32!InitializeCriticalSectionAndSpinCount` at guest callsite `0x00544D3F–0x00544D56`. The current synthetic Kernel32 export image lacked this API, so the CRT selected its local compatibility fallback.
- Added an append-only Kernel32 HLE export with the documented two-argument stdcall/BOOL ABI. It initializes the existing 24-byte guest critical-section structure through the existing host-side lock registry; the spin-count argument is treated as a scheduling hint because the current runtime keeps game logic on one thread.
- Added a registry/image regression that resolves the new export from the synthetic PE, dispatches it, checks EAX/stack cleanup and validates the guest critical-section fields. Named export count increases from 219 to 220; earlier export indices remain unchanged.
- Code commits: `b7054b8b9145f42145bee9934c16910e593fef81`, `71026b1622436fdb68b855b88492746ed213c4fb`, `2a287d710c5909a0b26e176fd87e8bc3cb279f89`, `7263bb3d419a652ef01d5a01f7be8219310f09b3`, `1cac8e46329e7ba3a7047b5b28190564b42f4b99`.
- First automatic Fast Track attempt `#5167` was cancelled during the multi-file push sequence before jobs started. Host tests, XSDK/XEX2, and Xenia full-closure verification are therefore pending on the consolidated journal head. The existing PTD/TLS recursion is not yet demonstrated fixed; no G1–G12 gate is closed.

## 2026-12-08 — AUTO-FIX: make XAM input-release regression mandatory

- Fast Track #5174 exposed a brittle bootstrap-policy source anchor. Commit `99833599c272e90db13221058ad97f0770169a36` fixes the slice by anchoring to the actual `run_experimental_full_closure_pe_boot()` call and walking back to its controlling directive.
- Extended that policy test to assert the host neutralization branch for Guide/system UI and controller-unavailable frames.
- The standalone HLE runner previously compiled USER32 registry coverage but not `test_user32_hle.c`. Added the USER32 HLE test executable to the mandatory host suite so the new key-up/mouse-up regression is actually compiled and run.
- Fast Track #5175 (`47927912139`) is in progress; this exact additional test-runner change will trigger a fresh validation run. No gameplay or release gate is claimed closed.

## 2026-12-08 — AUTO-FIX: provide focused HWND in gamepad adapter tests

- The extracted XAM-to-Win32 adapter test checks queued `WM_MOUSEWHEEL` delivery. USER32 intentionally drops mouse messages when `user32_focus_hwnd == 0`; the original fixture initialized no focused target and therefore tested an invalid window state.
- Updated both adapter fixtures with distinct nonzero synthetic focused/active HWND values. This makes the test exercise the real queue contract without inventing a game window or gameplay callback.
- Runtime adapter code and controller mapping are unchanged. The updated host test is queued for Fast Track validation; no gamepad gameplay gate is claimed closed.

## 2026-12-08 — AUTO-FIX: isolate USER32 host-mouse queue regression

- Fast Track #5182 (`47929021877`) confirmed C17 compilation and earlier HLE groups pass, then failed at `test_user32_hle.c:147`: the host-pointer assertion assumed the USER32 queue was empty after the earlier PostMessageA scenario.
- The test now explicitly clears its synthetic message queue before entering the independent host mouse/click scenario. This preserves the production queue implementation and makes the asserted WM_MOUSEMOVE/WM_LBUTTONDOWN sequence deterministic.
- Runtime input and adapter code are unchanged. A new exact-head Gate-A run is required; no release/gameplay gate is claimed closed.

## 2026-12-08 — AUTO-FIX: validate per-thread MessageBoxA last-error

- Fast Track #5183 (`47929419945`) passed policy checks, PE ordinal parsing, dispatcher stress and earlier HLE groups, then `test_user32_hle.c` failed at the MessageBoxA assertion `context.last_error == 120`.
- The implementation uses Win32 per-thread last-error storage via the guest TLS thread record. The test read only the legacy context-level fallback and therefore used the wrong oracle.
- Updated the test to call `GetLastError` on the same guest CPU/thread after `MessageBoxA` and assert EAX=120. Runtime HLE code is unchanged.
- Exact-head Gate-A validation is required before promotion; no port or release gate is claimed closed.

## 2026-12-08 — AUTO-FIX: seed the original CRT critical-section bootstrap export

- Full-closure #171 (`47929752978`) passed exact PE extraction/import audit, zero-TODO PCRecomp lift, host object, Xenon PPC compile and isolated XEX2 link, but Xenia failed before the PTD/FLS TLS key was allocated.
- Original PE analysis traced the recursive path to the MSVC CRT's lazy `InitializeCriticalSectionAndSpinCount` resolver: it calls the guest custom `GetProcAddress` before its 36-slot critical-section table has been initialized. The guest resolver itself takes one of those uninitialized CRT locks, causing recursion through `0x0053F7A1/0x0053F6DE`.
- Added a fail-closed bootstrap helper that resolves `InitializeCriticalSectionAndSpinCount` from the already-built synthetic `kernel32.dll` export image and writes its registered guest dispatch VA into the PE-confirmed cache slot `0x01641EF4` before the original entrypoint is dispatched. All other guest `GetProcAddress` behavior remains unchanged.
- Added a PE bootstrap regression for successful export resolution/write and unknown-export rejection, plus source-policy checks for ordering and exact cache slot.
- This is a targeted bootstrap compatibility fix, not a gate closure. The next original-PE Xenia run must show whether the 36 critical sections initialize and whether CRT proceeds to the second FLS/TLS allocation. No JTAG/GOD/playable release is claimed.


## 2026-12-08 — AUTO-FIX checkpoint: record CRT TLS/PTD recursion after critical-section bootstrap

- Fast Track #5175 (run 47927912139) passed on source commit `99833599c272e90db13221058ad97f0770169a36`: host tests, `-fanalyzer`, R101, XSDK/XEX2 build and the brittle full-closure boot-policy test. The test now anchors its source slice to the actual PE boot call; controller input-release neutralization was retained. Xenia/full-closure and release jobs were skipped by the public-repository guard.
- Full-closure #171 (run 47929752978) passed exact PE extraction/import audit, zero-TODO direct-call lift, host-object compile, Xenon PPC compile and isolated XEX2 link. Isolated XEX2: 8,507,392 bytes, SHA-256 `dc9065144006c0174d1e8acee780cdd62212a707308b7d65f34455e42e6fa7d4`.
- Xenia log artifact 16110715001 (ZIP SHA-256 `a060770af2110cb28599598bad3d4f5cf82e88d00e57c23aa06569fca25c3fc8`) confirms the original PE entrypoint `0x005394D4` was dispatched and the guest main logic thread started. It then faulted with `0xC00000FD` at dispatch depth 1,024.
- The 24-byte CRT HeapAlloc failure is again downstream evidence, not proof of guest-memory exhaustion: the private heap had 50,280 bytes free but its 512-entry block table was full. TLS diagnostics show one successful TlsAlloc returning index 0 and 28 TlsGetValue calls, while the failing TlsSetValue index and PE PTD index global remain `0xFFFFFFFF`; the API cache index is 0. Do not increase heap metadata again without evidence.
- Next AUTO-FIX: trace the original PE instructions and guest memory writes from the successful TlsAlloc through the CRT/FLS fallback to the later TlsSetValue call. Determine why the allocated TLS index is not published to the PTD index global. Add a regression for the exact store/dataflow and only then rerun the original-PE Xenia closure. G4 remains partial; G5 and G1–G12 acceptance remain open. No playable JTAG/GOD release is produced.


## 2026-12-08 — AUTO-FIX: pre-seed Stronghold CRT static locks before constructors

- Inspected the exact owner-provided Stronghold HD 1.11 PE32 (2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`) and the full-closure Xenia log from run #174.
- Corrected the TLS interpretation: the single allocated Tls slot (index 0) correctly stores the fallback FlsGetValue guest thunk `0xF0000070`. The uninitialized PTD index `0xFFFFFFFF` is downstream of CRT constructor-time lock recursion; the guest has not yet reached the second TlsAlloc at `0x0053F282`.
- Exact disassembly shows CRT `0x0053F15C` resolves/falls back to Tls* and calls constructors at `0x005382...` before its own static lock setup `0x0053F62B`. The latter walks 36 records at `0x0063F2F0`, uses flag bitmap `0x000775DB` (14 enabled locks), and densely assigns 24-byte critical-section objects from `0x01641A48`. During an earlier constructor, `0x0053F7A1` attempts to create a missing lock through `0x0053F6DE`; that path uses lock 10 to protect allocation and recursively enters CRT HeapAlloc. This matches the repeating trace `HeapAlloc → 0x0053F7A1 → 0x0053F6DE → CRT heap`.
- Added a guest critical-section seeding API that reuses the normal HLE 24-byte guest layout and ownership registry. Added a fail-closed PE bootstrap helper: it validates every table pointer/flag and every pre-zeroed static object before modifying guest state, then seeds the dense pool according to the original CRT's exact iteration semantics. A sparse synthetic-table regression verifies dense slot assignment and rejects a mismatched flag bitmap without partial mutation.
- The full-closure boot path now prepares the 14 verified static CRT critical sections after resolving the original dynamic initializer export and before dispatching original PE entrypoint `0x005394D4`. The original CRT's `0x0053F62B` routine remains enabled and will reinitialize the same guest structures through the same HLE implementation.
- This is a source/binary-grounded runtime compatibility fix; acceptance remains pending exact-head host/XSDK/XEX2 validation and a new original-PE Xenia run. No gameplay or JTAG/GOD gate is claimed closed.


## 2026-12-08 — Make PE bootstrap CRT-lock regression mandatory

- Added the original Stronghold HD 1.11 36-record CRT lock bitmap `0x000775DB` to the PE bootstrap test. It asserts the 14 enabled table records point to consecutive 24-byte static lock structures, while disabled records remain null.
- Kept the sparse synthetic-table case and mismatched-mask fail-closed check, which confirms the helper does not partially mutate an incompatible guest layout.
- Wired `xbox360/tests/test_pe32_bootstrap.c` into `tools/tests/run_hle_host_tests.sh`, so Gate-A host testing compiles and executes the PE loader/bootstrap path on every qualifying commit.
- Exact-head CI is pending; this test promotion does not itself close any runtime or release gate.
