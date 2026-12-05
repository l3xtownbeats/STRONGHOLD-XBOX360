# PORTLOG — append-only

## [S0001] 2026-12-05 — W01 CI / XEX2 / Xenia
- **Status:** OPEN; W01 is BLOCKED on GitHub Actions scheduling. No GREEN claim.
- **Branch:** integration/gamepad-native-v6.
- **HEAD evaluated:** f90df7c357a1d40c4cf729325267139fadfed2a3.
- **Completed:** recovered the existing audit state; confirmed asset-stage PASS on this HEAD; fixed one compiler warning on the preceding atlas commit; traced and corrected two policy-test source-order defects on prior HEADs.
- **Not completed:** current-head GATE-A PASS, StrongholdHD.xex artifact, Xenia Canary execution of that artifact.
- **Blocking record:** b0001 in BLOCKED.md.
- **Open verification:** v0001-v0005 in TODO-VERIF.md.
- **Session report:** SESSIONS/S0001_W01.md.
- **Evidence excerpts:** LOGS/W01_CI_47553475802_47554540235.txt.
- **Next action:** resume W01 against the newest branch HEAD after the queued Fast Track starts; require artifact digest and Xenia report to refer to that same HEAD.


## [S0001] W01 addendum — 2026-12-05 — locale policy fix
- **Finding:** GATE-A on f90df7c357a1d40c4cf729325267139fadfed2a3 passed all compiled host/runtime/PE32/RU checks and then failed a final policy assertion requiring "Russian (Russia)".
- **Correction:** commit accb44d2d18e5b38ee0597cafdb4879f270b8786 aligns the policy with the native LOCALE_SNATIVELANGNAME CP1251 fixture. The HLE runtime itself was not changed.
- **Verification:** asset-stage run 47555094635 PASS on accb44d2d18e5b38ee0597cafdb4879f270b8786. Fast Track 47555094556 was pending with no jobs at report time.
- **W01:** remains OPEN until GATE-A emits the real XEX2 artifact and Xenia executes that exact artifact.


## [S0001] W02 addendum — 2026-12-05 — SEH import xrefs
- Added tools/tests/stronghold_hd_import_xref.py and seven synthetic tests. The scanner verifies the exact locked EXE SHA before parsing GNU objdump import/disassembly output.
- Verified RaiseException IAT VA 0x0055211C with CALL sites 0x00537031 and 0x0054CB5A.
- Verified RtlUnwind IAT VA 0x00552114 through thunk 0x0054E296, called from 0x005371F5, 0x00541046 and 0x00549C5B.
- Recorded 127 FS:[0] reference instructions; this is not a count of runtime frames.
- Current-head asset-stage run 47557289539 PASS and its log executes python3 tools/tests/test_stronghold_hd_import_xref.py.
- No SEH handlers were stubbed. W02 import implementation remains OPEN/BLOCKED on W03; next critical package is guest TIB/SEH.
- W01 remains OPEN: Fast Track run 47557289552 is pending, no current-head XEX2 artifact or Xenia run verified.
