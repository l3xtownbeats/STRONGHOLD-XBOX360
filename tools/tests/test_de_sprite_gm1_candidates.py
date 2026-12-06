#!/usr/bin/env python3
"""Synthetic tests for DE Sprite/GM1 candidate classifications."""
from __future__ import annotations
import importlib.util
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_de_sprite_gm1_candidates.py"
spec = importlib.util.spec_from_file_location("de_sprite_gm1_candidates", SCRIPT)
module = importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(module)

def make(name: str, width: int = 64, height: int = 32) -> dict:
    return {"name": name, "rect": {"width": width, "height": height},
            "texture": {"name": "AllTileSprites"}}

def test_exact_group_is_candidate_not_proven() -> None:
    rows = [make(f"tile_land8 {n}") for n in range(1, 5)]
    result = module.summarize_group(rows, {"resource": "tile_land8.gm1", "first_id": 0, "last_id": 3})
    assert result["verdict"] == "INDEX_CANDIDATE_NOT_PROVEN"
    assert result["candidate_global_id_formula"] == "0 + (suffix - 1)"

def test_missing_and_extra_suffixes_reject_direct_crosswalk() -> None:
    rows = [make("tile_sea8 1"), make("tile_sea8 3"), make("tile_sea8 4")]
    result = module.summarize_group(rows, {"resource": "tile_sea8.gm1", "first_id": 100, "last_id": 102})
    assert result["verdict"] == "PARTIAL_OR_EXPANDED_NAMESPACE_NO_DIRECT_CROSSWALK"
    assert result["expected_suffixes_missing"] == 1
    assert result["suffixes_outside_expected_domain"] == 1
    assert not result["exact_count_and_suffix_match"]

def test_empty_group_has_no_overlap() -> None:
    result = module.summarize_group([], {"resource": "tile_cliffs.gm1", "first_id": 5717, "last_id": 5765})
    assert result["verdict"] == "NO_INDEX_OVERLAP"
    assert result["sprite_records"] == 0

test_exact_group_is_candidate_not_proven()
test_missing_and_extra_suffixes_reject_direct_crosswalk()
test_empty_group_has_no_overlap()
print("PASS: exact, partial/expanded, and empty Sprite index candidates classified fail-closed")
