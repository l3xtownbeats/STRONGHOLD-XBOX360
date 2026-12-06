## 2026-12-06 — Real owner-source GM1/MAP corpus validation (local private source intake)

- Responded to the missing-private-input condition by retrieving the owner's three original archive files from ChatGPT Library (not synthetic fixtures): `Stronghold HD.rar` 132,672,590 bytes SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`; `Stronghold DE.rar` 166,014,178 bytes SHA-256 `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3`; `Stronghold 2001.rar` 91,185,404 bytes SHA-256 `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95`. All three archive hashes match the previously pinned source hashes.
- Fresh libarchive RAR5 extraction completed without errors. Actual extracted file inventory: HD 918 files / 247,952,164 bytes (180 GM1, 179 MAP, 534 TGX); DE 794 / 223,897,650 bytes (173 MAP); Stronghold 2001 859 / 171,999,740 bytes (199 GM1, 63 MAP, 503 TGX). Private all-file SHA-256/source-structure report: `stronghold_private_source_audit.json`, 486c47aad6f063fd5a2894753424412e3b28a7d68d41c1eb8dbfd8f774f90b5b.
- Retrieved the previously built real MAP corpus probe from workflow artifact 15964060903; independently verified its binary SHA-256 `3d832e7db638d9eb83f659d0032dd2d8845b68ad9eb039a4e5bbcbb69a32bef1` against its embedded checksum. Ran it against every freshly extracted original map: **415/415 PASS** (HD 179/179, DE 173/173, 2001 63/63). For each map, sections 1001, 1002, 1003, 1036 and 1037 were present, decompressed to their expected typed sizes, and passed CRC validation: total 2,075 section decodes / 2,075 CRC PASS, zero failures. This closes the local private MAP corpus spot-check previously skipped in CI; it does not close G6 runtime loading or G7 rendering.
- Same named `mission0.map` across HD/DE/2001 is byte-identical: 713,666 bytes, SHA-256 `ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4`; 78 directory sections; the five probed sections each passed decompression and CRC. Full per-map report: `stronghold_real_map_corpus_probe.json`, SHA-256 `b43060e70e2a62769b3d478e882092ad8d7c29160e3497834c0edbfefb97f21a`.
- Parsed the actual HD `gm/tile_land8.gm1`: 366,384 bytes, SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`; type 3, 512/512 entry records structurally valid, all payload ranges in bounds, each first 512-byte diamond consumed exactly. Reconstructed the 512 30×16 RGB555 tiles into 983,040 bytes RGBA8; output SHA-256 `2aee8c5cbea3c6efaa18f790089fb24d6b898eaba28fd71e6b30453428707aee`. Generated a private 960×256 32-column atlas for visual inspection; atlas SHA-256 `de93337eb1317651b44e9a5f2122351de56ed32c13ca4d77fdc5632f60402fff`. GM1 check JSON SHA-256 `c9ddfa4c4bc5d932d1e4013c4eb26cf34c1e1fa602c4bfcac3a90ef4e7d8f484`.
- Scope boundary: this is real-source parser/CRC and GM1 base-diamond decode evidence, not the independent pinned-MIT 512-record pixel oracle comparison. G3 stays partial. The CI private-source repository mount remains unconfigured; local evidence does not imply GitHub Actions can access the archives. The current XEX has not been rerun with the extracted game data mounted; Xenia's 2-color diagnostic HUD finding remains unchanged. No playable gate is newly closed.
- Next: use the validated real MAP/GM1 data to implement and test the authoritative section-1002 global-record → GM1 resource/entry crosswalk and feed the real MAP layer into the existing scene/render path; separately restore private CI source mount for reproducible G3 oracle comparison. Keep original assets and derived artwork private; do not commit them to public Git.

## 2026-12-06 — Xenia artifact audit and STATE reconciliation (run 47616976898)

- Audited the completed Fast Track run on code commit `8627e217d045ff8445087062e621721716ca9efc`; workflow conclusion SUCCESS (run 47616976898). Gate-A/XSDK/XEX2, host tests, GCC `-fanalyzer`, R101, 44-volume source lock, host GM1/MAP fixtures and Aurora packager smoke passed.
- Build artifact 15973134106: ZIP 367,000 bytes, SHA-256 `1cb897a4e0e92be84c999bcb5c5de2f95e6dd8a1be3567782f066ac2dc4e9e1a`. Contains exactly one executable `build-xbox360/StrongholdHD.xex` (831,488 bytes). XEX SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`; Title ID `0x53545250`; XEX2 retail structural check PASS. ccache: 75/75 hits, 0 misses.
- Xenia artifact 15973169227: ZIP 28,552 bytes, SHA-256 `8d99ad8fa6c8355c964a4c2891318447a7fdb00945527f912332ccb650b7033d`. Exact XEX boot survived 15 seconds; no fatal crash marker. Screenshot SHA-256 `925748acea6f41fde8d7ab5b31b20a379e2ab3154a86b31628cb4d2d4dba8e33`; host log SHA-256 `d9e449bdf2264fdbcf105561abf6efebbde3abff13039b723a1d2a0b2de15d1b`.
- Visual audit: 1280×720 capture, 1280×694 viewport, nonblack ratio 100%, **exactly 2 unique colors**. Screenshot displays only diagnostic HUD: `CORE DATA 0/5`, MLB/TEX missing, image not found, fallback Russian text `ЯЯ`, menu catalog and mission text unavailable. Workflow marks this Xenia job SUCCESS because the process survived the 15-second smoke; it is **not** graphics/gameplay acceptance and does not close G5 or G7.
- Gate-B private MAP/full-GM1 spot-check and G3 private 512-record GM1 pixel comparison were skipped because the private source corpus is not mounted in CI. v1.0 publication was skipped by RELEASE-LOCK. Release ledger: 1/11 closed; final release unauthorized. Existing diagnostic pre-N is not a playable JTAG release; GOD remains blocked.
- Corrected stale STATE session data from the earlier bootstrap checkpoint and recorded final job outcomes, artifact hashes, screenshot/log hashes, gate states and next queue. No mandate gate was newly closed. Overall G1 remains partial (CFG 96.41%, 128 BSS targets and 509 register-indirect CALL targets unresolved); G4-G12 remain open.
- Next: continue G1 exact CFG recovery and resolve BSS roots/indirect calls; restore private source mounting for Gate-B/G3. No claim of original entrypoint or playable game.

## 2026-12-06 — vFINAL Fast Track completion and Xenia evidence (run 47616976898)

- Reconciled the run against code head `8627e217d045ff8445087062e621721716ca9efc`; workflow conclusion SUCCESS.
- Passed: 44-volume owner-source lock; deterministic host GM1/MAP fixture and Aurora packager smoke; Gate-A regression/host tests; GCC `-fanalyzer`; R101 NAND/flash source gate; pinned XSDK dependency/toolchain setup; native XEX2 build; normalized distribution and one-XEX package validation.
- Verified XEX: `StrongholdHD.xex`, 831,488 bytes, Title ID `0x53545250`, SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`.
- Downloaded and inspected artifacts: build `15973134106`; normalized `15973633824` (ZIP SHA-256 `c87231b20b1a96771101173729111fdabb0ad52a9fa0039bd00fe7b64709e159`); distribution `15973658625` (ZIP SHA-256 `5f832b99fb884de541ae159f96ddb2e4ad4037e457bedcd75f642ee536a58b15`). Nested `StrongholdHD-XEX2-FreeBoot.zip`: 357,795 bytes, SHA-256 `76067c03aba00ac53565504378bd093616b723fa32105f800261c77818b2706c`; exactly one executable, same XEX SHA.
- Xenia Canary smoke job completed SUCCESS and screenshot/log artifact `15973169227` was inspected. Capture 1280×720, viewport 1280×694, nonblack ratio 1.0 but exactly two colors. Screenshot is diagnostic HUD only: CORE DATA 0/5; MLB/TEX missing; image not found; Russian fallback `ЯЯ`; menu catalog and mission text unavailable. No original Stronghold menu, map, game loop or gameplay is running. Process/boot smoke is not G5 acceptance.
- G3 private GM1 reference and Gate-B private MAP/GM1 spot-check were skipped because the private source corpus is not mounted in CI. No mandate gate closed; G1 remains partial, G3 remains research-only/partial, G4-G12 remain open. No playable JTAG or GOD release is authorized.
- Next engineering work: G1 exact recovery of 128 BSS CFG roots, four BSS tables (including `0x0071CC80` index-64/backing-range mismatch), 509 register-indirect CALL sites and remaining 3.59% `.text` gap; parallel G3 raw-80 x87 arithmetic with independent differential tests.

## 2026-12-06 — Autonomous vFINAL-MAX sprint checkpoint (run 47616976898)

- Re-read STATE.json, CHANGELOG-AUTO.md, gates.status and reconciled the live `main` head: `8627e217d045ff8445087062e621721716ca9efc`. The previous STATE checkpoint was stale at `c8ff3994...`; this checkpoint records the live head and active workflow.
- Fast Track run 47616976898: 44-volume owner-source archive lock PASS; host GM1/MAP fixture and Aurora packager smoke PASS; Fast regression checks, host tests, host static analysis (`-fanalyzer`) and R101 NAND/flash source gate PASS.
- At journal time, XSDK dependency installation was still in progress. XSDK compilation, XEX2 generation and Xenia smoke were not yet verified in this run; no new executable hash is claimed.
- G3 reference and Gate-B private source spot-check were skipped because the private source corpus is not mounted in CI. No mandate gate is closed by this checkpoint. G1 remains partial; G2/G4-G12 remain pending; G3 remains research-only/partial.
- Existing 831,488-byte XEX (`3fdacab...`) remains diagnostic-only. It does not execute the original PE32 entrypoint or original game loop. No JTAG/GOD release is authorized.
- Next: finish and inspect run 47616976898, capture XEX2/Xenia evidence, then continue G1 exact CFG recovery. This is a progress checkpoint, not a 40-minute sprint acceptance.

## 2026-12-06 — Add Stronghold DE high-resolution visual assets to the Xbox 360 bake path

- Audited the owner-supplied Stronghold DE archive: 166,014,178 bytes, SHA-256 1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3; 794 extracted files / 223,897,650 bytes.
- Selected five full-screen artworks: CampaignMap, SiegeTrailMap, SiegeTrailMap2, victory_banquet and victory_military_small.
- Downscaled each from 3840x2160 to 1280x720 with FFmpeg 7.1.5, Lanczos, preserved aspect ratio, encoded to existing SHBE v1 RGBA8, and checked dimensions, payload size and CRC. Each runtime image is 3,686,424 bytes, below the 8 MiB SHBE loader cap.
- Added optional `game:/data/bake/de-campaign-map-720p.shbe` as the first primary startup image candidate. Existing Stronghold 1 images remain unchanged fallbacks if the private DE file is not staged.
- Prepared four additional SHBE images for future siege/campaign transition and victory screens. They are not claimed active until those original UI state transitions are connected.
- Retained DE logos, four 800x1200 portraits, eight credits sprite-like sheets and 94 unique Help illustrations as reference/source PNGs. Credits sheets are not wired as sprites because frame rectangles, animation metadata and semantic bindings have not been verified.
- Built local private package `StrongholdDE_Xbox360_VisualPack.zip` (48,559,529 bytes; SHA-256 55f222732b9ea0504660c5d127f91e1e37ed4f5cea92d9d9e2d2118d23061515); ZIP CRC and per-entry SHA-256 cross-check PASS.
- No proprietary image payload or original archive was committed to public Git. No original archive was modified. Visual rendering remains unverified until the private SHBE is staged and Xenia/console screenshot evidence is captured.

## 2026-12-06 — Live-main baseline reconciliation and PCRecomp lift safety audit

- Re-read `STATE.json`, `gates.status`, `xbox360/CMakeLists.txt`, `main.c`, `pe32_bootstrap.c` and the current Fast Track workflow from `main`.
- Corrected a stale mandate assumption: the current production CMake target is already named `StrongholdHD`, sets `OUTPUT_NAME "StrongholdHD"`, and passes through `xsdk_add_xex`; its comment explicitly confirms there is no alias/copy target. No duplicate `default.xex` is created by this target.
- Reconciled two different import counts: 84 was the diagnostic XEX2 import count; the original Stronghold HD 1.11 PE32 has 185 imports (180 named + 5 ordinal) across 14 DLL descriptors. The original PE32 runtime resolution remains only 123/185 by static name binding, not semantic or dynamic-call proof.
- Audited pinned PCRecomp revision `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`. The CPU-struct lifter `tools/lift/lift32_cpu.py` is the appropriate x86-32 path. The generic `tools/lift/translator.py` is unsafe for production because lift exceptions are converted into placeholder `FAILED` function bodies that still enter the dispatch table.
- Recorded the fail-closed adapter requirements in `docs/PCRECOMP_HD111_INTEGRATION_AUDIT.md`. No lifted game code was generated or integrated in this audit; no playable release gate is claimed closed.
- The production `main.c` still runs the diagnostic asset-probe path and does not invoke the PE32 bootstrap or execute the original entrypoint. JTAG/GOD release remains unauthorized.

## 2026-12-06 — Automate exact HD 1.11 PCRecomp recursive CFG recovery

- Module: original PE32 analysis / pinned PCRecomp toolchain.
- Added a dedicated Actions workflow that reads the owner-authorized 23-volume HD archive set without modifying, renaming, moving or deleting any source archive. It first verifies the Git blob lock for all 44 HD + HD VIDEO volumes.
- The workflow extracts the HD archive only into a disposable runner working directory, verifies the exact `Stronghold.exe` identity (2,787,616 bytes; SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`), then runs the pinned PCRecomp recursive-descent disassembler with full basic-block output.
- It uploads the function catalog, bounds list and recovery manifest as a CI artifact. It fails if the PE AddressOfEntryPoint at `0x005394D4` is absent from the recovered catalog.
- This is CFG/function-recovery evidence only. It does not lift or execute game functions, wire the entrypoint, or close gameplay/release gates.
- The local container has no network access and lacks Capstone/pefile/Unicorn; the workflow installs the pinned analysis dependencies in GitHub Actions. Original Library and GitHub archive inputs were read only.

# CHANGELOG-AUTO

## 2026-12-06 — Repair archive-lock regression and Fast Track sparse checkout

- Module: CI source-archive integrity / Fast Track preflight.
- Verified that the source-archive lock job matched all 44 owner-authorized RAR Git blob identities against `ARHIVE_LOCK.json` before its synthetic mutation test.
- Diagnosed two harness defects: the Fast Track GATE-A sparse checkout omitted root `ARHIVE_LOCK.json`; the archive-lock test was stale and invoked the verifier in a disposable Git fixture without generating a matching synthetic lock. The archive-lock workflow also did not need any real archive payload to run this test.
- Updated the GATE-A sparse checkout to include only the root lock metadata, not to unpack or mutate source RARs.
- Reworked `test_verify_archive_lock.py` to create two disposable synthetic RAR files, pin their Git blob IDs in a temporary lock, verify the baseline, mutate only the synthetic HD file, and assert that the verifier rejects it.
- Original owner archives under `ARHIVE/` were not opened for writing, moved, renamed, deleted, or modified. Their 44 Git blob identities remain the immutable baseline.
- CI rerun is required; this commit does not claim Fast Track or release gates passed.

## 2026-12-06 — Full private archive extraction and cross-edition comparison

- Module: private source intake / asset provenance / compatibility corpus.
- Used system libarchive 3.7.4 to extract the actual RAR5 archives into separate private working trees. All entries were read to completion without archive/read errors; generated private per-file SHA-256 inventories:
  - HD: 918 files / 247,952,164 extracted bytes; manifest SHA-256 `2cbb66d7cd9f507813aba931b7f37476b39b7d220eb0e89c8a60f58ce6374845`.
  - Stronghold 2001: 859 files / 171,999,740 bytes; manifest SHA-256 `7fb03d39eb9edf351cf61cd307eabe8e29cf823f8d31a1603945f10c31e82dda`.
  - Definitive Edition: 794 files / 223,897,650 bytes; manifest SHA-256 `47f4ebf234d032ac35a0e1780fd0887af05b6f1037bbfeeb2c8517a216cd2367`.
  - Streaming Assets: 368 files / 9,106,084 bytes; manifest SHA-256 `9f683e22113866258ad8c241737a16b504374a348a7a26d9d8acce46d1f8e3ec`.
- Extracted HD `Stronghold.exe` matches the pinned 2,787,616-byte PE32/i386 source exactly: SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Fresh HD↔2001 comparison reproduced the audited compatibility:
  - MAP: 54 same-path byte-identical; 9 renamed originals also found byte-identically by SHA-256; 63/63 original MAP payloads exist in HD.
  - GM1: 179/180 same-path files identical; one changed UI atlas remains separately versioned.
  - TGX: `gfx` 479/481 shared files identical (two changed); `gfx8` 21/21 identical.
- Fresh HD↔DE MAP comparison: 104 same-filename maps; 95 byte-identical and 9 different; 75 HD-only and 69 DE-only. DE remains a supplemental corpus, not a drop-in replacement for HD gameplay assets.
- No proprietary source binaries or derived imagery were added to public Git. GitHub Actions still cannot mount ChatGPT Library files; the private-source CI lock remains open.

## 2026-12-06 — HD Russian runtime package and gamepad V5 validation

- Module: runtime localization resources / controller-core candidate intake.
- Selected `Stronghold_HD_RU_Runtime_Text_V3.zip` from Library (77,629 bytes; SHA-256 `9700e6979fff146ea3041497360e430b42c74ebd90da0f05484f57058097d5d6`). All 9 entries in its SHA256SUMS manifest matched.
- Extracted and ran the package's pinned verifiers:
  - `data/sh.tex`: 201,022 bytes; SHA-256 `f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae`; PASS; 249 sections, 2,874 records, 2,804 Russian Cyrillic records, zero untranslated “Free text line” placeholders.
  - `data/stronghold.mlb`: 81,526 bytes; SHA-256 `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`; PASS; 384 records, 209 non-empty Cyrillic records.
- Rejected the older Library-root `stronghold.mlb` (80,842 bytes; SHA-256 `daa2951e04dc473d04e17e8f50c5493658c8acd083c70ec291e49bb7312222ed`): V3 README explicitly supersedes it with the 81,526-byte HD-layout candidate. Also rejected the unrelated `locale_ru.shlc` overlay for this runtime because its 3,178-slot source layout does not match the HD 2,874-record `sh.tex`.
- Selected `Stronghold_Gamepad_Control_Core_v5_ActionCommit.zip` (49,153 bytes; SHA-256 `12a82acd3b27e1d7ca7028bc6a54a425b42a640a1627df782b4f08120617cbae`). Independent local CMake/CTest: Release 7/7 PASS, AddressSanitizer 7/7 PASS, UndefinedBehaviorSanitizer 7/7 PASS.
- Controller package is a platform-neutral C++11 candidate, not integrated into the XDK XEX. Its current Y/D-pad/RT routing conflicts with the user's approved mapping, so it is not merged unchanged. Native XDK polling and real Stronghold build/order callbacks remain unbound.
- These resource and host-test passes do not prove in-game text coverage, gamepad acceptance, or physical-console behavior.

