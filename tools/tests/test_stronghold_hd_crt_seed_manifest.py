#!/usr/bin/env python3
"""Validate the exact CRT FlsAlloc-to-TlsAlloc fallback thunk seed."""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "tools/recon/stronghold_hd_crt_seed_functions.json"
EH3_MANIFEST = ROOT / "tools/recon/stronghold_hd_eh3_seed_functions.json"
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_SIZE = 2_787_616
EXPECTED_VA = "0x0053EE75"
EXPECTED_BYTES = "ff15f0205500c20400"


def main() -> None:
    data = json.loads(MANIFEST.read_text(encoding="utf-8"))
    assert data.get("schema") == 1
    assert data.get("input", {}).get("executable_sha256") == EXPECTED_SHA256
    assert data.get("input", {}).get("executable_bytes") == EXPECTED_SIZE
    seeds = data.get("seeds", [])
    assert len(seeds) == 1, f"expected one CRT fallback seed, got {len(seeds)}"
    seed = seeds[0]
    assert seed.get("va") == EXPECTED_VA
    assert seed.get("kind") == "CRT_FLSALLOC_TLS_FALLBACK_THUNK"
    assert seed.get("entry_kind") == "start"
    assert seed.get("size_bytes") == 9
    assert seed.get("bytes") == EXPECTED_BYTES
    instructions = seed.get("instructions", [])
    assert [(i.get("va"), i.get("bytes"), i.get("mnemonic")) for i in instructions] == [
        ("0x0053EE75", "ff15f0205500", "call"),
        ("0x0053EE7B", "c20400", "ret"),
    ]
    eh3 = json.loads(EH3_MANIFEST.read_text(encoding="utf-8"))
    assert all(row.get("va") != EXPECTED_VA for row in eh3.get("seeds", [])), (
        "CRT fallback seed must remain separate from the EH3-only manifest"
    )
    assert "0x01641A30" in data.get("policy", "")
    assert "0x0053F282" in data.get("policy", "")
    assert "0x005520F0" in data.get("policy", "")
    print("CRT_FLSALLOC_SEED_MANIFEST_PASS va=0x0053EE75 size=9 bytes=FF15F0205500C20400")


if __name__ == "__main__":
    main()
