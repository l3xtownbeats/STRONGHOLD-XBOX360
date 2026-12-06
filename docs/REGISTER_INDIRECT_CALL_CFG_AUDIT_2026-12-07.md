# Stronghold HD — register-indirect CALL provenance audit (2026-12-07)

## Input identity

- Original `Stronghold.exe`: PE32/i386, 2,787,616 bytes.
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Inputs: exact-source PCRecomp CFG catalog, source manifest and PE32 import/HLE coverage table. The analysis rejects mismatched executable identities.

## Conservative data-flow method

A metadata-only analyzer was prototyped and checked locally against the exact recovered catalog. It enumerates register-indirect CALL sites, chooses a bounded owner function, computes register reaching-definitions over CFG basic blocks, and follows only full-width `MOV reg,reg` copies. An unresolved indirect JMP disables cross-block propagation for that function; a same-block producer remains eligible. A DLL import is classified only when all reachable paths resolve to the same exact IAT slot through an unconditional `MOV reg,dword ptr [IAT]`. Object, vtable, indexed-table and mutable-global producers are not guessed or registered in runtime dispatch.

## Local audit result

| Classification | Count |
|---|---:|
| Register-indirect CALL sites | 509 |
| Exact IAT identities | 207 sites / 28 symbols |
| Single non-IAT candidates | 238 |
| Conflicting path definitions | 5 |
| Unknown or partial paths | 59 |
| Sites without an owner function | 0 |

Host tests: **12/12 PASS**. Python bytecode compilation: PASS.

Audit artifacts are packaged locally as `StrongholdHD_RegisterIndirect_CFG_Audit_2026-12-07.zip` (SHA-256 `c4c2c147eb25a0697249358044f566b38cc7044d2685f691bc142df88db8b27c`). The bundle contains only analyzer source, host tests, metadata report and README; it excludes the original executable, RAR source volumes and all game payloads.

## Acceptance boundary

This is local research evidence; it has **not yet run in GitHub CI on the current main head**, does not prove semantic ABI equivalence or actual DLL behavior, and does not register targets in the production dispatcher. The 238 non-IAT candidates, 5 conflicts and 59 partial paths remain open. Consequently G1 stays partial; G2 remains blocked by gate order. Do not treat these counts as closure of G1 or proof of a playable port.

## Next G1 work

1. Promote the analyzer and tests into the repository's PCRecomp CFG workflow and require exact-head CI before accepting results.
2. Inspect the 5 conflicting paths and 59 partial paths from their concrete definitions/CFG.
3. Continue table/vtable/callback attribution and reconcile the remaining .text coverage gap.
4. Re-run the exact 185-import audit and differential semantics checks before any target registration.
