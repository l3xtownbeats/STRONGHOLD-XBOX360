#!/usr/bin/env python3
"""Fail-closed integrity and classification checks for the EH3 seed manifest."""
from __future__ import annotations
import hashlib, json, re, sys
from pathlib import Path

path = Path("tools/recon/stronghold_hd_eh3_seed_functions.json")
m = json.loads(path.read_text(encoding="utf-8"))
expected_pe = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
if m.get("input", {}).get("executable_sha256") != expected_pe:
    raise SystemExit("EH3_SEED_TEST_FAIL: wrong source PE SHA-256")
for key in ("handler_stub_audit_artifact_sha256", "handler_stub_audit_report_sha256"):
    if not re.fullmatch(r"[0-9a-f]{64}", str(m.get("input", {}).get(key, ""))):
        raise SystemExit(f"EH3_SEED_TEST_FAIL: missing pinned hash {key}")
rows = m.get("seeds")
if not isinstance(rows, list):
    raise SystemExit("EH3_SEED_TEST_FAIL: seeds must be a list")
addresses = [row.get("va") for row in rows]
if len(addresses) != len(set(addresses)):
    raise SystemExit("EH3_SEED_TEST_FAIL: duplicate VAs")
alias_kinds = {"EH3_FRAME_HANDLER_STUB", "EH3_UNWIND_ACTION_FUNCLET", "EH3_CATCH_HANDLER"}
start_kinds = {"VC8_EH3_COMMON_FRAME_HANDLER", "EH3_FUNCLET_TAIL_JUMP_TARGET"}
aliases = [row for row in rows if row.get("kind") in alias_kinds]
starts = [row for row in rows if row.get("kind") in start_kinds]
unknown = [row for row in rows if row.get("kind") not in alias_kinds | start_kinds]
if len(aliases) != 105 or len(starts) != 4 or unknown:
    raise SystemExit(
        f"EH3_SEED_TEST_FAIL: expected 105 aliases + 4 starts; "
        f"got {len(aliases)} + {len(starts)}, unknown={unknown[:2]}"
    )
counts = {
    "common_handler": sum(x["kind"] == "VC8_EH3_COMMON_FRAME_HANDLER" for x in rows),
    "unwind_actions": sum(x["kind"] == "EH3_UNWIND_ACTION_FUNCLET" for x in rows),
    "catch_handlers": sum(x["kind"] == "EH3_CATCH_HANDLER" for x in rows),
    "tail_jump_targets": sum(x["kind"] == "EH3_FUNCLET_TAIL_JUMP_TARGET" for x in rows),
    "frame_handler_stubs": sum(x["kind"] == "EH3_FRAME_HANDLER_STUB" for x in rows),
    "total": len(rows),
}
if counts != m.get("counts"):
    raise SystemExit(f"EH3_SEED_TEST_FAIL: count mismatch computed={counts} manifest={m.get('counts')}")
if counts != {"common_handler":1,"unwind_actions":60,"catch_handlers":5,
              "tail_jump_targets":3,"frame_handler_stubs":40,"total":109}:
    raise SystemExit(f"EH3_SEED_TEST_FAIL: unexpected audited census {counts}")
print(json.dumps({"status":"PASS","counts":counts,"aliases":len(aliases),"function_starts":len(starts)},sort_keys=True))
