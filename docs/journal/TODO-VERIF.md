# TODO-VERIF — OPEN / VERIFIED / REFUTED

## v0001 — OPEN — GATE-A on exact HEAD
- **Target:** integration/gamepad-native-v6, evaluated at f90df7c357a1d40c4cf729325267139fadfed2a3.
- **Method:** current Fast Track must complete GATE-A; verify host/static analysis and XEX2 build on the same SHA.
- **Current evidence:** run 47554655108 is PENDING with no jobs started. Older run 47553475802 belongs to a previous HEAD and failed its policy test.
- **Pass condition:** GATE-A SUCCESS on the exact final HEAD.

## v0002 — OPEN — Stronghold XEX2 artifact
- **Method:** list artifacts from the successful GATE-A run; download the artifact; confirm StrongholdHD.xex exists, is non-empty, is XEX2, and record byte count + SHA-256.
- **Pass condition:** same exact HEAD as v0001.

## v0003 — OPEN — Xenia Canary execution
- **Method:** confirm Xenia Canary downloads the exact v0002 artifact and uploads a runtime report with guest execution/log evidence.
- **Pass condition:** Xenia job SUCCESS on the same commit and exact XEX SHA. Download success alone is not a pass.

## v0004 — OPEN — release tags s1..s12
- **Method:** enumerate remote tag refs and compare names/targets against W01-W12 acceptance records.
- **Current evidence:** tag-list endpoint was not exposed by the connected GitHub tools in this session. No tag existence or target is inferred.
- **Pass condition:** authoritative tag/ref list reconciled.

## v0005 — OPEN — CI correction chain
- **Method:** verify the current-head Fast Track actually executes both the corrected uint16_t atlas source and policy-test initialization order.
- **Current evidence:** asset-stage run 47554655113 SUCCESS on HEAD f90df7c357a1d40c4cf729325267139fadfed2a3; Fast Track remains PENDING.
- **Pass condition:** GATE-A passes on exact current HEAD.


## v0006 — OPEN — Russian LOCALE_SNATIVELANGNAME policy alignment
- **Target:** tools/tests/test_workflow_policy.py and xbox360/tests/test_win32_hle_locale.c.
- **Finding:** The test queries LCID 0x0419 / LCType 0x0004 and compares the CP1251 fixture russian_native_language[]; the previous policy expected "Russian (Russia)".
- **Fix:** Commit accb44d2d18e5b38ee0597cafdb4879f270b8786 now checks for LOCALE_SNATIVELANGNAME and russian_native_language[].
- **Pass condition:** full Fast Track policy test and GATE-A succeed on the same exact HEAD. Asset-stage PASS alone does not close this item.
