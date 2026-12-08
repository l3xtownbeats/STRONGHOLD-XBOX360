#!/usr/bin/env python3
"""Validate exact CRT indirect roots: FLS fallback and .CRT$XIA initializer entries."""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "tools/recon/stronghold_hd_crt_seed_functions.json"
EH3_MANIFEST = ROOT / "tools/recon/stronghold_hd_eh3_seed_functions.json"
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_SIZE = 2_787_616
FLS_VA = "0x0053EE75"
FLS_BYTES = "ff15f0205500c20400"
INIT_TABLE_VA = "0x0055272C"
INIT_VAS = [
    "0x00534337",
    "0x0053BFCA",
    "0x0053ED06",
    "0x0054042A",
    "0x00548F12",
    "0x00547BAD",
]
INIT_SPECS = {
    "0x00534337": (47, 20, "566a046a20"),
    "0x0053BFCA": (20, 5, "83252032640100"),
    "0x0053ED06": (30, 8, "833d3832640100"),
    "0x0054042A": (177, 69, "a100326401"),
    "0x00548F12": (13, 4, "e89bffffff"),
    "0x00547BAD": (14, 4, "68707b5400"),
}


def main() -> None:
    data = json.loads(MANIFEST.read_text(encoding="utf-8"))
    assert data.get("schema") == 1
    assert data.get("input", {}).get("executable_sha256") == EXPECTED_SHA256
    assert data.get("input", {}).get("executable_bytes") == EXPECTED_SIZE

    seeds = data.get("seeds", [])
    assert len(seeds) == 1 + len(INIT_VAS), (
        f"expected FLS fallback plus six CRT init roots, got {len(seeds)}"
    )
    by_kind = {row.get("kind"): row for row in seeds if row.get("kind") == "CRT_FLSALLOC_TLS_FALLBACK_THUNK"}
    assert len(by_kind) == 1
    fls = by_kind["CRT_FLSALLOC_TLS_FALLBACK_THUNK"]
    assert fls.get("va") == FLS_VA
    assert fls.get("entry_kind") == "start"
    assert fls.get("size_bytes") == 9
    assert fls.get("bytes") == FLS_BYTES
    assert [(i.get("va"), i.get("bytes"), i.get("mnemonic")) for i in fls.get("instructions", [])] == [
        ("0x0053EE75", "ff15f0205500", "call"),
        ("0x0053EE7B", "c20400", "ret"),
    ]

    table = data.get("crt_init_table", {})
    assert table.get("va") == INIT_TABLE_VA
    assert table.get("entries") == ["0x00000000", *INIT_VAS]
    init_rows = [row for row in seeds if row.get("kind") == "CRT_INIT_ARRAY_FUNCTION"]
    assert [row.get("va") for row in init_rows] == INIT_VAS
    for row in init_rows:
        size, count, prefix = INIT_SPECS[row["va"]]
        assert row.get("entry_kind") == "start"
        assert row.get("size_bytes") == size
        assert row.get("instruction_count") == count
        assert row.get("prefix_bytes") == prefix
        assert "0x00538134" in row.get("evidence", "")

    eh3 = json.loads(EH3_MANIFEST.read_text(encoding="utf-8"))
    assert all(row.get("va") != FLS_VA for row in eh3.get("seeds", [])), (
        "CRT fallback seed must remain separate from the EH3-only manifest"
    )
    assert all(row.get("va") not in INIT_VAS for row in eh3.get("seeds", [])), (
        "CRT initializer roots must remain separate from the EH3-only manifest"
    )
    assert "0x01641A30" in data.get("policy", "")
    assert "0x0053F282" in data.get("policy", "")
    assert "0x005520F0" in data.get("policy", "")
    assert "0x0055272C" in data.get("policy", "")
    assert "0x00538134" in data.get("policy", "")
    print("CRT_SEED_MANIFEST_PASS fls=0x0053EE75 crt_init_roots=6 table=0x0055272C")


if __name__ == "__main__":
    main()