## 2026-12-06 — User Library source retrieval and provenance check

- Module: private source intake / release-input selection.
- Retrieved the user's Library archives into the current working session and independently recalculated SHA-256:
  - Stronghold HD.rar — 132,672,590 bytes — `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`.
  - Stronghold 2001.rar — 91,185,404 bytes — `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95`.
  - Stronghold DE.rar — 166,014,178 bytes — `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3`.
  - Streaming Assets.rar — 8,254,261 bytes — `35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4`.
  - Stronghold.exe — 2,787,616 bytes — `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Stronghold HD.rar and Stronghold HD_2.rar are byte-identical (same size and SHA-256); the duplicate is excluded from processing.
- Reviewed Stronghold360-build-REV93.zip: it contains multiple executable files, including `default.xex`, legacy and diagnostic XEX targets. Rejected it as a release payload; it is historical diagnostic evidence only.
- Existing source audit records complete HD/2001/DE archive manifests and asset comparisons. This session verified the raw archive and executable hashes, not a fresh extraction of every RAR entry.
- CI boundary: Library files are available in this ChatGPT session but are not mounted into GitHub Actions. Keep private-source CI and final-release gates open; do not publish proprietary assets to public Git.
- Current main head at intake: `ff86a632f32f764f9e73f5ce57b65b536707a5cc`; Fast Track run `47593061248` was pending at the time of inspection.

## 2026-12-06 — LOGIC gate preflight: original PE32 execution

- Module: Stronghold HD PE32 loader/bootstrap, Win32 HLE import binding, static recompilation path.
- Finding: the original HD executable is a Windows PE32/i386 image, not a Xenon PPC executable. The production `main.c` does not invoke the PE32 bootstrap; the bootstrap dispatches only explicitly registered lifted functions. The current XEX2 therefore remains a native diagnostic scaffold and does not execute the original Stronghold game logic.
- Import census: the HD PE imports 185 symbols (180 named plus 5 ordinal). The current Win32 HLE registry and clock layer expose 153 binding entries, covering KERNEL32, USER32, GDI32, DDRAW and WINMM. There are 60 imports from SHFOLDER, COMDLG32, ADVAPI32, SHELL32, OLE32, BINKW32, MSS32, WSOCK32 and DPLAYX for which the current runtime has no module registrations; full PE import binding cannot succeed yet.
- Tool decision: use the PCRecomp x86-32 CPU-struct lifter for this PE32 input. XenonRecomp/UnleashedRecomp are not the correct input-architecture path. Generated C still needs the project's bounded guest-memory ABI, big-endian Xenon adaptation, and verified x87/SSE/MMX coverage before it can enter the production target.
- Verification: Fast Track run `47590842741` on commit `47829a826496d855513ca345d352de66117ae059` passed host tests, XSDK XEX2 build/inspection, release packaging and the Xenia 15-second process-survival smoke. The XEX2 is 811,008 bytes, SHA-256 `30450351316650e75238c87cfb9a066e9bed0a29671fa5908fe3cf7f069285cf`. ccache reported 74/74 hits. The top-level distribution and nested FreeBoot ZIP each contain exactly one `StrongholdHD.xex`, with matching hashes.
- Release status: LOGIC remains open; this is not a playable JTAG/GOD release. The authoritative ledger still has final release authorization false and M-GOD pending; the private-source lock remains awaiting a CI-accessible private source.

## 2026-12-06 — Release packaging verification

- Module: `tools/release/package_distribution.sh`, `tools/release/package_prerelease.sh`.
- Symptom: Fast Track host-test gate failed after split archive reconstruction; `sha256sum -c SHA256SUMS.txt` could not find the deliberately unpublished whole ZIP.
- Root cause: split-mode package metadata retained the canonical whole-archive digest, but the packager removed the whole ZIP before validating the manifest as if every entry were a separately published file.
- Fix: split-mode checksum validation now uses `sha256sum --ignore-missing`; the whole archive digest remains mandatory and is independently verified by `verify_split_release.py` from all volume hashes, sizes, and reconstructed ZIP CRC. Single-file mode retains strict checksum validation.
- Additional review fix: package scripts now branch on the recorded `split` flag. For split packages they compare the source archive with the temporary reconstructed ZIP; for non-split packages they compare with the published ZIP. This avoids comparing a nonexistent reconstruction path in single-file mode.
- Commits on `main`: `5b850258cda56d72a711447350be4a746d21d733`, `9aa66255a15b19beda1684d687af92da830de419`.
- Verification: the earlier CI run `47588664505` confirmed source-policy and smoke jobs pass, and isolated the host-test failure to this checksum step. The new commits have not yet produced a fresh CI run; fix is committed but not CI-verified.
- Release impact: no XEX2 artifact or playable release is claimed from this change.

## 2026-12-06 — FIX-CI / public asset exposure containment

- Module: public source policy, ARHIVE inventory, CI policy tests.
- Symptom: 44 original Stronghold HD and HD VIDEO RAR volumes were tracked in the public Git tree; CI explicitly allowed them under ARHIVE.
- Root cause: `test_public_asset_exclusion.py` and `ARHIVE_LOCK.json` encoded a public-archive exception, contrary to the code-only repository requirement.
- Fix: remove all 44 RAR payloads from the current public tree; replace the allow-list with a deny-all public payload policy; update CI checks and ARHIVE documentation. Source archives remain in the user's Library and are not deleted there.
- Verification: Fast Track CI triggered by this commit.
- Limitation: this GitHub integration cannot rewrite repository history or create/configure a new private repository. Historical blobs remain reachable until an authorized Git remote credential and private destination are available.

## 2026-12-06 — FIX-CI cycle 1: policy fixture failure

- Module: `tools/tests/test_verify_archive_lock.py`.
- Symptom: the first CI run after removing the 44 public RAR volumes failed in the old synthetic archive-lock test.
- Root cause: the fixture still created and expected an allow-listed public RAR archive and asserted the retired `.github/workflows/archive-lock.yml` workflow.
- Fix: replace the old allow-list fixture with a code-only acceptance test and a synthetic RAR rejection test against the new public-source policy.
- Verification: rerun Fast Track CI on the follow-up commit.

## 2026-12-06 — FIX-CI cycle 2: distribution package identity mismatch

- Module: FreeBoot distribution and diagnostic prerelease packagers.
- Symptom: host test suite failed at `verify_release_assets.py` with `RELEASE_ARCHIVE.json does not describe the requested archive`.
- Root cause: the release tests had been renamed to the canonical project identity, but both packager scripts still emitted an obsolete folder name and archive metadata.
- Fix: align the staged directory, archive names and restore instructions with the single canonical `StrongholdHD` project identity.
- Verification: Fast Track CI rerun on this commit; XEX2 step remains gated on host tests.

## 2026-12-06 — NATIVE BUILD milestone verified; source-history cleanup remains open

- Module: public source policy, XSDK build, XEX2 inspection, Xenia Canary smoke.
- Symptom: the previous public tree exposed proprietary RAR payloads and the native executable had no verified CI build.
- Root cause: source archives were committed in earlier revisions; the current source-policy test only inspects the checked-out tree, while private assets are not yet pinned/mounted for CI.
- Fix: current public tree no longer tracks game payloads; the source policy rejects payload extensions in the current tree. The production CMake target emits the canonical `StrongholdHD.xex`; README source/provenance statements were corrected.
- Verification on commit `e19200e8aaf985d7c6702ebdc3e5529f3781b458`, Fast Track run `47589603532`: source-policy PASS; host tests PASS; GCC static analysis PASS; R101 PASS; pinned XSDK build PASS; XEX2 inspection PASS; Xenia Canary exact-artifact 15-second process-survival smoke PASS.
- Artifact: `StrongholdHD.xex`, 811,008 bytes, SHA-256 `30450351316650e75238c87cfb9a066e9bed0a29671fa5908fe3cf7f069285cf`; Title ID `0x53545250`; 2 import libraries; 3 sections; 84 imports.
- Xenia boundary: process remained active for 15 seconds without fatal crash markers. This does not prove correct gameplay, rendering, campaign execution, or hardware compatibility.
- Remaining blockers: historical Git blobs have not been purged; no private asset repository/commit/manifest is configured; real-asset GATE-B and G3 skipped; gate ledger reports 1/11 closed; M-GOD pending; no physical console evidence.
- Release impact: this is a validated native XEX2 diagnostic scaffold, not a playable JTAG/GOD release. Do not mark LOGIC, DATA, GAMEPAD, SAVE/LOAD or console acceptance complete.

## 2026-12-06 — release integrity: enforce one canonical XEX

- Module: diagnostic pre-release workflow and archive regression tests.
- Symptom: the GitHub Release upload list still named four K1–K4 diagnostic XEX files although the canonical packager stages only `StrongholdHD.xex`.
- Root cause: stale upload entries remained after the project consolidated the release payload to the single primary title.
- Fix: removed all K1–K4 executable paths from the diagnostic Release upload list; strengthened the workflow policy test to reject their reintroduction; strengthened the split-package test to enumerate every `.xex` member and require exactly `StrongholdHD/StrongholdHD.xex`.
- Verification: source-level diff and package-test syntax inspected. A new Fast Track run has not yet been returned for these API-created commits; do not mark this change CI-verified until the workflow run completes.
- Release invariant: the packaged diagnostic ZIP is required to contain exactly one executable, `StrongholdHD.xex`. This does not turn the current diagnostic scaffold into a playable game or a JTAG/GOD release.

## 2026-12-06 — Aurora single-executable release guard

- Module: `tools/release/package_aurora.sh`, `tools/tests/test_public_asset_exclusion.py`.
- Symptom: the Aurora ZIP packager accepted an input folder containing additional executable files, even though the release contract permits only `StrongholdHD.xex`.
- Root cause: the packager checked that the canonical XEX existed but did not inventory other executable formats before archiving the folder.
- Fix: reject any folder whose executable inventory is not exactly one file at `StrongholdHD/StrongholdHD.xex`; reject alternate executable formats and non-primary XEX payloads. A functional test accepts the canonical file and rejects constructed legacy and helper executables.
- Verification: source read-back confirms the guard and test are committed. A fresh Fast Track run is required; no passing CI or Aurora release artifact is claimed yet.
- Release impact: closes an input-validation gap in Aurora packaging; does not establish a playable game or physical-console compatibility.

## 2026-12-06 — Fast Loop: add incremental Xenon object cache

- Module: XSDK/Xenon compiler pipeline.
- Symptom: the pinned XSDK compiler toolchain was cached, but project C object compilation had no persistent compiler cache between commits.
- Root cause: CMake invoked the cross-compiler directly without a compiler launcher.
- Fix: install ccache in the XSDK dependency step; cache `.cache/ccache` keyed by runner, pinned XSDK revision and commit with a stable restore prefix; configure CMake with `CMAKE_C_COMPILER_LAUNCHER=ccache`; record per-build cache statistics.
- Verification: workflow and policy-test changes are committed. The next Fast Track run must verify the compiler launcher and cache restore/save path before calling this optimization validated.

## 2026-12-06 — canonical executable naming cleanup

- Module: CMake target metadata and release-policy tests.
- Fix: set the primary target's `OUTPUT_NAME` explicitly to `StrongholdHD`; replace retired-name-specific assertions and fixtures with generic single-executable invariants. The release policy now checks only that the published executable path is the canonical one.
- Verification: the next Fast Track run must pass CMake configuration, host policy tests, XEX2 build and Xenia smoke. No release output may contain a second executable.

## 2026-12-06 — Xenia startup screenshot evidence

- Module: Xenia Canary smoke and CI evidence capture.
- Symptom: the Xenia smoke only recorded 15-second process survival and logs; it did not retain the requested startup screenshot.
- Fix: install Pillow in the Xenia job, capture the 1280×720 Xvfb display while the exact primary XEX is running, and upload the PNG plus SHA-256 with the smoke logs. Add workflow-policy assertions for the capture dependency and artifact.
- Verification: the next Fast Track run must prove screenshot capture, PNG validity and Xenia survival before this evidence step is considered closed.

## 2026-12-06 — release integrity: remove duplicate standalone XEX assets

- Module: F-1 distribution, diagnostic pre-release, final Release manifests and workflow upload lists.
- Symptom: the outer distribution and GitHub Release asset sets included both the folder ZIP and a separate top-level copy of the same executable.
- Root cause: both packagers materialized `StrongholdHD.xex` as a standalone asset after already placing it inside `StrongholdHD/StrongholdHD.xex` in the folder archive.
- Fix: keep the executable only inside the F-1 folder ZIP; remove top-level executable copies from package output and upload lists; reject standalone executable entries in the release-asset manifest; make the ZIP verifier require exactly one `StrongholdHD/StrongholdHD.xex` member; add regression tests for both packagers and all Release upload lists.
- Verification: pending the next Fast Track run. The previously inspected artifact is diagnostic only and exposed this duplicate-asset defect; it is not a playable release.

## 2026-12-06 — package regression test repair

- Module: distribution split-package regression test and release-asset verifier test.
- Fix: rewrote the distribution test as a clean end-to-end split/restore test; added explicit rejection of top-level executable assets; corrected the release-asset verifier fixture to accept a ZIP and reject a standalone XEX; removed the final-release preflight's obsolete standalone-XEX requirement.
- Verification: the next Fast Track run is authoritative for both packagers, ZIP reconstruction and the single-embedded-XEX invariant.

## 2026-12-06 — split verifier scope correction

- Symptom: the new single-XEX rule rejected the generic `fixture.zip` used by the split-volume unit test.
- Root cause: the rule was applied to every ZIP handled by the generic split verifier, not only StrongholdHD release archives.
- Fix: require exactly `StrongholdHD/StrongholdHD.xex` only for the two named StrongholdHD folder-package archives; preserve generic ZIP reconstruction tests for unrelated fixtures.
- Verification: the next Fast Track run must pass both generic split-volume tests and the StrongholdHD package-specific single-XEX tests.

## 2026-12-06 — release validator aligned to archive-only XEX contract

- Finding: Fast Track run `47592054841` failed two milestone-runner tests because `validate_distribution()` still required a standalone staged `StrongholdHD.xex` and compared that duplicate with the ZIP payload. This contradicted the single-executable release contract: the canonical XEX belongs only at `StrongholdHD/StrongholdHD.xex` inside the F-1 ZIP.
- Fix: remove the standalone XEX from the required release-asset/checksum inventory; validate XEX2 magic on the embedded ZIP member; update the regression test to assert that no top-level XEX is staged and that a corrupted embedded XEX is rejected.
- Commits: `9f934bf4445c03e64f456089074706e2e7af3a7b` (validator), `f1415930cbf76bb9ef6614983bbea33a9ab0a8c9` (tests).
- Verification: Fast Track runs `47592173946` and `47592182167` were triggered; CI result is pending at this changelog entry. Do not mark the fix verified until the test and build jobs complete.
- Port status unchanged: the current XEX2 is a diagnostic native scaffold; original PC Stronghold game logic is not yet executing.

## 2026-12-06 — milestone test expectation aligned with fail-closed checksum order

- Symptom: the corruption test expected a downstream XEX2-magic diagnostic after replacing the ZIP payload without updating its signed-by-hash release metadata.
- Root cause: the validator correctly rejects the archive SHA-256 mismatch before opening the corrupted member, so the XEX2-magic branch is unreachable in that fixture.
- Fix: assert the earliest security boundary (archive checksum mismatch) and rename the test accordingly. The valid-package path separately verifies embedded XEX2 magic.
- Verification: the next Fast Track run must pass the complete host regression suite.

## 2026-12-06 — STATE bootstrap for vULTIMA-PORT

- Created root `STATE.json` as the machine-readable session handoff. It records the current `main` baseline, diagnostic XEX2 identity, actual gate ledger state, PE32/x86 guest architecture, Xenon PPC target, explicit guest/target endian boundary, recompilation selection, and unresolved release blockers.
- `gates.status` remains the detailed release-gate authority; `STATE.json` summarizes it and names the active queue.
- Architecture correction: the source is x86-32 PE32. `XenonRecomp` accepts Xbox 360 PPC guest code and is not the correct lifter for this PC executable. The selected x86-32 CPU-struct path is `PCRecomp` (`lift32_cpu`) with the existing experimental bounded guest-memory adapter; no generated full-game code is yet linked or accepted.
- The previous CI attempts were cancelled as newer commits superseded them. A fresh Fast Track run on the final state/changelog commit is required; no gate is closed by this bookkeeping change.


## 2026-12-06 — Fast Track CI green; diagnostic artifact staged

- Module: pinned Xenon XSDK build, XEX2 inspection, release packaging, Xenia Canary smoke.
- Main head tested: `ecd703aecb0623af02c9ba4e94525816b5c9a159`; Fast Track run `47592392718` completed with conclusion `success`.
- Verification: host regression tests PASS; GCC static analysis PASS; R101 PASS; XSDK XEX2 build PASS; XEX2 inspection PASS (Title ID `0x53545250`, 2 import libraries, 3 sections, 84 XEX imports); exact XEX2 remained active in Xenia Canary for 15 seconds at 1280×720; startup screenshot captured and validated as 1280×720 PNG. ccache recorded 74/74 hits.
- Executable: `StrongholdHD.xex`, 811,008 bytes, SHA-256 `30450351316650e75238c87cfb9a066e9bed0a29671fa5908fe3cf7f069285cf`.
- Xenia screenshot SHA-256: `bfe761235baead1d9cdadf7155b449aa540f776394d98160e5eb318c6af5ffbe`.
- Distribution staging: `StrongholdHD-XEX2-FreeBoot.zip`, SHA-256 `f96bd45f67c03bab21b715fddb6a1979ecda06e992f7aa0351a844a17c3777f6`; ZIP integrity test passed and the package contains exactly one `StrongholdHD/StrongholdHD.xex`. Artifact is CI staging/pre-N only; it is not a public JTAG game release and contains no original game data.
- Skipped: private real-asset G3 and GATE-B checks; final release lock and v1.0 publication. No playable game is claimed: original PE32 entrypoint/game loop remain unwired, and menu/gameplay/controller acceptance is absent.
- Artifact IDs: build `15962718429`; normalized XEX `15962579653`; distribution `15962524842`; Xenia evidence `15963128245` (workflow run `47592392718`).
- State: updated `STATE.json` in commit `359dcc316b22fb95c700ba31ebd3a4fe184fed69`; release remains unauthorized. Next: reconcile the STATE/gate-ledger schema discrepancy, then continue PE32 recon and PCRecomp integration in tested batches.


## 2026-12-06 — execution-path audit and gate-ledger reconciliation flag

- Audited `xbox360/main.c`, `xbox360/pe32_bootstrap.c`, `xbox360/recomp_dispatch.c` and `xbox360/CMakeLists.txt` at current main. The production title remains the native asset/renderer probe. The CMake source list links the PE32 bootstrap and HLE, but the build file explicitly documents the bootstrap as dormant; `main.c` does not load the original PE32 executable or dispatch its AddressOfEntryPoint. The bootstrap's `execution_ready` becomes true only when a lifted function is registered at the exact PE entry VA. No such entry registration is currently wired.
- The current PE32 bootstrap correctly refuses execution when imports remain unresolved and requires an attached guest CPU, but that infrastructure is not equivalent to a functioning lifted game. The existing PCRecomp preparation script explicitly produces a function catalog only and does not compile or execute lifted C.
- Evidence correction: the `84` import count reported by the successful XEX2 inspection belongs to the XEX's Xbox import metadata. The pinned original PC Stronghold.exe PE32 inventory is a separate input and the recorded source audit reports 185 PE imports (180 named + 5 ordinal); do not conflate these counts.
- Ledger audit: `gates.status` currently defines G1–G10 and map/GM1/source-lock release conditions, whereas `STATE.json` has a shortened G1–G9/M_GOD summary. No gate closure has been inferred from this discrepancy. Reconciliation is now an explicit blocker in STATE.
- No code-path change was made during this audit. JTAG remains unauthorized; no playable game, menu interaction, campaign execution or controller UX gate is claimed.
- State updated in commit `dca735abdc8298c62653eb5a50cc22280f2be3c0`.


## 2026-12-06 — diagnostic pre-release published for download

- Fast Track run `47592392718` published GitHub prerelease `pre-4036-ecd703aecb0623af02c9ba4e94525816b5c9a159`.
- Download: `StrongholdHD-DIAG-pre-N.zip`, 348,207 bytes, SHA-256 `1c65b800f27a8464b57b54b28a690801627350966f9255ab7a4f08b6a3848714`.
- Packager verification: `SPLIT_RELEASE_PASS`, `SPLIT_VERIFY_PASS`, all five published asset checksums PASS, `PRERELEASE_PACKAGE_PASS`. The release page explicitly labels this [DIAG] pre-N, not v1.0; it states that the archive has no original game data and is not a complete playable game.
- This is the best currently valid downloadable diagnostic artifact. It is not renamed or represented as `StrongholdHD_JTAG.zip`; JTAG acceptance is still blocked by dormant PE32 entrypoint/game-loop integration, missing real assets in CI, absent gameplay/controller evidence and no physical-console test.
- State updated in commit `9829099bd0f7a891988e6554f84f8dafa5ec54a6`.

## 2026-12-06 — full source archive intake and edition compatibility

- Module: private source intake, MAP/GM1/TGX corpus comparison, PE32 provenance.
- Intake: extracted the three user-library RAR5 archives read-only with libarchive; original RARs remain unchanged. HD: 918 files and 247,952,164 extracted bytes; 2001: 859 and 171,999,740; DE: 794 and 223,897,650. Per-edition SHA-256 manifests were generated locally and are not committed with proprietary payloads.
- MAP evidence: HD/2001 have 54 common names and all 54 are byte-identical. HD/DE have 104 common names, 95 byte-identical and 9 different; the 9 differing maps are not approved for blind replacement. DE has 69 additional map names.
- Resource evidence: HD and 2001 main GM1 sets share 180 names, 179 byte-identical; only interface_buttons.gm1 differs. Their TGX sets share 481 names, 479 byte-identical; edge_military_1280r.tgx and startup screen.tgx differ.
- DE classification: 173 MAP files plus HTML/PNG/TTF help/streaming assets; no executable or DLL. It is not a full runtime installation.
- Executable provenance: exact HD target is PE32/i386, 2,787,616 bytes, version 1.11, SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0, entrypoint VA 0x005394D4. Public pc_decomp_strhld compatibility hashes target 4,755,456-byte GOG 1.41 variants and do not include this binary; do not transplant their generated code.
- Tool selection: PCRecomp lift32_cpu at MIT revision 904ac3129d0c9d05efbeec19a1dce6abbe7f5d26 is the selected x86-32 lifter. The GPL-3.0 pc_decomp_strhld orchestration remains reference-only pending license review.
- R93 remains open: local manifests are not a private Git repository/immutable commit and are not mounted in GitHub Actions. GATE-B/G3 remain pending.

## 2026-12-06 — STATE and gate-ledger reconciliation

- Module: session handoff state and release-gate summary.
- Fix: aligned STATE.json G1-G10/M-GOD statuses with authoritative gates.status; marked the duplicate-standalone-XEX CI failure resolved by successful Fast Track run 47592392718; updated the last verified XEX2, screenshot, ccache and distribution evidence.
- Verification: the successful run remains diagnostic-only. Private-source lock, gameplay, physical console and GOD gates remain open.


## 2026-12-06 — exact Stronghold HD PE32 recovered and preliminary recon completed

- Source: user-provided Library archive `Stronghold HD.rar`; archive SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`, size 132,672,590 bytes. RAR5 extraction through libarchive succeeded: 918 files, 247,952,164 extracted bytes. A private local SHA-256 manifest for all extracted files was generated (manifest SHA-256 `d7b7e8c196fa879a647f83c85ff9980d29e0cbc8f352ffded0e9e763f76ab7e9`). Original payloads remain outside the public Git tree.
- Extracted `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; exact match to the repository's pinned PE32 source hash.
- PE32 facts independently parsed: i386 PE32; image base `0x00400000`; AddressOfEntryPoint RVA `0x001394D4`, VA `0x005394D4`; SizeOfImage `0x012AB000`; four sections `.text/.rdata/.data/.rsrc`; 14 import DLLs; 185 PE imports (180 named + 5 ordinal). The COFF `RELOCS_STRIPPED` flag is set and the base-relocation directory is empty, so this image must load at its fixed image base unless a separate relocation strategy is proven.
- GNU objdump preliminary control-flow pass: 2,576 direct CALL-target candidates, 1,044 indirect CALL/JMP sites, 71 candidate pointer runs in `.rdata/.data`; 2,577 marker rows including the PE entrypoint were generated. These are candidate markers only, not a verified recursive CFG, complete function map, jump-table classification or vtable proof.
- Local report bundle: `StrongholdHD_PE32_RECON_PRELIM.zip`, SHA-256 `2b32403936cb89c244be9bb0ef30e6c202a72cb643593f29e7c6f77876b7374a`. Standalone JSON SHA-256 `5ae0b794f122e85ecab7400f887661d904a3a2e221527a62ee78410e6232c164`. Neither contains the original executable or proprietary game assets.
- Limitation: this execution environment has no Capstone/pefile/Unicorn packages and no network access to install them. PCRecomp's pinned recursive-descent CFG and lifting stage therefore remains pending; GNU objdump output is not accepted as a substitute. Private source is not mounted into GitHub Actions.
- State updated in commits `75201eaa9d462fb703764825c2474d9fa4899e93` and `6e997573ea1c7656097e17593ac70a7a3b5815ac` (archive byte-count correction).


## 2026-12-06 — PE entrypoint trace and exact HLE import coverage

- Recovered startup call path from the exact pinned PE32: AddressOfEntryPoint `0x005394D4` calls CRT cookie setup `0x00548079`, then jumps to CRT startup `0x005392F4`. CRT startup pushes the four WinMain arguments in right-to-left order and calls `0x00530960`; its `ret 0x10` confirms four 32-bit arguments. `0x00530960` is therefore a high-confidence WinMain candidate, not the PE entrypoint itself. WinMain calls `GetModuleFileNameA`, `SetCurrentDirectoryA`, `CreateMutexA`, `timeBeginPeriod`, and later the Win32 message pump. This is static inference only; the original entrypoint is not yet executed by the Xbox runtime.
- Audited current HLE registry: 144 non-clock exports plus 9 clock exports = 153 implemented bindings. Compared against the original PE's 185 imports, 123 are currently covered by name/ordinal and 62 remain unresolved (66.49% static import coverage). This is registry-name coverage only, not semantic or dynamic-call proof.
- Unresolved imports: `SHFOLDER.dll` 1; `WSOCK32.dll` 4 ordinals; `DPLAYX.dll` 1 ordinal; `KERNEL32.dll` `RaiseException` and `RtlUnwind` 2; `comdlg32.dll` 2; `ADVAPI32.dll` 3; `SHELL32.dll` 1; `ole32.dll` 3; `binkw32.dll` 11; `mss32.dll` 34. Bink/Miles audio/video paths must receive real semantic adapters; no fake success stubs are accepted.
- Recon bundle updated: `StrongholdHD_PE32_RECON_PRELIM.zip`, SHA-256 `a7a64a7cac1cc13b680096c8b8b5c7c4f9ed546a31833d525ed6e189162a813f`; includes PE32 JSON, candidate markers, import coverage, entrypoint path and checksums. No original executable or proprietary game assets are included.
- State updated in commit `be6e620df7d2849bef7fe5b33e03eebbff10359d`.

## 2026-12-06 — disable legacy public-history MAP extraction

- Module: source privacy and real MAP corpus tooling.
- Fix: replaced the legacy MAP corpus workflow that checked out archive commit 71d3638 from public Git history with an explicitly disabled manual stub. No active workflow may fetch the old public archive payloads while R93 private-source preservation remains open.
- Parallel work: added a payload-free host-probe build workflow that compiles the current MAP parser with strict diagnostics and uploads only the generic probe binary; it does not fetch or embed proprietary maps.
- Regression: workflow policy tests now reject any reintroduction of the historical public archive checkout and verify the host-probe build path.
- Verification: the new workflow and Fast Track policy tests must pass before using the probe against locally extracted HD/2001/DE MAPs. Full-corpus CI remains blocked on the private repository and immutable commit.


## 2026-12-06 — production integration audit: manual lifts are not wired

- Audited current `xbox360/CMakeLists.txt`, `main.c`, `native_gameplay_bridge.c`, `stronghold_hd_lifts.c`, and `stronghold_hd_resource_lifts.c`.
- Found 20 `stronghold_hd_lift_*` bodies and 5 resource-lift bodies. They are hand-verified prototypes, not PCRecomp-generated output, and neither source file is included in the production `STRONGHOLD_SOURCES` list. They are not registered in production dispatch and do not execute in the XEX. No profiler evidence was found; do not extend this manual-lift route.
- `native_gameplay_bridge.c` only routes abstract pad commands to callbacks supplied by a host. Its own API contract explicitly avoids inventing original game entrypoints, IDs or world-coordinate conversions; no real original-game host is wired in `main.c`.
- `main.c` runs `stronghold_asset_probe()`; CMake explicitly labels the PE32 bootstrap dormant. The built XEX therefore remains a diagnostic asset-probe title, not a running Stronghold game.
- Recon bundle updated with these integration facts: `StrongholdHD_PE32_RECON_PRELIM.zip`, SHA-256 `f962494441489e8e23b887b57cb9dc217cc15434e7bcd2df310fc57b1d2e85ea`.
- State updated in commit `ea275001fa662bf57b2377bde5e6a37f0ec78a5b`.

## 2026-12-06 — full MAP corpus parser probe

- Module: MAP directory parser / real asset format validation.
- Built the generic host probe from current project sources in GitHub Actions run 47593369286; binary SHA-256 3d832e7db638d9eb83f659d0032dd2d8845b68ad9eb039a4e5bbcbb69a32bef1.
- Ran that exact binary locally against all 415 extracted MAP files: HD 179/179 PASS, Stronghold 2001 63/63 PASS, DE 173/173 PASS.
- For every map, sections 1001, 1002, 1003, 1036 and 1037 were present, decoded successfully and passed CRC (415/415 per section). All five use compression type 1. MAP sizes ranged from 401,691 to 1,288,061 bytes.
- The proprietary maps were not uploaded to public CI. This is local parser/CRC evidence only; it does not prove campaign/editor semantics or close G2. Editor screenshots, held-out evidence and per-map provenance/verdicts remain open.


## 2026-12-06 — bundled PE32 DLL export candidates and loader boundary

- Source: the same user-supplied `Stronghold HD.rar`, with the exact main EXE already pinned at SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`. Extracted and SHA-256 verified `binkw32.dll` (310,835 bytes; `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48`), `Mss32.dll` (348,160; `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd`), `shfolder.dll` (22,800; `fd3f175e7d31a16e116616ab29c1b672ae4ed08d397fac014d1279b969af3b68`) and `unicows.dll` (258,352; `f06f36fa03a5db4980c9d1120ada1d9e558515be73eff5b7cd34c48c0d9afd35`).
- Independently parsed PE32 export/import directories and relocation blocks. Exact import-name/export-name matches: Bink 11/11, Miles 34/34, SHFolder 1/1 — 46/46 total. This extends the prior Bink/Miles-only 45/45 audit by resolving the one bundled `SHGetFolderPathA` export candidate.
- Current HLE registry still resolves only 123/185 original imports by name/ordinal; the remaining 62 are not runtime-bound. The 46 bundled DLL matches are within those 62, leaving 16 without a bundled export-name candidate. Combined static name-resolution potential would be 169/185 (91.35%) only after implementing guest DLL module loading; **runtime bindings added in this change: zero**.
- Bink has 107 imports / 84 named exports / 10,234 relocation entries (10,202 HIGHLOW, 32 ABSOLUTE); Miles has 132 imports / 351 named exports / 10,504 relocations (10,468 HIGHLOW, 36 ABSOLUTE); SHFolder has 47 imports / 2 named exports / 162 relocations (161 HIGHLOW, 1 ABSOLUTE). These relocation kinds are compatible with the existing HIGHLOW/ABSOLUTE mapper, but no multi-module export resolver, dependency loader, DLL initialization or dynamic LoadLibrary lifecycle exists yet. Bink/Miles require 239 additional Win32 dependency imports to be audited.
- `unicows.dll` is present but is not a direct import of the main EXE; its 863 imports across 14 modules keep it outside the initial module set pending dynamic-load evidence.
- Residual unmatched source imports: WSOCK32 ordinals 52/57/115/116; DPLAYX ordinal 1; KERNEL32 RaiseException/RtlUnwind; COMDLG32 GetSaveFileNameA/GetOpenFileNameA; ADVAPI32 RegQueryValueExA/RegCloseKey/RegOpenKeyExA; SHELL32 ShellExecuteA; OLE32 CoCreateInstance/CoUninitialize/CoInitialize. No empty stubs added and no release gate closed.
- State, candidate accounting and this audit were updated atomically; runtime/module-load validation remains open.

