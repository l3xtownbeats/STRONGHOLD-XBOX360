#!/usr/bin/env python3
"""Validate exact CRT roots, lock cleanup funclet, and shared-frame SEH epilog aliases."""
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
CLEANUP_VAS = ["0x00542897"]
CLEANUP_BYTES = "6a0be82bceffff59c3"
EPILOG_ALIAS_VAS = ["0x00542891", "0x00544DA1"]
EPILOG_ALIAS_SPECS = {
    "0x00542891": (
        6, 2, "e833cbffffc3",
        [
            ("0x00542891", "e833cbffff", "call", "0x53f3c9"),
            ("0x00542896", "c3", "ret", ""),
        ],
    ),
    "0x00544DA1": (
        16, 4, "c745fcfeffffff8b45e0e819a6ffffc3",
        [
            ("0x00544DA1", "c745fcfeffffff", "mov", "DWORD PTR [ebp-0x4],0xfffffffe"),
            ("0x00544DA8", "8b45e0", "mov", "eax,DWORD PTR [ebp-0x20]"),
            ("0x00544DAB", "e819a6ffff", "call", "0x53f3c9"),
            ("0x00544DB0", "c3", "ret", ""),
        ],
    ),
}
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
    assert len(seeds) == 1 + len(INIT_VAS) + len(CLEANUP_VAS) + len(EPILOG_ALIAS_VAS), (
        f"expected FLS fallback, six CRT init roots, one cleanup funclet, and two epilog aliases, got {len(seeds)}"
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
    cleanup_rows = [row for row in seeds if row.get("kind") == "CRT_CRITICAL_SECTION_CLEANUP_FUNCLET"]
    assert [row.get("va") for row in cleanup_rows] == CLEANUP_VAS
    cleanup = cleanup_rows[0]
    assert cleanup.get("entry_kind") == "start"
    assert cleanup.get("size_bytes") == 9
    assert cleanup.get("instruction_count") == 4
    assert cleanup.get("bytes") == CLEANUP_BYTES
    assert [
        (i.get("va"), i.get("bytes"), i.get("mnemonic"), i.get("operand"))
        for i in cleanup.get("instructions", [])
    ] == [
        ("0x00542897", "6a0b", "push", "0xb"),
        ("0x00542899", "e82bceffff", "call", "0x53f6c9"),
        ("0x0054289e", "59", "pop", "ecx"),
        ("0x0054289f", "c3", "ret", ""),
    ]
    assert "0x00542897" not in [row.get("va") for row in eh3.get("seeds", [])]

    epilog_rows = [row for row in seeds if row.get("kind") == "CRT_SEH_EPILOG_ALIAS"]
    assert [row.get("va") for row in epilog_rows] == EPILOG_ALIAS_VAS
    for epilog in epilog_rows:
        va = epilog["va"]
        size, count, byte_string, expected_instructions = EPILOG_ALIAS_SPECS[va]
        assert epilog.get("entry_kind") == "alias"
        assert epilog.get("size_bytes") == size
        assert epilog.get("instruction_count") == count
        assert epilog.get("bytes") == byte_string
        assert [
            (i.get("va"), i.get("bytes"), i.get("mnemonic"), i.get("operand"))
            for i in epilog.get("instructions", [])
        ] == expected_instructions
    assert all(
        va not in [row.get("va") for row in eh3.get("seeds", [])]
        for va in EPILOG_ALIAS_VAS
    )
    assert "0x01641A30" in data.get("policy", "")
    assert "0x0053F282" in data.get("policy", "")
    assert "0x005520F0" in data.get("policy", "")
    assert "0x0055272C" in data.get("policy", "")
    assert "0x00538134" in data.get("policy", "")
    assert all(va in data.get("policy", "") for va in EPILOG_ALIAS_VAS)
    print("CRT_SEED_MANIFEST_PASS fls=0x0053EE75 crt_init_roots=6 cleanup_funclets=1 epilog_aliases=2 table=0x0055272C")


if __name__ == "__main__":
    main()