## 2026-12-06 — fix stale main-loop zoom-axis API call

- Module: native main-loop gamepad integration.
- Symptom: XSDK build stopped in `xbox360/main.c` because the axis-alignment commit renamed the zoom arbitration API to `stronghold_pad_commands_will_consume_right_y`, but the main loop still called the old left-Y symbol.
- Root cause: K4 diagnostic call site was updated, main executable call site was missed.
- Fix: renamed the main-loop query and ownership variable to right-Y; added a workflow-policy regression asserting the old symbol is absent from `main.c`.
- Verification: rerun Fast Track; expected path is host tests → XEX2 compile/inspection → Xenia smoke. No playable-game claim is made by this compile fix.


## 2026-12-06 — bounded guest PE32 module registry and import binding

- Reuse-first implementation: added `xbox360/guest_module_registry.h/.c`, linked it into the one production `StrongholdHD` target, and added Fast Track coverage in `test_pe32_image.c`.
- The registry stores bounded snapshots of already-mapped PE32 images; it does not own memory or execute DLL entrypoints. Module names are matched case-insensitively by basename.
- Import resolution reuses the existing `stronghold_pe32_find_export_by_name/ordinal` implementation and existing HLE binding table. Registered guest modules take precedence; HLE fallback is allowed only when the requested module is not registered.
- IAT updates are transactional with respect to resolution and prevalidation: all imports must resolve, all slots must be aligned/readable and non-overlapping before the first write.
- Synthetic tests cover name and ordinal export binding, module basename/case matching, duplicate registration, missing-export failure, forwarded-export failure, unchanged IAT on failure, and fallback to explicit HLE bindings.
- Forwarded exports deliberately fail closed; this patch does not load DLL files, order dependencies, run DllMain, implement dynamic LoadLibrary/FreeLibrary, or establish Bink/Miles ABI compatibility.
- The portable original-game data/text modules are now included in the Fast Track host regression loop. GATE-A passed on run 47594970761 for commit 113cf1bfec267c833c60c209da7d90621d26ef06.
- Intermediate module-registry run 47595131534 was cancelled by subsequent pushes. Final synchronized tree Fast Track: run 47595172856 for commit 072dfd850196ed7de9124a0ba418425e70526421; pending at this update. No module-registry test pass is claimed until the final run completes.


## 2026-12-06 — final synchronized CI handoff

- Intermediate Fast Track runs for the module-registry commits were cancelled by subsequent rapid source/STATE/CHANGELOG pushes before their GATE-A job could complete.
- The final source tree includes the registry implementation, production CMake link, synthetic test coverage, and the original `game/*.c` regression loop.
- A final Fast Track is expected for the synchronized `main` tree. Its run ID and result must be read from Actions after the final metadata push; no module-registry CI pass is claimed in this entry.


## 2026-12-06 — final synchronized guest-module registry CI PASS

- Main HEAD tested: `e3e12945c293e4f23e56d7b78f68bb7561e05159`; Fast Track run `47595239850` completed with conclusion `success`.
- GATE-A: portable host tests PASS, including the bounded guest PE32 module registry synthetic cases and the `game/*.c` regression loop; GCC static analysis PASS; R101 PASS; pinned XSDK build PASS.
- XEX2: `StrongholdHD.xex`, 819,200 bytes, SHA-256 `2cc304b6b16f624d0f184b9c9352758b7af7e38d66dd13cda512896c9d327a41`; inspection PASS, Title ID `0x53545250`, 2 import libraries, 3 sections, 84 XEX imports. ccache 75/75 hits.
- Xenia Canary: exact XEX survived the 15-second process-survival smoke at 1280×720; screenshot SHA-256 `bfe761235baead1d9cdadf7155b449aa540f776394d98160e5eb318c6af5ffbe`. Xenia reported 19 skipped PPC instructions, and the executable remains the diagnostic asset-probe path; this is not evidence of original Stronghold menu/gameplay execution.
- Distribution staging: `StrongholdHD-XEX2-FreeBoot.zip`, 356,029 bytes, SHA-256 `2391feb6feaa6da8253227ae81b813e74b98acc92127bb07a690dc0e78da37fb`; ZIP integrity PASS and exactly one embedded `StrongholdHD.xex`. This is a CI staging artifact, not a playable JTAG release.
- Diagnostic prerelease published: [pre-4081-e3e12945c293e4f23e56d7b78f68bb7561e05159](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/tag/pre-4081-e3e12945c293e4f23e56d7b78f68bb7561e05159); `StrongholdHD-DIAG-pre-N.zip`, 351,865 bytes, SHA-256 `0b5e3e6c791c38f8af2bdd610ea49b8b945dbe06b5f381d86f0c61915f92b84d`. Explicitly diagnostic-only; no original game data.
- G3 private GM1 pixel comparison and GATE-B private MAP/GM1 spot-check were skipped because private payloads are not mounted in CI. Release-lock reports 1/11 gates closed; v1.0 skipped. No JTAG/GOD or playable-game acceptance is claimed.
- STATE and CHANGELOG synchronized as separate commits; CI result belongs to tested source HEAD above. Next: exact PE32 recursive CFG/PCRecomp lifting and entrypoint integration; do not broaden hand-lift prototypes.

## 2026-12-06 — HD 1.11 real-source layout correction
- Re-hashed and extracted the user-Library `Stronghold HD.rar` source: 132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`; 918 files / 247,952,164 extracted bytes.
- Confirmed the real HD 1.11 data layout has five core directories (`gm`, `gfx`, `gfx8`, `maps`, `help`) and no `fx` or `binks` directory.
- Corrected `asset_probe.c`, the runtime overlay count, and `test_asset_probe.c`: `fx` is no longer incorrectly required for core asset readiness; regression fixture intentionally omits it.
- Added `docs/HD_1_11_REAL_ASSET_LAYOUT.md` documenting source hashes, inventory, and explicit audio/video non-claims.
- This is a source-backed false-negative fix only; it does not close private CI asset mounting, audio/video integration, original PE32 entrypoint, gameplay, or physical-console gates.


## 2026-12-06 — align Fast Track sparse-checkout manifest with archive lock

- Module: CI checkout manifest.
- Symptom: GATE-A host tests stopped before XEX2 at `CHECKOUT_MANIFEST_FAIL`; block 4 contained `ARHIVE_LOCK.json` in the workflow but not in `paths.yaml`.
- Root cause: source archive lock was added to the sparse checkout without updating the authoritative checkout manifest.
- Fix: add `ARHIVE_LOCK.json` to checkout manifest block 4; no source archive payload or bytes changed.
- Verification: Fast Track rerun triggered by the manifest commit; XEX2 and Xenia gates remain pending until the run completes.


## 2026-12-06 — PCRecomp CFG catalog structural quality gate

- Exact HD 1.11 PCRecomp workflow run `47606372714` completed successfully against the pinned PE32 SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` and pinned PCRecomp revision `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`.
- Recovery output: 7,434 catalog rows (4,168 `start`, 3,266 `alias`), 2,059,552 recorded instructions and 96.41% reported code-byte coverage. The 96.41% figure is not a function-boundary or semantic CFG proof.
- Downloaded and independently audited the exact 26,207,133-byte workflow artifact; ZIP SHA-256 `ef39509d2ee97cd3b438369d61d8539699d5081d75de132d4c9621be692cfb15`.
- Structural result: 569/4,168 rows labelled `start` have blocks outside their declared extents (22,812 blocks / 118,963 instruction records). Alias rows also overlap by design and show 2,089/3,266 rows with out-of-range blocks. 21,527 block-start addresses are shared across catalog rows.
- Critical startup finding: PE entrypoint row `0x005394D4` declares only 10 bytes but contains 28 CFG blocks, 27 outside its declared extent, and 133 instruction records outside the extent. CRT startup `0x005392F4` has 3 out-of-range blocks; WinMain candidate `0x00530960` has 5. The initial workflow only checked that the entrypoint row existed; that was not a sufficient quality gate.
- Added `tools/audit_pcrecomp_catalog.py`, integrated it into `.github/workflows/pcrecomp-analysis.yml`, and added the Markdown/JSON report under `docs/`. The workflow now emits the quality audit alongside the raw CFG artifact.
- Engineering decision: catalog remains a candidate map only. Normalize `[address,end)` bounds and independently reconstruct bounded CFG from raw PE bytes before lifting. No generated C was compiled/executed, no production dispatch was changed, and no gameplay/JTAG/GOD gate is closed.


## 2026-12-06 — correction: PCRecomp CFG reachability is not extent corruption

- Re-read the pinned `disasm32.py` implementation after the first catalog audit. `disassemble_function()` intentionally follows direct branch and tail-jump targets beyond the linear function body; `clamp_extents()` separately bounds the byte range consumed by the lifter. Shared epilogues and alias entries also intentionally overlap.
- The first audit incorrectly classified every CFG block outside `[address,end)` as an invalid function boundary. That conclusion is withdrawn. The external blocks are expected CFG reachability and are now reported separately.
- Correct checks: all 4,168 `start` extents are positive; all have `size == end - address`; no start extents overlap; all 4,168 have an instruction at their declared entry VA.
- Startup bounded-byte coverage is complete: PE entrypoint `0x005394D4` 10/10 bytes (2 instructions); CRT startup `0x005392F4` 397/397 (127); WinMain candidate `0x00530960` 2,032/2,032 (487); security-cookie helper `0x00548079` 148/148 (52).
- Replaced the audit script and Markdown/JSON report with the corrected checks. The PCRecomp workflow reruns on the script change and will publish the corrected report. The catalog remains candidate-only; generated C, instruction semantics, alias/indirect dispatch and runtime execution still require fail-closed lifting and differential tests.
- No production dispatch, XEX, or release gate changed.


## 2026-12-06 — first generated PCRecomp leaf differential gate added

- Selected exact HD 1.11 integer-only function 0x0054AAC5 (53 bytes, 26 instructions), already present as a reviewed manual host reference but not linked into production.
- Added a CI test harness that invokes the PCRecomp Xenon CPU-struct lifter, rejects any generated RECOMP_TODO, compiles the generated C with -Wall -Wextra -Werror, and compares the generated function against the reference across 2,007 deterministic cases.
- Differential state includes all eight GPRs, EIP, architectural condition flags, packed EFLAGS, the complete 8 KiB guest-memory arena and access-violation behavior. The test compares architectural flags, not the lazily synchronized EFLAGS cache field.
- Integrated the lift/compile/differential step into the exact-source PCRecomp workflow and added path filters for all test/runtime dependencies. Latest run 47607215600 on commit f25ed1388b3b74142ea7fc4fc947a7d3a487fb0f is queued; no PASS is claimed yet.
- Separate startup-slice smoke run 47607066747 is in progress for the PE entrypoint, cookie helper, CRT startup and WinMain candidate. Its current gate is TODO scan plus host object compilation, not differential runtime or Xenon execution.
- Neither workflow changes production dispatch or XEX output. No gameplay or release gate is closed.


## 2026-12-06 — generated startup slice produced; verifier regex corrected

- Startup-lift workflow run 47607066747 successfully extracted the exact pinned HD 1.11 executable, recovered the 7,434-row catalog and generated four CPU-struct function bodies: PE entrypoint 0x005394D4, security-cookie helper 0x00548079, CRT startup 0x005392F4 and WinMain candidate 0x00530960.
- Generated source: 67,536 bytes, SHA-256 691fc614dfb50b80ab8ce8e90981bb3adad365182cb6aea6489e4e10ec4cfcf1; all four expected symbols are present and a direct scan found zero RECOMP_TODO markers.
- The first workflow attempt failed in the gate script, not the lifter: an over-escaped RECOMP_TODO regular expression raised a Python re.error before the host object compilation step. Corrected regex/newline escaping is committed in ee98c891b9ae16863c643e25c1cfb1aaadfe77fc; corrected rerun 47607105824 is pending.
- The generated startup code uses external dispatch calls for the downstream CRT/WinMain call graph. It is not production-linked, and this result does not prove indirect-target closure, guest-memory fault propagation, HLE import resolution, SEH, or Xenon runtime behavior.
- The independent 53-byte leaf differential gate remains queued as run 47607215600; no generated C has been accepted yet.


## 2026-12-06 — correct PCRecomp workflow shell escaping and refresh fault-guarded lift

- PCRecomp catalog recovery run 47607028968 completed the 7,434-row recovery but failed at the audit invocation because YAML emitted doubled trailing backslashes; bash treated the next-line options as separate commands and the audit received no required output arguments. The audit code itself was not executed in that run.
- Replaced those shell continuations with valid single backslashes and triggered corrected run 47607603461 on commit b5708e3d09cb3d7ba576719ed75886d83f5990e1. This run also regenerates the first leaf using the latest pinned Xenon patch, which preserves RET state and checks exception_code after each translated instruction, then compiles and differentially tests 2,007 cases.
- The first startup-slice run generated all four expected functions with zero RECOMP_TODO, but its gate failed due an over-escaped Python regex. The startup workflow now uses literal symbol checks and code.count for TODO detection; corrected run 47607573521 is pending.
- These are workflow-quality fixes. No new gameplay evidence, production dispatch wiring, XEX change or release-gate closure is claimed.


## 2026-12-06 — startup direct-call closure and used-import audit

- Added reproducible analysis script `tools/audit_startup_direct_call_closure.py` and Markdown/JSON report under `docs/`, based on the exact pinned HD 1.11 PE32, PCRecomp catalog artifact and HLE import-coverage audit.
- Seeds: PE entrypoint 0x005394D4, security-cookie helper 0x00548079, CRT startup 0x005392F4 and WinMain candidate 0x00530960. Direct-CALL-only closure: 1,411 start rows (1,407 beyond the four seeds), 1,409 unique direct code-call targets, 4,979 direct call references, and zero direct targets missing from the start-entry catalog.
- The closure contains 619 indirect CALL sites: 278 absolute IAT calls across 124 unique IAT slots, 28 other memory-indirect calls, 309 register-indirect calls and 4 other operand forms.
- Of the 124 IAT slots used in this direct-call closure, 88 match the current HLE registry and 36 remain unresolved (24 Miles/MSS32, 8 Bink, 2 OLE32, 1 SHFOLDER, 1 KERNEL32 RaiseException). This is a static name/ordinal audit, not semantic or runtime proof.
- The initial four-function startup C artifact is 67,536 bytes, zero TODO markers, 113 direct dispatch references (89 unique targets, all in catalog) and 29 indirect dispatch references. It was generated before the per-instruction fault-guard patch; refreshed startup smoke 47607573521 is pending.
- Engineering consequence: the four startup functions are only the entry layer. The 1,411-function direct-call lower bound and 619 indirect calls require real lifted bodies or semantically correct HLE/module bindings. No generated function was registered in production dispatch and no gameplay/release gate is closed.


## 2026-12-06 — PCRecomp generated-lift gates PASS; Fast Track remains diagnostic

- PCRecomp CFG workflow 47607603461 PASS: 7,434 catalog rows (4,168 start / 3,266 alias), 2,059,552 recovered instructions, 96.41% byte recovery. Corrected bounds audit PASS: all 4,168 start extents are positive, disjoint, size=end-address and entry-aligned; the four startup ranges have complete bounded-byte coverage.
- First PCRecomp-generated leaf at 0x0054AAC5 PASS: 53 bytes / 26 instructions, generated C SHA-256 aae2cb1da08ed864f41b0742be81f19079577d4f1f102c4ae94379765f456556, zero TODO markers, 28 per-instruction exception guards. Host compile used -Wall -Wextra -Werror. Differential reference test PASS across 2,007 cases, comparing GPRs, EIP, architectural flags, packed EFLAGS, full 8 KiB guest memory and access-violation behavior.
- Startup-lift workflow 47607573521 PASS: PE entrypoint 0x005394D4, cookie helper 0x00548079, CRT startup 0x005392F4 and WinMain candidate 0x00530960 generated with zero TODO markers and per-instruction fault guards. Generated C 95,077 bytes SHA-256 8b95eb29ee3a81b7ec6aa8aedb703b27a56ebf23be7aedd1796748a34161f005; host object 40,016 bytes SHA-256 dd6904fb4d62c927d2c1f198cdd7c91560dbc8fdc1b77400eac8cd59cf2099ee (ELF64 x86-64 relocatable). This is host object compilation only, not Xenon execution.
- Startup closure remains a lower bound of 1,411 start functions, 4,979 direct CALL references and 619 indirect CALL sites. Of 124 IAT slots used in that closure, 88 are HLE-name-covered and 36 remain unresolved: 24 Miles/MSS32, 8 Bink, 2 OLE32, 1 SHFOLDER and 1 KERNEL32 RaiseException.
- Fast Track 47607631262 PASS: Gate-A host tests/XEX2 build passed; G3 and Gate-B were skipped because the private GM1/MAP reference evidence was unavailable. Xenia diagnostic reports NONBLACK_FRAME_UNVERIFIED at 1280x720; the scan warns that Xenia skips 19 instructions, so this is not gameplay/render acceptance.
- Diagnostic pre-release published: [DIAG] pre-N tag `pre-4129-f4b888f461b324742aabfeba8ba3e99e73d0115d`. Staging XEX is 819,200 bytes, SHA-256 `1930f94e5889c17a69d50eb0d24147ac4b455acdf50e19b0c0f6c2d5e8d10a11`; distribution ZIP is 356,022 bytes, SHA-256 `e6c5745e07b091e0b984c0ab8d04e99c26df676a37ea1b08b97d6c03ab1f404c`. Release notes explicitly state no original game data are bundled and the package is not a complete playable game. v1.0 publication was skipped by RELEASE-LOCK; GOD remains pending.
- No generated function has been registered in production dispatch. No original-game gameplay, controller, audio/video, save/load, 60 Hz or physical-console acceptance is claimed.


## 2026-12-06 — shortest-path prioritization of unresolved IAT calls

- Extended the startup closure audit with breadth-first shortest direct-CALL depth and parent-function evidence. The 1,411-row direct-call closure reaches maximum shortest-path depth 14; depth histogram is recorded in the machine-readable report.
- The 36 unresolved IAT imports account for 51 call references across 21 caller functions. By module: MSS32/Miles 32 sites (24 imports, 10 callers, depths 1–4); Bink 14 (8 imports, 6 callers, depths 1–5); OLE32 2 (depths 1–2); SHFOLDER 1 (depth 3); KERNEL32 RaiseException 2 (depths 5–9).
- Miles initialization calls (AIL_set_redist_directory, AIL_startup, AIL_waveOutOpen, AIL_minimum_sample_buffer_size), Bink frame calls (BinkWait, BinkDoFrame, BinkNextFrame, BinkCopyToBuffer), and CoInitialize are all at direct-call depth 1 from WinMain candidate 0x00530960. CoCreateInstance is at depth 2.
- Priority decision: implement and ABI-test real Miles, Bink and COM adapters before later SHFolder and RaiseException/SEH paths. No fake-success stubs; no production dispatch or release gate changed.


## 2026-12-06 — raw call-site ABI context for early unresolved imports

- Added `docs/STRONGHOLD_HD_EARLY_IAT_CALLSITE_ABI_2026-12-06.md` from the exact caller instruction streams.
- Miles initialization at depth 1 from WinMain (caller 0x00468F70) calls AIL_set_redist_directory, AIL_startup, AIL_waveOutOpen and AIL_minimum_sample_buffer_size. The WAVEFORMATEX-like structure is stereo, 44.1 kHz, 16-bit PCM, 176,400 bytes/sec, block align 4; AIL_waveOutOpen's return is tested and minimum buffer size is clamped to 64 KiB.
- Bink frame path at depth 1 from WinMain (callers 0x004084B0/0x004086B0) calls BinkWait, BinkDoFrame, BinkNextFrame and BinkCopyToBuffer; BinkWait's return controls frame-ready branching and CopyToBuffer has seven stack arguments.
- COM: CoInitialize(NULL) at depth 1; CoCreateInstance at depth 2 with CLSID VA 0x00559300, IID VA 0x005592F0 and CLSCTX 1. Interface/vtable semantics still need decoding.
- SHGetFolderPathA at depth 3 writes a guest path buffer and its HRESULT is tested. RaiseException appears at depths 5 and 9 with four arguments and requires real SEH/RtlUnwind behavior.
- These are static call-site observations only. No fake-success adapters were added; all implementations require ABI-aware differential tests.


## 2026-12-06 — DirectPlay4A identified from exact PE GUID data

- Fast call-site-data workflow 47608898650 PASS on the exact pinned PE32. All 12 selected IAT slots mapped to expected imported symbols; the AIL redistributable path string is `miles`.
- COM data at VA 0x00559300 is CLSID_DirectPlay `D1EB6D20-8923-11D0-9D97-00A0C90A43CB`; VA 0x005592F0 is IID_IDirectPlay4A `0AB1C531-4745-11D1-A7A1-0000F803ABFC`. This is legacy DirectPlay networking, not a generic COM component.
- Vtable call offsets decode to IDirectPlay4A::InitializeConnection (slot 38 / offset 0x98), Open (slot 24 / 0x60), Close (slot 4 / 0x10) and Release (slot 2 / 0x08). InitializeConnection receives a connection descriptor and flags 0; Open receives a session descriptor and flags 1 or 2.
- The CoCreateInstance failure branch returns 0 from the wrapper, while the parent checks only for a negative result; later InitializeConnection/Open failures propagate negative HRESULTs. A no-network fallback may be feasible, but must be runtime-tested and must not fake a valid DirectPlay object.
- No COM/DirectPlay adapter has been implemented. Source reference: Wine dplay.h IDirectPlay4 method order (lines 2116–2176).


## 2026-12-06 — DirectPlay4A network method map and offline-path evidence

- Mapped further IDirectPlay4A vtable calls from exact code: Receive (slot 25 / offset 0x64), SendEx (slot 49 / 0xC4), CancelMessage (slot 51 / 0xCC), DestroyPlayer (slot 9 / 0x24), in addition to InitializeConnection/Open/Close/Release.
- Static object-state review: initialization clears `[this+0x27C]` before DirectPlay activation; CoCreateInstance failure leaves it null and returns 0. Multiple later network/event consumers explicitly test this field and branch around DirectPlay calls; cleanup also checks before releasing it. This supports a plausible single-player no-network path via a truthful class-not-registered response.
- This is not yet a runtime acceptance result. The connection descriptor, null-pointer behavior across all consumers and single-player game loop still require bounded runtime tests. No DirectPlay adapter or fake-success stub was added.


## 2026-12-06 — full IAT operand-reference coverage and network bootstrap

- Corrected the IAT audit to count every absolute IAT operand reference in the 1,411-function direct-call closure, not just `CALL [IAT]`. Result: 146 unique IAT slots referenced; 100 HLE-name-covered and 46 unresolved (68.49%). The direct-call subset remains 124 slots (88 covered / 36 unresolved); 22 additional pointer-load/JMP-thunk slots add 12 covered and 10 unresolved imports. Register-indirect targets are still not fully dataflow-resolved, so this is a lower bound.
- Ten additional unresolved pointer/thunk imports: DPLAYX ordinal 1 (DirectPlayCreate); WSOCK32 ordinals 52/57/115/116 (gethostbyname/gethostname/WSAStartup/WSACleanup); BinkOpenMiles and BinkSetVolume callbacks/function pointers; MSS32 AIL_allocate_sample_handle, AIL_mem_alloc_lock and AIL_start_sample.
- Fast call-site-data workflow 47609470433 PASS. The string passed to AIL_set_redist_directory is `miles` (correcting the earlier mistaken `\\redist\\` note). DirectPlayCreate provider GUID at 0x0055933C is `5E4205C9-2491-2DB7-2C65-D111A7A80000`; its provider identity remains unresolved and is not assumed to be TCP/IP.
- Winsock bootstrap caller 0x00475D30 requests Winsock 1.1 via WSAStartup(0x0101), then gethostname(buffer,0x50), gethostbyname(hostname), copies up to eight IPv4 addresses, and calls WSACleanup. The code skips lookup when startup/hostname resolution fails. DirectPlayCreate is called from helper 0x00472B90; its immediate parent ignores failure.
- Static evidence supports a plausible single-player no-network path, but no runtime test proves it. No fake-success Winsock/DirectPlay adapters were added.

## 2026-12-06 — four-function startup slice wired to production dispatch
- Materialized the exact zero-TODO PCRecomp startup C into xbox360/.
- Added atomic registration for PE entrypoint, security-cookie helper, CRT startup and WinMain candidate.
- Bootstrap registers the slice only after all imports resolve; execution remains gated pending the rest of the call closure, indirect calls and IAT adapters.
- Added host regression for all four addresses, duplicate rejection and rollback.

## 2026-12-06 — exact PE32 source revalidation and RECON baseline

- Revalidated the owner-library source archive `Stronghold HD.rar`: 132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`. Extracted only `Stronghold.exe` with libarchive RAR5 reader; 924 archive entries scanned.
- Exact HD 1.11 PE32 identity: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`, i386, ImageBase 0x00400000, AddressOfEntryPoint VA 0x005394D4, SizeOfImage 0x012AB000.
- Full section map: .text, .rdata, .data, .rsrc (4/4). Original PE32 contains 14 DLL descriptors and 185 imports (180 named + 5 ordinal); all 5 ordinal identities resolved. The often-quoted 84 count is from the diagnostic XEX2, not the original PE32. Base-relocation directory is absent and IMAGE_FILE_RELOCS_STRIPPED is set; loader must preserve preferred base or fail closed.
- Reused exact-source PCRecomp CFG artifact: run 47607603461, artifact 15970540485, ZIP SHA-256 `9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd`, pinned PCRecomp revision 904ac3129d0c9d05efbeec19a1dce6abbe7f5d26. Catalogue: 7,434 rows (4,168 starts / 3,266 aliases), 2,059,552 instruction records, 96.41% code-byte recovery; all 4,168 start extents pass positive/disjoint/size/entry-boundary checks. Exported stable marker rows for all 7,434 catalogue records.
- Static control-flow inventory from the CFG catalogue: 1,095 unique indirect CALL sites and 543 indirect JMP sites; 499 indexed switch/jump-table dispatch candidates at 481 bases, with raw code-pointer sequences found at 471 bases and 10 bases not yet confirmed. There are 509 register-indirect CALL sites whose target/data-flow remains unresolved, plus 11 base+offset virtual-call/struct candidates. Numeric instruction candidate map: 809 x87 and 361 SSE/SSE2 sites.
- Mandate gate state: PE metadata/import subgate G1-PE-METADATA-IMPORTS PASS; overall G1 remains PARTIAL/OPEN. Unresolved target attribution, 10 table bases and 3.59% CFG byte recovery prohibit a full RECON closure claim.
- Report bundle: `StrongholdHD_PE32_RECON_GATEA_2026-12-06.zip`, 3,306,062 bytes, SHA-256 `1b79eafb992ca653de4e7f37a64755cb81871447be734901050a76abb3aa40f7`. Kept as a conversation artifact; no proprietary EXE, assets, disassembly payload or CFG function JSON was added to the public repository.
- No game/Xenon code was changed, no XEX was rebuilt in this pass, and no new Xenia/physical-console smoke result is claimed. Existing XEX remains diagnostic only.


## 2026-12-06 — register-indirect CALL provenance classification (G1 partial)

- Downloaded and revalidated PCRecomp catalog artifact `15970540485` (ZIP SHA-256 `9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd`); exact `functions.json` SHA-256 `f22ef55f1ddf18ea89ae1af27a86e0c74f7a2827b4886e71b07743e1f92d5afa`.
- Deduplicated register-indirect CALL instructions by guest VA: 509 unique sites. A bounded eight-instruction same-basic-block scan classified 257 with a nearest local definition and left 252 without one: 125 base+offset memory candidates, 68 absolute-memory candidates, 16 indexed-memory candidates across seven candidate bases, 48 register copies, 252 no-local-definition.
- Added `docs/STRONGHOLD_HD_REGISTER_INDIRECT_CALL_PROVENANCE_2026-12-06.md` (SHA-256 `590b81641262ac617e29834f0d692dda3177e21f6dad6bd8af530589ce0442a7`). This is static provenance classification, not target resolution: no exact table extents/entries, vtable slots, or cross-block definitions are certified.
- G1 remains PARTIAL/OPEN. Next: read exact source PE bytes to validate seven candidate function-table bases, resolve cross-block data-flow and the remaining jump-table/code-byte gaps. No game source/XEX changed; no rebuild, Xenia smoke, gameplay or console test is claimed.
- Latest Fast Track run `47610407104` for the preceding state-only commit was cancelled before job creation (0 jobs); it produced no build or smoke evidence.


## 2026-12-06 — mandate session bootstrap and live-main reconciliation

- Re-read `STATE.json` and `CHANGELOG-AUTO.md`, then reconciled them against `main` HEAD `fb85859e28716759f4471fe0fc447b5b50717b4e`.
- Confirmed the four-function PCRecomp startup slice, registry, bootstrap hook and host regression source are present in `main`. The bootstrap still intentionally leaves `execution_ready=false`; this is not proof of original-game entry execution.
- Fast Track run `47611049335` for the current HEAD is pending and currently has zero jobs. No CI pass, XEX rebuild, Xenia smoke, gameplay or physical-console test is claimed.
- No G1 gate was closed in this checkpoint. Overall G1 remains partial/open; next action is exact-source resolution of indirect-call targets and remaining jump-table/code-byte gaps. No original archive or proprietary asset was modified.


## 2026-12-06 — register-indirect CALL CFG reaching definitions (G1 partial)

- Extended the exact-source catalog analysis from an eight-instruction local scan to a conservative backward traversal over each owning function's in-range CFG blocks.
- 509 unique register-indirect CALL sites: 360 unique must-reaching definitions, 138 partial-path, 4 multiple-definition, 3 no-definition, 2 no-owner, 2 absent from owner CFG. The 360 must-def sites classify as 174 absolute-memory, 145 base+offset, 16 indexed-memory, 2 register-copy and 23 prior CALL/EAX result producers.
- Sixteen indexed target loads isolate seven candidate table bases. Exact table bounds/contents are not yet available; base+offset loads are candidates, not proven vtables. G1 remains PARTIAL/OPEN.
- Updated `docs/STRONGHOLD_HD_REGISTER_INDIRECT_CALL_PROVENANCE_2026-12-06.md`; SHA-256 `b821062a40b371b35bc35e4934fb3587f6e0372fed856668b071bb8858c14f09`.
- Fast Track run 47610811441 on the audited head completed: host tests 7/7 PASS, XSDK/XEX2 build PASS, Title ID 0x53545250 check PASS, Xenia Canary job PASS, package reconstruction/hash checks PASS. Built `StrongholdHD.xex`: 823,296 bytes, SHA-256 `656166b0cb27f6c6a490c833fe5bee8582aab8b99bdde7b52e189264c47cc9e0`; distribution ZIP contains exactly one XEX. Xenia captured a 1280x720 non-black frame, but diagnostic status remains NONBLACK_FRAME_UNVERIFIED and XEX scan reports 19 skipped PPC instructions; this is not gameplay proof. GATE-B and G3 private asset comparisons were skipped; v1.0 publication remains skipped.
- No original-game logic is proven executing; JTAG/GOD, gameplay, gamepad, save/load, performance and physical console gates remain open.


## 2026-12-06 — fail-closed offline network HLE and verified host tests

- Added OLE32 `CoInitialize`/`CoCreateInstance` bindings and ordinal bindings for WSOCK32 ordinals 52/57/115/116 plus DPLAYX ordinal 1. These are explicit offline-only adapters: Winsock reports `WSASYSNOTREADY`; hostname functions fail/return NULL; DirectPlayCreate reports `DPERR_UNAVAILABLE` and nulls its output; CoCreateInstance reports `REGDB_E_CLASSNOTREG` and nulls `ppv`. No fake successful socket or DirectPlay object is returned. Multiplayer is unsupported.
- Added host ABI/registry tests and `tools/tests/run_hle_host_tests.sh`. Fast Track run `47611233912` passed the offline COM/Winsock/DirectPlay ABI tests, ordinal/name registry tests, host static analysis and XSDK XEX2 build.
- Current HLE registry: 146 named + 5 ordinal = 151 non-clock exports; clock binder adds 9, for 160 total registrations. Exact PE import name/ordinal coverage is now 130/185 (70.27%). In the 1,411-function startup direct-call closure, 146 absolute IAT operand references are 107 covered / 39 unresolved; 34 unresolved direct CALL imports plus five remaining Miles/Bink pointer/thunk references. 619 indirect CALL sites remain unresolved.
- The current XEX2 artifact is still diagnostic: `StrongholdHD.xex`, 823,296 bytes, SHA-256 `656166b0cb27f6c6a490c833fe5bee8582aab8b99bdde7b52e189264c47cc9e0`; XEX2 retail check PASS, Title ID `0x53545250`, two import libraries, three sections. The FreeBoot ZIP is CI staging only, contains no original game data and is not an official public Release or a playable port.
- CMake now keeps the incomplete PCRecomp startup slice out of the default production XEX. Its generated guest-memory ABI header/runtime is absent; the experimental option defaults OFF. `main.c` remains the asset-probe entry point and the PE32 bootstrap remains gated.
- Remaining priorities: clean-room Miles/XAudio2 audio, Bink video/no-video path, PE32 startup integration and differential validation, 39 unresolved startup IAT references, 619 indirect calls, private asset gates and physical-console gameplay acceptance.


## 2026-12-06 — exact PE-byte audit of indexed indirect-CALL tables (G1 pending)

- Added `tools/recon/audit_indexed_call_tables.py`, hash-pinning the original Stronghold HD 1.11 PE32 (2,787,616 bytes; SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`) and checking its i386 PE32 ImageBase, EntryPoint and `.text` layout before reading bytes.
- Integrated the audit into `.github/workflows/pcrecomp-analysis.yml` after recursive CFG catalog recovery. It reads a bounded 64-DWORD observation window at each of seven candidate indexed bases and checks 16 indexed target-load/CALL provenance records against catalog starts, aliases and function extents. It records same-block preceding CMP/TEST evidence where present.
- The 64-entry scan and first-three-non-code stop are explicitly observation heuristics, not certified table extents or bounds. The report makes no function-call registration and does not close G1. Exact-source CI result is pending.
- Latest independently verified Fast Track remains run `47611233912` on `cbfdc7ddecc6ce1713364c74bb8957d909a542b8`: host tests and XEX2 build passed; `StrongholdHD.xex` 823,296 bytes, SHA-256 `656166b0cb27f6c6a490c833fe5bee8582aab8b99bdde7b52e189264c47cc9e0`; Title ID `0x53545250`; Xenia process survived 15 seconds and produced a 1280x720 non-black diagnostic frame. Xenia skips 19 PPC instructions; frame is not gameplay proof. This is not a build of the new source head.
- No original archive bytes were modified, no proprietary assets were added, no JTAG/GOD release was made, and no physical-console gameplay was tested. G1 remains PARTIAL/OPEN.


## 2026-12-06 — AUTO-FIX PCRecomp string-op CPU-context ABI (G3)

- Direct-call closure workflow `47611581095` recovered 1,411 reachable start functions and translated 1,391 with zero `RECOMP_TODO`; 20 functions remain unsupported and 0 translation exceptions occurred. Generated C: 17,652,351 bytes, SHA-256 `87eb9309b16f50132dcef7ac118d7c34c34e9cdeb85f72c809c745e60c7f4e67`.
- Host compilation then failed because the string-instruction emitter generated `rd8/16/32` and `wr8/16/32` calls without the required `CPU *c` first parameter (e.g. REP MOVSD). This is a deterministic lifter-template defect, not a game-code semantic conclusion.
- Patched `tools/patch_pcrecomp_lifter_for_xenon.py` with exact source-anchor replacements and regenerated `third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py`. REP MOVS/STOS/LODS/SCAS/CMPS memory-helper calls now pass the CPU context. The next closure CI must prove `--check` reproducibility and compile the same 1,391-function zero-TODO source.
- The 20 remaining TODO functions are primarily x87 instructions, with STI and INS* I/O string instructions also present. They remain fail-closed; they are not stubbed or linked as working functions.
- G3 stays PARTIAL: no host compile pass for the corrected batch yet, no XSDK full lifted-batch build, no differential proof for the 1,411-function closure, and no original-game entry execution. No XEX artifact is declared playable.


## 2026-12-06 — verified source media asset gap

- Re-extracted the exact pinned `Stronghold HD.rar` source archive (SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`): 918 files / 247,952,164 bytes. The tree has no `fx/` or `miles/` directory and contains zero `.wav`, `.raw` or `.bik` files.
- Static PE32 string inventory finds 1,787 unique WAV references, 45 RAW music references and 221 BIK video/animation references. The Mss32.dll and binkw32.dll binaries are present, but the media they load is absent. Machine evidence is in `docs/STRONGHOLD_HD_MEDIA_ASSET_AUDIT_2026-12-06.json` and `docs/STRONGHOLD_HD_MEDIA_ASSET_GAP_2026-12-06.md`.
- Audio callsite analysis confirms 44.1 kHz stereo 16-bit PCM waveOut setup, 22.05 kHz stream/sample handling, a 64 KiB minimum buffer clamp, and RAW music under `fx/music/`; `german_easter1.raw` takes the ADPCM sample-type path. These are static facts; no audio runtime was executed.
- Full audio/video acceptance is blocked pending a complete legitimate asset source and immutable SHA-256 manifest. Do not synthesize or substitute missing media. A no-audio/no-video fallback is plausible but must be proven by executing the lifted original startup path.


## 2026-12-06 — string-op LODS byte/word follow-up AUTO-FIX

- Source review of the generated zero-TODO closure batch found that the first CPU-context patch still left the `LODSB` and `LODSW` expression branches emitting `rd8/rd16` without `CPU *c`; the 32-bit LODS branch had been updated.
- Added a second deterministic replacement anchor to `tools/patch_pcrecomp_lifter_for_xenon.py` and regenerated `lift32_cpu_xenon.py`; all three LODS widths now pass `c` to the guest-memory reader. `MOVS`, `STOS`, `SCAS`, and `CMPS` paths also pass `c` to every read/write helper.
- Acceptance remains pending the triggered `--check` and full 1,391-function host compile. No game code or assets changed, and no function has been production-linked.


## 2026-12-06 — sprint bootstrap: LODS CPU-context CI cancellation

- Re-read `STATE.json` and `CHANGELOG-AUTO.md` from `main`; reconciled against audited source head `599ad1e7c689f60b0230e6df9fb711475e15b65e`.
- The latest PCRecomp string-op follow-up AUTO-FIX is present in `tools/patch_pcrecomp_lifter_for_xenon.py` and generated `lift32_cpu_xenon.py`: MOVS/STOS/SCAS/CMPS and LODSB/LODSW/LODSD memory helpers are intended to receive the CPU context.
- Fast Track workflow run `47612136477` for this head is `cancelled` and has zero jobs. Therefore neither the patch reproducibility check nor the 1,391-function host compilation ran. No gate closed, no new XEX was built, and no new Xenia smoke is claimed.
- Sprint blocker: CI execution evidence is absent. Next action is to trigger a fresh CI run on the unchanged source and require `patch_pcrecomp_lifter_for_xenon.py --check` plus compilation of the full 1,391-function zero-TODO batch. The 20 x87/STI/INS* TODO functions remain fail-closed; G3 remains PARTIAL.
- Existing `StrongholdHD.xex` remains diagnostic-only (823,296 bytes; SHA-256 `656166b0cb27f6c6a490c833fe5bee8582aab8b99bdde7b52e189264c47cc9e0`); its prior Xenia frame is not gameplay proof. No source assets or game code were changed.


## 2026-12-06 — indexed indirect-CALL byte report reviewed; CI fixes staged

- Reviewed the exact-source audit artifact `StrongholdHD-PE32-CFG-9cfbbc3706637390703adb73d1480b3dd624281f` / artifact ID `15971209272`. Its `indexed-call-table-byte-audit.json` SHA-256 is `6ad525a237346908f7f2e1c77b587b01edb72801eea20f2e04208b2e71763acd` (81,949 bytes). It reads seven `.data` bases and 16 indexed load-to-call sites from the pinned PE32 (`90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`).
- Observed prefixes: `0x00566028` — 33 catalog function starts; `0x0061B6FC` — 10; `0x00624F88` — 40; `0x00624FD8` — 20. Three other candidate bases (`0x00567080`, `0x0061B4C0`, `0x0062AAF8`) contain 64/64 catalog function starts with no boundary observed. Same-block preceding index comparisons were not found at any of the 16 loads. These are byte observations only, not proven extents or index bounds; no indirect dispatch is registered.
- AUTO-FIX target 1: make the PCRecomp string-operation block a single deterministic patch replacement; remove the overlapping standalone LODS replacement so `--check` can reproduce the generated lifter. All MOVS/STOS/LODS/SCAS/CMPS helpers in generated output pass CPU context, including both CMPS reads.
- AUTO-FIX target 2: add `tools/recon` to the Fast Track Gate-A build sparse-checkout. The test stays mandatory; the previous failure was a missing checked-out file, not a failing media audit.
- G1 and G3 remain open pending expanded table bounds, closure host compile, and differential/runtime evidence. No XEX rebuild or Xenia gameplay proof is claimed here.

## 2026-12-06 — journal checkpoint: indexed jump-table follow-up (provisional)

- User explicitly reiterated that all work must be recorded in the project journal. This checkpoint is therefore written to CHANGELOG-AUTO.md, STATE.json and gates.status.
- Follow-up working analysis proposes that six of the ten previously unresolved indexed-jump bases are not conventional zero-based tables: three appear to use positive index bias (first reachable index 1–3), and three appear to use negative displacement before the nominal base (candidate entries begin 16 bytes before the nominal base). These are provisional interpretations only; no table-boundary or full target-set proof is attached in this checkpoint.
- Four remaining candidates lie in PE zero-fill/.bss storage. A suspected initialization path appears to reserve/clear 0x80 bytes and subsequently write handler pointers. Exact 32-DWORD contents, writer-function ownership, initialization ordering, and all four dispatch index domains remain to be independently verified.
- No switch-table registration, runtime dispatch, or G1 closure is authorized by these observations. Keep G1 open until exact PE-byte evidence, writer xrefs, complete index-domain proof and every target's membership in the exact-source CFG start set are recorded in an artifact and CI log.
- Existing conservative indexed-call audit remains authoritative until the follow-up is reproduced: 7 .data bases / 16 indexed load-to-call sites, three scans capped at 64 entries with no boundary observed, and no certified index domains.

## 2026-12-06 — Fast Track sparse-checkout regression fix

- Inspected failed Fast Track run 47612165858, job 145964414616. All fast regression checks and PE32 image tests passed; the Gate-A host-test step then failed with `[Errno 2] No such file or directory: 'tools/recon/audit_stronghold_media_assets.py'`. The workflow log proved the job's sparse checkout omitted `tools/recon`.
- Current main already contains `tools/recon` in the Gate-A sparse-checkout block and in `paths.yaml`; the failed run was on earlier commit 997af8797ae92fe5385b693fc1148d8724362a8c. Added an explicit assertion to `tools/tests/test_workflow_policy.py` so future changes cannot silently drop this required directory.
- Regression-fix commit: `36c90bbfc8d2d0fba589a98c894548ad3330c093`; test-policy blob: `adc02fb20bbf743edcc8c554a1d876384270297f`. Fast Track will run on this push. No XEX was built in the failed run because host tests stopped before XSDK provisioning.
- The canonical PCRecomp Xenon patch remains `tools/patch_pcrecomp_lifter_for_xenon.py`; the closure workflow already invokes its deterministic `--check`. The next CI evidence must confirm the generated lifter and CPU-context string helpers compile; no production linkage is authorized yet.


## 2026-12-06 — PCRecomp lifter repair, full closure compile and diagnostic XEX2 evidence

- Fixed the deterministic Xenon lifter patch against the actual pinned upstream source. The string-op block is now replaced as one canonical region; MOVS/STOS/LODS/SCAS/CMPS memory helpers consistently receive `CPU *c`. Updated the generated `lift32_cpu_xenon.py` and corrected its exact source-boundary matcher. Patch reproducibility passed in the PCRecomp CFG and startup workflows. Related commits: `0a1956bf65af96932b438059a6ab844aea4b33a0`, `0124bd3d2c952bc5ec32b351b69815071c808176`, `386c952f6085e51b5762b87d473fd2931180290a`, `d6d023831b894e26786ff8631b336c3ce35d36ef`.
- Fixed the Gate-A sparse-checkout manifest: `tools/recon` is now represented in `paths.yaml`. The mandatory smoke harness and owner-authorized 44-volume source lock passed on Fast Track run `47612769822`.
- Fast Track Gate-A passed host tests, static analysis, R101 source gate, pinned XSDK libraries/toolchain and native XEX2 build. XEX: `StrongholdHD.xex`, 827,392 bytes, Title ID `0x53545250`, SHA-256 `55ba19b16b421ef7d293b6151390074d3d4ea3329fa2d1fab8cc5b0aaa6f0e80`. Build artifact ID `15972151299`.
- Xenia Canary completed successfully at 1280×720, but its captured frame remains `NONBLACK_FRAME_UNVERIFIED`; the screenshot is the diagnostic HUD, not the original Stronghold menu or gameplay. It explicitly reports core data 0/5, missing MLB/TEX and image. A non-black frame and successful emulator process launch are not gameplay-render proof. Xenia artifact ID `15972008310`.
- Diagnostic pre-release published: `pre-4239-d6d023831b894e26786ff8631b336c3ce35d36ef` (`[DIAG] pre-N`). The v1.0 publication job correctly skipped. GATE-B and G3 were skipped because the commit-pinned private full-asset source is not mounted in CI; no physical Xbox 360 test occurred.
- Exact HD 1.11 CFG recovery passed in run `47612769825`: 7,434 catalog rows (4,168 starts / 3,266 aliases), 2,059,552 recovered instructions, 96.41% reported code-byte coverage. All 4,168 start extents are positive, disjoint, size-consistent and have entry-boundary instructions. Four startup candidates are fully byte-covered. This is catalog/bounds evidence only.
- Direct-call closure lift passed in run `47612769823`: 1,411 reachable start rows, 4,979 direct-call references, 1,409 unique direct targets and 619 indirect CALL sites. Of 1,411 functions, 1,391 contain zero `RECOMP_TODO` and compiled into a host ELF64 object; 20 remain fail-closed (primarily x87, plus STI and INS*). Generated C SHA-256 `2f43dfe5554d0c7778a87573b15851f77233f5a670d8654dccd8724094ed764a`; object SHA-256 `8534acf4253bd004f1c7da5a35d78affcee85b3d14cf1cc615de21d3cf8e2b0c`. This is not a Xenon build or runtime differential proof. No closure function was registered in production dispatch.
- The first startup-wiring attempt on run `47612769829` stopped at `CMAKE_STARTUP_INSERT_MARKER_NOT_FOUND` after the CMake structure had changed; it made no production-source commit. The subsequent workflow was revised to preserve the startup slice as research-only evidence. The experimental CMake option remains OFF by default; bootstrap execution remains gated.
- Mandate ledger remains conservative: G1 RECON is PARTIAL; G2-G12 remain pending. No original-game menu, gameplay, audio, save/load, full campaign, 720p/60 acceptance, physical-console launch, or playable v1.0 is claimed. Keep the 20 TODO functions and all indirect-call sites fail-closed.


## 2026-12-06 — 256-entry indexed-call audit and x87 raw-80 expansion

- Exact-source PCRecomp CFG run `47613194888` succeeded on the pinned Stronghold HD 1.11 PE32. Artifact `StrongholdHD-PE32-CFG-5b02db7671d3e3fbbc041b035d5191a87aeee3be`, ID `15971997862`, size 26,230,436 bytes; indexed audit JSON SHA-256 `446c3799b71f182cc982efc8f81b9ecf19e9f53caf401847ac202b8ea0e4a0c9`.
- Seven candidate indexed-call bases were inspected over 256 DWORDs each. Observed contiguous initial code-pointer prefixes: `0x00566028` — 33; `0x00567080` — 110; `0x0061B4C0` — 108; `0x0061B6FC` — 10; `0x00624F88` — 40; `0x00624FD8` — 20; `0x0062AAF8` — 70. There are 16 indexed load-to-CALL sites and no same-basic-block preceding index comparisons found. These are bounded observations, not certified table extents/index domains; 0x0061B4C0 contains further code-looking entries after an initial zero/small-integer transition. No dispatch registration was emitted.
- Added raw-80 x87 helpers for ordered/unordered FCOM/FUCOM, FCOMPP, FLDPI and FNCLEX, plus unit coverage in `xbox360/tests/test_x87.c`. The mandatory HLE host test runner now compiles/runs the x87 regression binary before other HLE tests. Latest run on the prior head stopped at patch --check before the tests were accepted; current Gate-A workflow includes the x87 runner but needs fresh CI verification.
- Root cause of the last PCRecomp `--check` mismatch: the `X87_FPU_METHOD` literal included one trailing newline beyond the committed generated method. The patcher now calls `X87_FPU_METHOD.rstrip("\n")` so generated text matches the committed lifter. Fresh closure/analysis CI is required to prove reproducibility and rerun the 1,411-function host batch.
- The previously verified diagnostic XEX remains 827,392 bytes, SHA-256 `55ba19b16b421ef7d293b6151390074d3d4ea3329fa2d1fab8cc5b0aaa6f0e80`, Title ID `0x53545250`. Xenia primary boot survived 15 seconds but showed only the project diagnostic scaffold, not original Stronghold. No G4/G5, gameplay, XSDK lifted-batch build, physical-console, JTAG or GOD acceptance is claimed.
- G1 and G3 remain PARTIAL; all G2–G12 remain open. No original archive bytes were modified, and no proprietary game assets were added to public distribution.


## 2026-12-06 — Fast Track XEX2 refresh and indexed-call audit review

- Fast Track run `47613643172` passed source-lock smoke, host GM1/MAP fixture tests, Gate-A host/XSDK build, XEX2 packaging, release-lock and diagnostic pre-release preparation. G3 and Gate-B real-asset jobs correctly skipped because the private full-asset source is not mounted in CI. The v1.0 job correctly skipped.
- New diagnostic XEX2: `StrongholdHD.xex`, 831,488 bytes, Title ID `0x53545250`, SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`; one executable in the build artifact. Build commit `f3559c6f4660d32452189fcf70d87a50aef62723`; CI artifact `15972238147`. The XEX is unsigned as expected for Freeboot/RGH/JTAG; no physical console boot is claimed.
- Build log shows 77 native translation units, including PE32 bootstrap/loader, HLE, x87, GM1/MAP/TGX/SHBE readers, map rendering, controller input, RTS simulation, build preview, pathfinding, economy/inventory, build queue, unit movement and selection. Compilation does not prove that the original Stronghold game loop or all systems are wired/working.
- Xenia Canary was still running at journal checkpoint. Previous Xenia result remains diagnostic-only and reported 19 skipped PPC instructions; wait for the current run's screenshot/log before assessing it.
- Reviewed the successful 256-DWORD indexed-call audit artifact from CFG run `47613194888` (artifact `15971997862`, source PE SHA `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`). It records 16 indexed load-to-call sites over seven .data candidate bases. Contiguous code-pointer prefixes observed: `0x00566028=33`, `0x00567080=110`, `0x0061B4C0=108`, `0x0061B6FC=10`, `0x00624F88=40`, `0x00624FD8=20`, `0x0062AAF8=70`. Several following slots contain zeroes or non-code data. These prefix lengths are not proven table bounds, callable target sets, or index domains. No switch table was registered; G1 remains open.
- Refreshed CFG recovery, direct-call closure lift and startup smoke workflows were launched on the current main lineage. Earlier runs on commit `0e61d40b` failed because the deterministic lifter patcher still expected obsolete double-based x87 helper anchors; current main drops those obsolete anchors. Do not treat the earlier failures as current-head evidence.
- No original-game menu/gameplay, audio, save/load, full campaign, 720p/60 acceptance, physical Xbox 360 launch, or playable v1.0 is claimed.


## 2026-12-06 — Xenia evidence review, runtime-lifter failure and next queue

- Inspected the actual Xenia Canary screenshot from run `47613643172` (artifact `15971853999`). The 1280×720 frame is the project's own diagnostic HUD, not the original Stronghold menu or gameplay. HUD reports `CORE DATA: CHECK DATA FOLDERS: 0/5`, `MLB: MISSING (0 entries)`, `TEX: MISSING (0 strings)`, `IMAGE: NOT FOUND (0x0)`, `menu: catalog not loaded`, and `mission: text unavailable`. It also displays a controller mapping/debug overlay. The displayed Russian test label is not sufficient proof of the complete text pipeline.
- The accompanying Xenia log confirms that `GAME:\StrongholdHD.xex` loaded as an unencrypted XEX2 module. Xenia's visual JSON says `NONBLACK_FRAME_UNVERIFIED`, 1280×720, nonblack ratio 1.0, 575 unique colors; its own interpretation correctly warns that a nonblack frame is not proof of correct gameplay rendering.
- Host log records an unresolved extern call to `SetUnhandledExceptionFilter`, plus three XAM imports marked unimplemented (including `NetDll_getpeername` and `GetTimeZoneInformation` / `SetUnhandledExceptionFilter` in the import table); the XEX log-output path attempts fall back from unavailable `device:\storage` / `\Device\Mass0` to cache. These are runtime/HLE follow-ups, not evidence that the game loop works.
- Xenia Canary job completed `success` as a CI smoke process, but acceptance remains diagnostic-only. It does not close game rendering, asset loading, original menu, simulation, audio, save/load, campaign, or physical Xbox 360 gates.
- Direct-call closure workflow `47613643140` on commit `f3559c6f4660d32452189fcf70d87a50aef62723` failed while translating the first target: `AttributeError: 'Lifter' object has no attribute 'is_sse'` at `lift32_cpu_xenon.py:450`. The checked-in generated file fetched from main contains a textual `def is_sse(self, insn)`, so the discrepancy between the workflow's runtime-imported module/class and the checked-in file is unresolved. Do not count this as an x87/SSE semantic failure or a successful closure lift; add a deterministic import/class API smoke test and identify the actual loaded module path before changing translation semantics.
- The same f3559 CFG recovery workflow `47613643115` failed later in its differential leaf-lift step with the same `Lifter.is_sse` AttributeError; its CFG/catalog evidence may still be useful, but the differential leaf-lift subgate is failed.
- Fresh CFG run `47613841115`, direct-call closure run `47613841138`, startup-lift smoke `47613841054`, and Fast Track run `47613841127` were running on commit `c7a9f717` at this checkpoint. The Fast Track XEX2 build and host tests had passed; its Xenia Canary and release-lock jobs were still running.
- Current technical priority: resolve the runtime module/class discrepancy for `is_sse` with an import-path + `hasattr(Lifter, "is_sse")` preflight; add a CI smoke test that instantiates `Lifter` before expensive PE lifting; preserve fail-closed SSE/x87 handling. Then re-run closure and leaf differential. Continue indexed-call domain proof only from exact PE bytes and predecessor CFG/dataflow; do not infer table bounds from contiguous code-pointer prefixes.


## 2026-12-06 — PCRecomp SSE helper deletion: root cause and source fix

- Corrected the diagnosis from the prior checkpoint. The checked-in source at `c7a9f717` did contain the SSE helpers, but the deterministic patcher sliced the source from `def fpu` up to `def sse`. The upstream SSE helper methods located between those anchors (`_is_xmm`, `_xi`, `is_sse`, `_ss`, `_sd`, `_xm`) were therefore silently deleted from the generated Xenon lifter. `translate()` still called `self.is_sse(insn)`, producing the observed AttributeError.
- Fix commit `7f1310b80af13ea3baa172998bc30c7b3d8cc79a` changes the x87 replacement end anchor to the SSE section comment (`# ---- SSE ----`) and restores the six helper methods in `lift32_cpu_xenon.py`. The SSE instruction body remains fail-closed as `RECOMP_TODO`; this change restores classification/operand helpers and does not claim SSE semantics are implemented.
- Current main at checkpoint: `8fbe282a9d15abd68939e0a9b3b4c41a605883f0`, which includes the fix commit. Validation pending: direct-call closure run `47613972889` (on fix commit), CFG recovery run `47613972839`, Fast Track run `47613972862`, and startup smoke `47613972906`.
- Do not close the lifter gate until patcher reproducibility, module/class API availability, and the fresh direct-call closure lift all pass. If closure lift passes, preserve the zero-`RECOMP_TODO` filter and inspect all remaining TODO/error categories before any production integration.

## 2026-12-06 — indexed dispatch proof, BSS range blocker, corrected lifter and fresh CI

- Exact-source indexed indirect-CALL scan: run 47613194888, artifact 15971997862, ZIP SHA-256 `e424d3eda003fa0bc95d7ab8a7722e43de975644d5849585a67c03ff3bbe7f3a`, audit JSON SHA-256 `446c3799b71f182cc982efc8f81b9ecf19e9f53caf401847ac202b8ea0e4a0c9`. Seven candidate bases show contiguous catalog-function-start prefixes 33/110/108/10/40/20/70 across 16 indexed load-to-call sites: 391 entries, 371 unique memory slots, 20 overlapping slots, 289 unique target addresses. Every observed entry maps to a catalog function-start row. The 0x624FD8 view begins 20 DWORDs into the 40-entry 0x624F88 prefix. These prefixes are byte-scan observations, not certified table extents or index domains.
- Resolved six embedded .text switch tables from exact PE bytes and predecessor CFG conditions: four use positive biased indices 1..3; two use negative indices -4..-1 after SUB ECX,4 / JB. All 20 exact targets match recovered CFG basic-block starts. Bases: 0x536A18, 0x536B14, 0x536BA4, 0x5421F8, 0x5422F4, 0x542384. This corrects the earlier provisional “three positive / three negative” description: the verified split is four positive and two negative.
- Rechecked the four runtime-initialized BSS switch arrays. Allocator 0x45F270 clears 0x80 bytes per table and initializer functions 0x440100 / 0x442920 write 32 DWORD targets per array (128 entries total). Three dispatch paths use index 0. The 0x71CC80 dispatch at 0x4402D4 uses ECX=zero_extend(AL) on AL==0x40, i.e. index 64, outside the known 0..31 initialized range and at base+0x100. No matching 65th entry/writer is proven. All 128 initialized targets decode in .text, but the current CFG has not seeded them as basic-block roots. Therefore the four-table BSS subgate remains partial and G1 stays open.
- Local audit JSON: `G1_JUMP_TABLE_AUDIT_2026-12-06.json`, 9,331 bytes, SHA-256 `8c542f2140c4210c6f5b0eb70fb58c1a44db3307e80182c10979cc8eac9e2054`; kept as a conversation artifact, not uploaded to the public repository.
- CFG run 47613972839 succeeded on exact Stronghold.exe SHA-256 `90436b1c...542be9a0`: 7,434 catalog rows (4,168 starts / 3,266 aliases), 2,059,552 instruction records, 96.41% reported .text coverage. Leaf differential PASS: 2,007 cases. Catalog remains research-only; 3.59% of .text is unreconciled.
- Direct-call closure run 47613972889 succeeded after fix commit 7f1310b80af13ea3baa172998bc30c7b3d8cc79a. 1,411 reachable functions; 1,394 zero-TODO functions host-compiled; 17 functions fail-closed (x87 arithmetic/transcendentals, STI, INS*); 0 translation exceptions. Generated C: 17,727,913 bytes SHA-256 `e80ef6861aa96d278f36a7b3ebe3df2d7f483e7c87f90ddbd4d35b1dcdbc1c65`; host object: 6,739,144 bytes SHA-256 `19fceaed8721cc14086b083260e93f6c5e5fc9a5a6fd1f74a3384ba5abd73da9`. Host compile only; no Xenon XSDK build or production linkage.
- Root cause/fix retained: patcher x87 replacement previously deleted six SSE classification/operand helpers between `def fpu` and `def sse`. Commit 7f1310b80 changes the end anchor to the SSE section comment and restores helpers; fresh closure lift now has zero exceptions. SSE instruction semantics remain fail-closed.
- Startup smoke run 47613972906 succeeded for four PE entry/CRT/WinMain/security-cookie functions: 95,077-byte C SHA-256 `8b95eb29ee3a81b7ec6aa8aedb703b27a56ebf23be7aedd1796748a34161f005`; 40,016-byte host object SHA-256 `dd6904fb4d62c927d2c1f198cdd7c91560dbc8fdc1b77400eac8cd59cf2099ee`; TODO=0. Explicitly `production_linked=false`, `dispatch_registered=false`, `entrypoint_wired=false`, `execution_ready=false`. G4 remains pending.
- Fast Track run 47613972862 succeeded: diagnostic `StrongholdHD.xex` 831,488 bytes SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`; R101_PASS (84 diagnostic-XEX imports, NAND=0, flash=0). Xenia process survived 15 seconds, but the cropped 1280x694 client viewport was BLACK_FRAME (nonblack pixel ratio 0.0). This is not gameplay/render acceptance; G5/G7/G11 remain open. The diagnostic pre-N package contains no original game data; final v1.0 publication was skipped.
- No production entrypoint wiring, XSDK build of the lifted closure, real menu/map render, gamepad scenario, save/load, JTAG playable package or GOD/STFS install was produced. G1 and G3 remain partial; G2 remains blocked by strict order.


## 2026-12-06 — Private game-resource integration stage (HD / DE / Stronghold 2001)

- Reconstructed the approved data-only resource stage from the three owner-supplied local archives and the three already-validated prebuilt inputs. Original HD/DE/2001 source archives were not modified. Every one of the 1,016 selected payload files was checked against the existing per-file SHA-256 manifest: 327,324,799 payload bytes, zero mismatches.
- Active HD data tree now sits beside the current XEX in a private integrated Aurora folder: `StrongholdHD.xex` + `data/`. It includes 513 TGX, 29 gfx8 source files, 180 GM1, 179 HD MAP, 1 HLP, 6 baked SHBE, verified Russian `sh.tex` and `stronghold.mlb`; reference originals are kept outside the active `data/` path.
- Separate, non-auto-loaded variants are preserved: 78 unique DE maps (95 exact SHA aliases reuse HD files) and 26 unique/different Stronghold 2001 files (750 byte-identical assets are SHA aliases). Unsupported DE artwork/help/fonts and Stronghold 2001 WAV/JPG remain excluded from active runtime payload pending adapters; no fake audio/video/UI resources were added.
- Revalidated all six SHBE v1 RGBA8 images using the native `shbe_decode.c` header contract (version 1, kind 2, pixel count, dimensions, payload length and CRC32): 1 atlas at 512×577 and 5 DE images at 1280×720. The data manifest and generated SHA256SUMS cover every selected payload.
- Created private integrated stage `StrongholdHD_Xbox360_Integrated_Stage.zip`: 220,507,727 bytes, SHA-256 `d7fe263f80531a101c3b5d45dea59d993d3f177e71cb3ac87378643e6077426a`; ZIP CRC test PASS; exactly one executable, `StrongholdHD.xex`. XEX2 is 831,488 bytes, SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`.
- This is a private data-integration/install stage, not a playable release. It does not prove that the current diagnostic XEX consumes all staged GM1/TGX/MAP resources or that the original menu/game loop works. DE and Stronghold 2001 variants are not automatically loaded. G6 remains PENDING until the runtime data-consumption path and manifest-locked real-asset CI/acceptance are verified. No proprietary game assets were committed to the public repository.


## 2026-12-06 — raw-80 x87 comparisons, full direct-call closure pass and diagnostic Xenia capture

- Fixed the PCRecomp Xenon lifter replacement boundary. The prior replacement from `def fpu` to `def sse` had also removed the intervening SSE operand/classification helpers (`_is_xmm`, `_xi`, `is_sse`, `_ss`, `_sd`, `_xm`). Commit `7f1310b80af13ea3baa172998bc30c7b3d8cc79a` now replaces only up to the `# ---- SSE ----` section and restores the helper block. Patcher reproducibility and class helper presence pass; SSE instruction semantics remain fail-closed.
- Added raw-80 x87 helpers for ordered/unordered comparisons (`FCOM`/`FUCOM`, `FCOMPP`/`FUCOMPP`), `FLDPI` and `FNCLEX`. The new regression suite is part of mandatory Gate-A; `x87_raw80: PASS` in Fast Track run `47614374317`.
- Direct-call closure run `47613972889` completed successfully: 1,411 reachable start rows, 4,979 direct-call references, 1,409 unique direct targets and 619 indirect CALL sites. Of 1,411 attempted functions, 1,394 contain zero `RECOMP_TODO`, 17 remain unsupported, and 0 lift exceptions occurred. The 17.7 MB generated C compiled to a 6.7 MB Linux ELF64 host object. Generated C SHA-256 `e80ef6861aa96d278f36a7b3ebe3df2d7f483e7c87f90ddbd4d35b1dcdbc1c65`; host object SHA-256 `19fceaed8721cc14086b083260e93f6c5e5fc9a5a6fd1f74a3384ba5abd73da9`. This is coverage/host-compile evidence only, not an independent x86 differential, Xenon XDK build, production link or runtime proof.
- The comparison/constant helpers reduced the previous unsupported-function count from 20 to 17. Remaining categories include FADD/FSUB/FMUL/FDIV variants, FPATAN, FSQRT, FPTAN, FPREM1, FCOS, FSIN, plus `STI` and `INSB`; these remain fail-closed.
- PCRecomp CFG run `47613972839` passed: 7,434 catalog rows (4,168 starts, 3,266 aliases), 2,059,552 instruction records and 96.41% recovered .text byte coverage. All start extents are positive, disjoint and entry-aligned. The 256-DWORD exact-PE scan found 7 candidate bases and 16 indexed load-to-call sites. Initial contiguous code-pointer prefixes are 33, 110, 108, 10, 40, 20 and 70 entries. The 0x0061B4C0 window contains 118 code-looking catalog/function-extent targets but only 108 contiguous pointers before the first three non-code values. No same-block index comparisons were found; these observations are not certified table bounds or index-domain proof.
- The reviewed integer-only leaf differential passed 2,007 cases. Its reference remains a manually translated host oracle, not an independent x86 emulator.
- Startup lift smoke run `47614374328` passed for PE entrypoint, security-cookie helper, CRT startup and WinMain candidate: 0 TODO markers; 95,077-byte generated C and 40,016-byte host object compiled. The valid JSON report explicitly says `production_linked=false`, `dispatch_registered=false`, `entrypoint_wired=false` and `execution_ready=false`. A separate workflow fix corrected the report's trailing newline; this did not change production code.
- Fast Track run `47614374317` passed archive lock, host tests, x87 tests and XEX2 build. `StrongholdHD.xex`: 831,488 bytes, SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`, Title ID `0x53545250`, 2 import libraries and 3 sections. The package contains exactly one `StrongholdHD.xex`; it is still diagnostic-only.
- Xenia Canary survived the 15-second smoke. Three client-viewport samples at 7/9/11 seconds were all nonblack (ratio 1.0), but the rendered content is only the project's diagnostic HUD/controller overlay: CORE DATA 0/5, MLB missing, TEX missing, IMAGE not found, menu catalog not loaded and mission text unavailable. This is not the original Stronghold menu or gameplay.
- Diagnostic prerelease `pre-4270-b928b1d5a1fcb31dbe72dd0717777127e9c6b175` published `StrongholdHD-DIAG-pre-N.zip` (353,629 bytes, SHA-256 `1935f99f847e10365ad711709038cbea6bb224beda4f5abf700c4e941b41ecee`). Final v1.0 release remains skipped; JTAG playable acceptance and GOD remain blocked.
- Current gates: G1 partial (table extents/index domains and indirect targets unresolved); G3 partial (17 unsupported functions; host object only); G4 research-only; G5 diagnostic HUD only; no physical Xbox 360 acceptance.
- Next: implement exact raw-80 arithmetic, then transcendental x87 operations; keep `STI`/`INSB` fail-closed. Resolve the 619 indirect CALL sites, prove table index domains/extents, close the remaining .text coverage gap, and validate ABI/SEH/HLE before any production entrypoint wiring.


## 2026-12-06 — Fast Track checkpoint on a2f1653dafe2

- Re-read STATE.json, CHANGELOG-AUTO.md and live `main` before the sprint. Main HEAD at bootstrap: `a2f1653dafe2417e48c73d4c314d3165bdcc3a11`; the preceding commit only corrected the integrated-package checksum in `gates.status`.
- Fast Track run `47614850623` completed successfully on the exact HEAD. Gate-A host tests and host static analysis passed; pinned XSDK toolchain/cache and native XEX2 build passed. Build artifact `15972963155`: ZIP 367,006 bytes, SHA-256 `7d53b0a1adb1a1c07d73d927d7d30c3d3776d42440b2595d654e93e64547dff4`. Built `StrongholdHD.xex`: 831,488 bytes, SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`, Title ID `0x53545250`.
- Distribution artifact `15972848444`: ZIP 360,254 bytes, SHA-256 `d27334561996c4ae8fd1f61e313e4d6c87300cfa223da9445f38e1fd8accc254`. Nested JTAG/XEX2 ZIP: 357,792 bytes, SHA-256 `69b0da042fad07e5471a514cf7a6546528d8291c02c5bf4b1fc713781a1d48c5`; independently enumerated archive contains exactly one executable, `StrongholdHD.xex`, with the expected SHA-256. This package remains diagnostic-only, not a playable JTAG release.
- Xenia artifact `15972464892`: process survived 15 seconds. Screenshot viewport 1280×694 has nonblack ratio 1.0 but exactly two colors; visual content is only the diagnostic HUD/controller overlay (CORE DATA 0/5, MLB/TEX/image unavailable, menu catalog not loaded, mission text unavailable). No original Stronghold menu, gameplay, 10-minute loop, controller acceptance or physical-console test is proven.
- GATE-B private real MAP/GM1 and G3 reference jobs were skipped because private asset CI credentials/source were unavailable. No G1–G12 gate newly closed. G1 remains partial; G3 remains partial (17 unsupported functions); G4/G5/G7/G11 remain unaccepted; GOD remains blocked.
- No production code was changed. Do not mistake a successful diagnostic build or a nonblack HUD for game execution. Next: continue G1 by seeding the 128 initialized BSS targets as CFG roots and resolving the `0x0071CC80` index-64 range mismatch, then indirect-call attribution and .text coverage; parallel G3 work is exact raw-80 x87 arithmetic with independent differential tests. Entrypoint remains unwired.

## 2026-12-06 — Expanded source corpus and optional help/audio add-on

- Re-read the current Library HD, DE, Stronghold 2001 and Streaming Assets RAR5 archives through libarchive. All four source SHA-256 identities matched the project source lock; 2,939 file entries across the four archives were extracted/read with zero decompression errors (918 HD, 794 DE, 859 2001, 368 Streaming Assets).
- Audited the public `ARHIVE/` source lock: 23 HD volumes / 561,339,346 bytes and 21 HD VIDEO volumes / 509,536,128 bytes. All 44 source volumes remain excluded from release packages.
- Created a private optional add-on `StrongholdHD_Optional_Content_Addon.zip` (111,886,085 bytes; SHA-256 `ca5089c1a4ac9af6eb128396e7b0535a45efe9116a6aff4b118ee3c4792b89dd`). It contains 1,042 payload files / 114,146,017 bytes, with ZIP CRC and every per-file SHA-256 check passing.
- Add-on preserves 368 HD Streaming Assets help files, 621 DE help/visual files (405 HTML, 212 PNG plus CSS/TTF) and 53 WAV files from the separate Stronghold 2001 Super Castle Attack mini-game. These are optional corpora only; no HTML renderer or main-game audio path is claimed.
- The 21-volume HD VIDEO archive remains source-only: prior audit identifies 174 VP8/WebM clips. Current title has no supported WebM/H.264/Bink playback subsystem, so no raw video files were put in active `binks/`.
- Fast Track run `47614850623` on `a2f1653dafe2417e48c73d4c314d3165bdcc3a11` passed smoke, archive lock, host tests, Gate-A/XEX2, Xenia Canary and release-lock. Gate-B/G3 were skipped; v1.0 publication was skipped. XEX2 remains 831,488 bytes / SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`, diagnostic-only.
- No proprietary source archives or extracted game payloads were committed. See `docs/RESOURCE_CORPUS_EXPANSION_2026-12-06.md`. Full gameplay/engine integration remains open.
- Fast Track run `47616326667` on `c8ff3994ee7203b24eefa82e1a7d003dfa005f60` completed successfully: archive lock, host fixture/packager smoke, Gate-A host tests/static analysis, XSDK XEX2 build, distribution validation and Xenia process smoke all passed. Build artifact `15973691450`; distribution artifact `15973428358`; Xenia artifact `15973383809`.
- Re-downloaded and inspected the exact distribution artifact: outer artifact ZIP SHA-256 `5a78a2ad4c956516d4cd81bc412e693b3a770b05a8b18f35b21e18d0ff967321`; nested `StrongholdHD-XEX2-FreeBoot.zip` 357,794 bytes, SHA-256 `4ff8f642ba7ede7d3a628d986ff1382de1f8cf7bcf92eed15f8eb440a7e611a8`; exactly one executable, `StrongholdHD.xex`, 831,488 bytes, SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`.
- Xenia smoke artifact was independently inspected. Process survived; 1280×720 capture, 1280×694 viewport, nonblack ratio 1.0, two unique colors. Screenshot is still diagnostic HUD only (`CORE DATA 0/5`, missing MLB/TEX/image, menu catalog unavailable); original Stronghold gameplay is not running. No G1–G12 gate closed; JTAG/GOD release remain blocked.
- Next G1 action: resolve 128 BSS CFG roots, four BSS table extents/index domains and 509 register-indirect CALL sites; do not infer targets from scan heuristics. Parallel G3 work remains the 17 fail-closed x87/STI/INS* operations.


## 2026-12-06 — vFINAL sprint checkpoint: XSDK/XEX2 build verified (run 47617070929)

- Reconciled the live `main` head: `4729953e4bf98a0e485e19e3d875791b0468eea8`. The current run is `https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47617070929`.
- OWNER-AUTHORIZED SOURCE ARCHIVE LOCK passed for all 44 HD source volumes; host GM1/MAP fixture + Aurora packager smoke steps completed successfully.
- Gate-A passed: fast regression checks, host tests, `-fanalyzer`, R101 source gate, pinned XSDK provisioning, XSDK libraries/toolchain, and native XEX2 build.
- Downloaded and independently inspected build artifact `StrongholdHD-build-381a6a2eef574bab2e8664cc3737d2408bddeb1a` (artifact ZIP SHA-256 `66fc4433bf31792a65edb780dce68a0e3f5f50bf8f5609beaef24749f7061e39`). `StrongholdHD.xex`: 831,488 bytes; SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`; XEX2 retail check PASS; Title ID `0x53545250`; two import libraries / three PE sections.
- The XEX hash is unchanged from the prior diagnostic scaffold. The build proves a reproducible native XEX2 build, not execution of the original PE32 entrypoint or Stronghold game loop.
- Prepared F-1 staging archive `StrongholdHD-XEX2-FreeBoot.zip` (357,791 bytes; SHA-256 `cbd693442d8588f5eae4d5bfb082d4b08699df607565f1b597b342be53dc63dd`). It contains exactly one XEX, plus README/checksums/changelog; it contains no game data and is NOT a playable JTAG release.
- Gate-B and G3 reference jobs skipped because private real MAP/GM1 sources are not mounted in CI. Xenia Canary was queued at checkpoint; diagnostic pre-N publication was in progress; v1.0 release correctly skipped by release lock.
- No G1-G12 mandate gate is closed by this checkpoint. JTAG playable acceptance and GOD remain blocked. Next: capture Xenia result and diagnostic pre-release status, then continue G1 BSS CFG roots/table-domain proof and indirect-call attribution; private runtime data integration remains required before game-loop acceptance.


## 2026-12-06 — Miles no-audio HLE and Fast Track 47617440157

- Added 34 exact decorated `Mss32.dll` import bindings. The adapters are explicitly **offline/no-audio**, not playback stubs advertised as sound: `AIL_waveOutOpen` returns the driver's failure code and clears guest output handles so the original PE32 caller selects its observed audio-disabled branch. Sample/stream/file operations fail closed and do not fabricate handles, decoded data, or buffer readiness.
- Added host ABI tests for the Miles driver-open return, output-pointer clearing, stdcall stack cleanup, null stream handles, failed file reads/sizes, sample status, and non-ready buffers. The registry test verifies all 34 decorated Miles imports bind to the expected dispatch stubs.
- Fast Track `47617440157` on commit `0694ab7051786d858684f12df7cf6daf65d548e2` completed SUCCESS. Gate-A host tests passed (`win32_hle: PASS`, `win32_hle_registry: PASS`, full host suite PASS), host `-fanalyzer` checks passed, and the XSDK build passed XEX2 validation.
- New `StrongholdHD.xex`: 831,488 bytes; SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`; Title ID `0x53545250`; 2 libraries / 3 sections. Build artifact ID `15973982716`.
- Xenia Canary ran the exact XEX for 15 seconds at 1280×720. The captured non-black frame has exactly **2 colors** and is classified `NONBLACK_FRAME_UNVERIFIED`; this is diagnostic HUD/process-survival evidence, not game rendering or gameplay. Xenia artifact ID `15973639810`.
- Static original-PE import name/ordinal binding coverage after the Miles additions is 164/185 (88.65%); the startup direct-call-closure IAT subset is 134/146 (91.78%). Remaining imports include 11 Bink names, SHGetFolderPathA, RaiseException/RtlUnwind and other Win32/OLE names. These are binding counts, not semantic/runtime acceptance.
- The release ledger still reports 1/11 gates closed, G1–G9 incomplete, and `release_authorized=false`. Private G3 and Gate-B jobs were skipped. No JTAG game release was published; the XEX remains a non-playable diagnostic build.


## 2026-12-06 — Fast Track #4300 verification

- Workflow run `47617440157` at source HEAD `0694ab7051786d858684f12df7cf6daf65d548e2`: SUCCESS.
- Host smoke, 44-volume immutable source lock, Gate-A host/XSDK/XEX2 build, release preparation, release lock, and diagnostic prerelease publication completed successfully.
- Xenia Canary job completed successfully only for the existing 15-second diagnostic process-survival check. This does **not** establish original Stronghold rendering or gameplay; the captured frame remains the two-color diagnostic HUD.
- Gate-B private MAP/GM1 spot-check and G3 independent 512-record pixel-oracle comparison were skipped. G1 remains partial; G2/G4-G12 remain open or pending as recorded in `STATE.json`.
- Artifact IDs: build `15973982716`, normalized `15974400578`, Xenia `15973639810`, distribution `15973639691`.
- Release decision remains diagnostic-only; v1.0 is skipped and unauthorized. No original PE32 entrypoint, game loop, original menu/map, controller-only scenario, or physical Xbox launch is accepted.
- Next technical focus: resolve exact-source indirect-call targets and indexed jump-table domains for G1; keep SEH/Bink imports fail-closed until semantics and ABI are proven.


## 2026-12-06 — Bink no-video fallback implemented (pending CI validation)

- Added exact decorated bindings for all 11 original `binkw32.dll` imports. `BinkOpen` returns NULL because the pinned source archive has zero BIK files despite 221 unique PE32 BIK references. The immediate `BinkSetVolume(NULL, 0, 0)` call is explicitly safe. No fake Bink handle or decoded frame is created.
- The adapter fails closed if frame/close/pause operations receive a non-NULL handle. NULL frame operations report not-ready/failure; they never claim to decode or copy a frame. `BinkSetSoundSystem` reports unavailable audio. The renderer's two `BinkDDSurfaceType` calls remain a known risk because returning zero is not runtime validated.
- Added host tests for all 11 decorated names, BinkOpen NULL return, BinkOpenMiles NULL return, BinkSetSoundSystem failure, null-safe BinkSetVolume, frame-operation failure/not-ready values, and stdcall stack cleanup.
- Static CFG audit found the original Miles audio-driver failure branch: after `AIL_waveOutOpen` failure, the game clears `[ESI+8]`, configures the Bink sound callback, then branches directly to the audio initializer epilogue at `0x00469136`. It bypasses sample handles, stream setup, and the two locked sample-buffer allocations. This supports a no-audio startup path but does not prove runtime startup.
- Detailed evidence and limitations: `docs/STRONGHOLD_HD_BINK_NO_VIDEO_FALLBACK_2026-12-06.md`. This remains diagnostic-only; video/animation support is not implemented.


## 2026-12-06 — Gate-B and G3 evidence recovered and independently rechecked

- Corrected the previous checkpoint: although Fast Track #4300 skipped its optional private-asset jobs, the requested technical jobs had both **passed** in historical workflow run `47194590881` on commit `5139011556901031c12a66f29cabb51c823f7f2b`.
- Gate-B job `144569278817`: PASS. Artifact `15770830182`, ZIP SHA-256 `4ffde89da3e93c7db8f4e02888a7f59bf3e2802bd3463f05e6676e400c39d36f`. Actual HD `tile_land8.gm1`: 366,384 bytes, 512 TYPE_TILE records, 0 invalid, 512/512 overlay RLE decodes. Actual `spot-check.map`: 713,666 bytes, 7/7 typed layers, sections 1001/1036/1037 decoded and CRC-verified, 80,400-tile geometry.
- G3 job `144569278780`: PASS. Artifact `15770196910`, ZIP SHA-256 `57a93f4ccc3d4ae419093a5e1897076283da4f1cd9fcea36c6f20704ced658ba`. Pinned MIT reference `PodeCaradox/Gm1KonverterCrossPlatform` revision `8402c8ddd232739052ef1de059a031a7b59fdc90`; 512/512 records and 258,240 pixels compared, zero mismatches.
- Downloaded both artifacts and independently rechecked every retained oracle/C output pair: 512 records exact, 258,240 pixels, zero mismatches. Rechecked actual private `mission0.map` and `spot-check.map` with the archived map probe (SHA-256 `3d832e7db638d9eb83f659d0032dd2d8845b68ad9eb039a4e5bbcbb69a32bef1`); sections 1001,1002,1003,1036,1037 decode and CRC PASS on both files.
- Important qualification: run `47194590881` overall concluded FAILURE because a separate Gate-A job failed. The two requested jobs themselves concluded SUCCESS. Fast Track #4300 skipped the optional jobs because current private-source mount variables are not configured. R93/current-head reproducibility remains open; this evidence does not establish runtime asset loading or game playability.
- Updated `gates.status` and `STATE.json` with these distinct real-asset check results. No proprietary source binaries were added to the public repository.


## 2026-12-06 — SHGetFolderPathA save-path contract recovered

- Re-extracted and re-hashed the exact pinned PE32 executable; read the actual `.rdata` strings and CFG caller instructions.
- The unresolved `SHGetFolderPathA` call is not a generic path query: it requests `CSIDL_PERSONAL | CSIDL_FLAG_CREATE` (`0x8005`) and the caller appends the exact suffix `\\Stronghold\\`, with `Saves\\` and `Maps\\` children.
- A success adapter must return a real guest ANSI path backed by persistent Xbox 360 title/user storage and create/open the corresponding container. Returning an empty path, fabricated Windows profile path, or guessed `Hdd:\\` directory would be incorrect.
- `SHGetFolderPathA` remains unresolved until the XDK content-container lifecycle and HDD/USB selection policy are implemented. Evidence: `docs/STRONGHOLD_HD_SHFOLDER_SAVE_PATH_CONTRACT_2026-12-06.md`.


## 2026-12-06 — MAP-1002 / GM1 crosswalk audit checkpoint

- Reconciled the current main history through commit `a95545dde5c8a6a39636126dde142d32dd0f61d9`. Fast Track run `47618364615` is active: host GM1/MAP fixture + Aurora packager smoke passed; 44-volume source lock passed; Gate-A host tests, host static analysis and R101 passed. XSDK cache/toolchain and XEX2 build are still in progress at checkpoint. Private G3 and Gate-B jobs are skipped because the CI private-source mount is unavailable.
- Inspected the production MAP decoder and the current `map_gm1_crosswalk.c/.h`. The table contains six explicit global-record ranges (LAND8, CHEVRONS, SEA8, CLIFFS, LAND3, GOODS), with gaps intentionally unresolved. The header claims these ranges were audited against MAP section 1002, but the current local `map_corpus_probe` emits only aggregate statistics, not raw section-1002 values. Therefore this session does **not** independently validate the complete value-to-resource/entry crosswalk.
- Reconfirmed the representative HD `mission0.map` section-1002 aggregate: 80,400 little-endian 16-bit elements; min 0, max 6,421; 30,498 zeros; 553 distinct values; decoded size 160,800 bytes; CRC PASS. These aggregate values cannot prove per-value mapping or which GM1 entry is selected.
- No production code, XEX, or release package was changed. No gate was closed. G6 runtime loading and G7 rendering remain open; G3 remains partial. Next: extend the existing research probe to emit a bounded raw section-1002 binary/CSV dump (using the exact validated MAP parser/decompressor), then cross-check every nonzero global ID against the retail-derived GM1 registry and the actual HD/2001 GM1 record tables. Only after that, bind validated records into the runtime draw-command path and add a real-source regression fixture without committing proprietary assets.


## 2026-12-06 — CRC-checked MAP section-1002 export added

- Added an opt-in research CLI mode to `tools/research/map_corpus_probe.c`: `map_corpus_probe <map-file> --dump-section-1002 <output-file>`. It accepts only the known 160,800-byte section-1002 schema, uses the same production MAP container/section decoder, requires a successful decode and CRC check, writes the raw little-endian 16-bit payload, checks the complete write/close result, and exits without mixing binary data into stdout.
- Change commit: `f9a8c4aa620aaf3101d1d71b6964e31243dd44c6`. The update was committed to main, but no CI run was returned for this exact commit at checkpoint. The new CLI path is therefore **not yet compiled or executed** against the private owner corpus; no raw dump or crosswalk verification is claimed.
- Next: build the probe with the repository's pinned host toolchain, run it against HD `mission0.map` and the complete 415-map corpus, verify the emitted payload's SHA-256/size/CRC and compare every distinct nonzero value against the six GM1 resource ranges and actual record counts. Keep proprietary payload dumps private.


## 2026-12-06 — Fast Track #4320 final build checkpoint

- Run `47618364615` completed the mandatory Gate-A build successfully: host tests, host static analysis, R101, pinned XSDK provisioning and XEX2 build passed. Smoke/packager and the 44-volume immutable source lock also passed. PREP-RELEASE and RELEASE-LOCK passed only for diagnostic status.
- Private G3 reference and Gate-B real MAP/GM1 checks were skipped. Xenia Canary was queued at the latest job inspection; diagnostic pre-N publication was still in progress. v1.0 was skipped by release lock. No original gameplay acceptance or release authorization.
- This run's HEAD predates the new raw section-1002 export utility commit. The new CLI has no compile/run evidence yet. No source corpus dump, crosswalk closure, G6 runtime asset acceptance, or G7 renderer acceptance is claimed.


## 2026-12-06 — optional Win32 services bound fail-closed (pending latest CI)

- Added seven original imports: `GetOpenFileNameA`, `GetSaveFileNameA`, `RegOpenKeyExA`, `RegQueryValueExA`, `RegCloseKey`, `ShellExecuteA`, and `CoUninitialize`.
- Common Dialog returns FALSE (cancel/no picker); no path is fabricated. The observed registry lookup is optional GameSpy Arcade discovery at `HKCU\\Software\\GameSpy\\GameSpy Arcade`; RegOpenKeyExA returns ERROR_FILE_NOT_FOUND and clears the output key, selecting the caller's existing failure branch. Query/close handlers fail closed.
- ShellExecuteA returns SE_ERR_FNF and never launches a process. CoUninitialize now balances the per-thread count maintained by CoInitialize.
- Added host ABI/registry tests for all seven imports, output-pointer clearing, exact stdcall cleanup, and COM init-count balancing. A scratch-buffer overrun discovered during review (six-argument ShellExecuteA versus a five-DWORD temporary) was fixed before validation.
- Static original-PE import coverage is expected to rise from 175/185 to 182/185 (98.38%). The remaining imports are RaiseException, RtlUnwind and SHGetFolderPathA. See `docs/STRONGHOLD_HD_OPTIONAL_WIN32_HLE_2026-12-06.md`.


## 2026-12-06 — Local real-source Gate-B recheck and independent GM1 bounds audit

- Re-ran the pinned MAP corpus probe binary against the freshly extracted owner-authorized MAP corpus: HD 179/179, DE 173/173, Stronghold 2001 63/63; total 415/415 process-level PASS, zero malformed outputs or nonzero exits.
- Independently aggregated the five required sections (1001, 1002, 1003, 1036, 1037) across all 415 MAPs: 2,075/2,075 section decodes and 2,075/2,075 CRC PASS, zero failures. This is local private-source evidence, not CI Gate-B (the CI private-source mount remains unavailable).
- Added a separate Python structural cross-check of HD `tile_land8.gm1`: source SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`; header type 3 / 512 entries; 512 little-endian offsets independently read from byte 88; all 512 512-byte base-diamond ranges are in bounds; 368 unique offsets/payload blocks. This is a structure/bounds check only.
- Machine report: `stronghold_gate_b_gm1_recheck.json`, 2,423 bytes, SHA-256 `7de482ccacb568498d60d0a950fe8c0cdbfab2d2fc38707ed58015f9b0b2cd96`.
- G3 remains OPEN: no independent pixel-level MIT/reference oracle was executed. The previously decoded RGBA hash is recorded for traceability, but it is not misrepresented as an independent pixel comparison. The semantic section-1002 value-to-GM1 resource/entry crosswalk and runtime asset consumption remain unproven.
- No proprietary source or asset was committed. No production XEX or release package was changed.


## 2026-12-06 — Fast Track #4320 Xenia artifact inspected

- Downloaded and inspected Xenia Canary artifact `15974213730` from run `47618364615`. Artifact ZIP: 28,952 bytes, SHA-256 `6ad0f9e0df26e6aff926ee20e9f7ebe07d6678eab9a7bcc2e1f863ce9daf9944`.
- Captured viewport is 1280×720; samples at 7, 9 and 11 seconds each report nonblack viewport ratio 1.0. Visual diagnostic explicitly says `NONBLACK_FRAME_UNVERIFIED` and counts exactly two unique colors. The frame is the diagnostic HUD only: CORE DATA 0/5, MLB/TEX missing, image not found, fallback Russian glyphs, catalog/mission unavailable.
- Xenia job concluded SUCCESS as a process/render-surface smoke only. It does **not** prove original game rendering, asset loading, menu, map, or gameplay. Diagnostic-only release boundary unchanged.
- Subsequent Fast Track run `47618572662` (#4331, HEAD `6fc9c3997fca2ac1422587becb91f51616d428c9`) was cancelled before jobs/artifacts were exposed; it provides no new build evidence.


## 2026-12-06 — HLE import closure and PCRecomp recovery checkpoint

### Win32/HLE compatibility

- Added 34 explicit no-audio Miles imports, 11 explicit no-video Bink imports, seven optional Win32/OLE imports, and the final `SHGetFolderPathA` provider. The adapters never fabricate a sound driver, video handle/frame, registry value, file-picker selection, external process or successful storage mount.
- The seven optional-service adapters are host-tested. The first `RegQueryValueExA` test attempt failed because the test fixture supplied five arguments instead of the API's six; the stack fixture was corrected in `ac7ed3d584c2a3e51056a8f19e79b5dd6aacd0ed`, then the full Gate-A suite passed.
- `SHGetFolderPathA` supports the exact observed `CSIDL_PERSONAL | CSIDL_FLAG_CREATE` request and maps it to title-local `Game:\\userdata`. It verifies/creates the directory through the configured XDK callbacks, returns S_OK only after success, and returns HRESULT_FROM_WIN32 on an unavailable/read-only mount. The original code appends `\\Stronghold\\Saves\\` and `\\Stronghold\\Maps\\`. This is per-install storage following the mounted HDD/USB title root, not a profile-bound XContent container; physical-console write/read verification is still absent.
- Static import binding is now 183/185 (98.92%). Only `KERNEL32!RaiseException` and `KERNEL32!RtlUnwind` remain unbound. Startup-closure absolute IAT reference binding is 145/146 (99.32%); one RaiseException reference remains. These are binding counts, not full SEH semantics or runtime proof.

### PCRecomp / indirect dispatch recovery

- PCRecomp CFG recovery run `47618899041` passed against the exact pinned PE32 SHA. The catalog contains 7,557 function rows (4,168 starts, 3,389 aliases), 2,066,943 instructions and 96.41% code-byte coverage.
- The new BSS switch audit proves four runtime-initialized 32-entry function-pointer tables at `0x0071CC80`, `0x007EC140`, `0x0071CC00`, and `0x00641F80`. The dispatch index is masked with `0x1F` (0..31); all 128 target aliases resolve to CFG rows. The separate indexed-call byte audit passes for 7 tables / 16 sites. This closes those table bounds only; it does not resolve all indirect calls.
- Direct-call closure lift run `47618899056`: 1,394 functions have zero `RECOMP_TODO`, 17 remain unsupported, and 0 lift exceptions were reported. The generated research object compiled as x86-64 ELF. This is coverage/host compilation only, not differential proof or Xenon production code.
- Startup slice run `47618899057`: PE entrypoint, security-cookie helper, CRT startup and WinMain (four functions) generated with zero TODO and host object compile PASS. It is not executed and remains excluded from the production XEX.
- The separate leaf differential remains PASS for 2,007 cases. No complete guest-memory ABI integration, full game loop or Xenon dispatch is claimed.

### Latest validated diagnostic build

- Fast Track `47619383242` on commit `b98f014c701fae0fbe50bf44a47e29b7a3deb7d1` completed SUCCESS: host test suite, `-fanalyzer`, R101, XSDK build and XEX2 retail check passed.
- `StrongholdHD.xex`: 815,104 bytes; SHA-256 `87c61b524212d0fccc0c354029157e57c01b18304929ecb2838857cf2223be08`; Title ID `0x53545250`; 2 libraries / 3 sections.
- Xenia Canary ran the exact XEX for 15 seconds at 1280×720. The viewport was non-black but contained exactly 2 colors: `NONBLACK_FRAME_UNVERIFIED`, diagnostic HUD only. This is not original game rendering or gameplay.
- Gate-B and G3 CI jobs were skipped. Release lock remains 1/11 gates closed, G1–G9 incomplete, `release_authorized=false`; v1.0/JTAG release remains blocked. No physical Xbox 360 test has passed.


## 2026-12-06 — Independent local GM1 table/pixel cross-check (G3 remains open)

- Ran a separately written Python parser against the freshly extracted owner-source HD `gm/tile_land8.gm1` (366,384 bytes; SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`). It independently read the 512-entry offset/size tables, bounded each 512-byte diamond payload, decoded all 30×16 RGB555 pixels per record, and consumed exactly 512 source bytes per diamond.
- Result: 512/512 records decoded; 245,760 pixels; 983,040 RGBA bytes; output SHA-256 `2aee8c5cbea3c6efaa18f790089fb24d6b898eaba28fd71e6b30453428707aee`, matching the previously recorded RGBA output hash. Private report `stronghold_gm1_independent_python_check.json`, SHA-256 `aa2174dbe4aff94076c40932d7cc9027781598d5bab8171f948c14c2570f9b6b`.
- Audit discrepancy surfaced: this independent parse found 512 unique table offsets, whereas an earlier checkpoint recorded 368 unique offsets. Do not silently reconcile; the older offset-count statement is now marked for re-audit against the exact table bytes and definition of “unique”. The pixel-output hash match is useful corroboration but is not an independent MIT reference comparison.
- G3 remains OPEN: the pinned MIT reference exporter has not been run locally (no dotnet/mono runtime installed in this environment), and CI's private-source G3 job was skipped because `STRONGHOLD_PRIVATE_ASSETS_READY` was not enabled. The successful Fast Track run 47619383242 still has G3 and Gate-B CI skipped. No gate closure or playable-build claim.


## 2026-12-06 — GM1 unique-offset audit correction

- Recounted the exact 512-entry offset table and each corresponding first 512-byte diamond payload from the pinned HD `tile_land8.gm1`: **512 unique offsets and 512 unique 512-byte payloads**. The earlier checkpoint's “368 unique offsets/blocks” statement was erroneous and is superseded. No duplicate base-diamond records were observed in this file.
- This correction does not change the 512/512 decode result or close G3; the independent MIT oracle comparison remains unexecuted.


## 2026-12-06 — Section-1002/GM1 crosswalk and BSS CFG roots

- Local owner archives re-verified: HD 132,672,590 bytes / SHA-256 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82; Stronghold 2001 91,185,404 / 8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95; DE 166,014,178 / 1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3.
- CI host probe run 47618533466 (artifact 15974029455; binary SHA-256 cd681f958dfe26be555942c0fc00e62e4daf38d10f775c0e964d9bd6f9e841be) exported section 1002 for 415/415 owner MAPs: HD 179, 2001 63, DE 173. All 415 CRC checks passed. Each payload is 80,400 uint16 values / 160,800 bytes; 66,732,000 bytes total.
- Crosswalk resolves all 999 distinct nonzero global IDs (range 1..6421) to six executable-derived GM1 registry ranges; zero unmapped. All 28,217,613 nonzero cells map to actual HD and 2001 GM1 entries; 5,344,387 zero cells map to tile_land8 record 0. Six corresponding GM1 files are byte-identical across HD/2001 and all referenced entry headers/payload bounds pass. This is structural crosswalk validation, not a full map render.
- Local reports: crosswalk JSON SHA-256 d50290a3298547d96a71082ee4fb7c45649c85f4f92c103a87e146029e854825; CSV SHA-256 18f198c311a90e23499a8788a8d3cd3018d4022a372cf1633148467a0eee32da; corpus JSON SHA-256 880442ecdd94fb0a2ab12d2bd39e2394c382d79bb4c71a55b7c05a8345c28433. Reports remain local; no owner assets/raw dumps were committed.
- PCRecomp CFG run 47618899041 (artifact 15974178332, SHA-256 cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894) passed: four 128-byte BSS arrays, exactly 32 DWORD entries each; dispatch index CL&0x1F (0..31); 128/128 target aliases are CFG block roots. The apparent index-64 mismatch was a register-tracking error: the branch tests BL, the index is separately masked CL. BSS switch-table subgate closed; G1 remains partial due 509 register-indirect CALLs, 10 unresolved indexed-jump bases and 3.59% .text coverage gap.
- Embedded MAP preview decoder and CLI were added in main commit d02c7247, with bounded PKWARE-DCL decode and CRC validation. The new path still needs a fresh host CI build and positive test against real owner MAP previews.
- Next: decode/CRC-check embedded previews, trace the retail section-1002 consumer, build an offline renderer from verified GM1 records, compare it with original previews, then integrate only proven layers into the persistent GM1 scene/Xenos renderer. No original-game runtime or physical Xbox 360 gameplay is claimed.


## 2026-12-06 — Independent recheck of runtime BSS switch-table closure

- Downloaded the exact PCRecomp artifact from workflow run `47618899041` (run #25, source commit `946499c473bf10aaf89950b19899dcc256c19fbc`). ZIP: 26,267,713 bytes; SHA-256 `cb60e12a983991956b56dbc4b7eda7481d0ba5c0da8e9fdfc9ada1034dd17894`.
- Independently inspected `bss-switch-table-audit.json` and `bss-switch-alias-seeds.json`: four BSS tables, 32 entries each, 128 unique initialized targets; every target is an exact decoded .text instruction boundary; CFG alias-root check reports 128 targets, zero missing rows, zero wrong entry kinds and zero missing entry blocks.
- Dispatch domain is proven by `AND CL, 0x1F` (0..31). The earlier apparent index-64/32-entry mismatch was caused by conflating the separate BL high-bit test with the CL dispatch index.
- Updated `STATE.json` to close only `G1-RUNTIME-BSS-SWITCH-TABLES`. G1 overall remains PARTIAL: 509 register-indirect CALL targets, 10 unresolved indexed-jump-table bases and 3.59% .text coverage gap remain. No production dispatch registration or runtime claim is made.
