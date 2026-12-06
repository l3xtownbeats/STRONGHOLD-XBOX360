#!/usr/bin/env python3
from pathlib import Path
import importlib.util

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "merge_gm1_component_probe.py"
spec = importlib.util.spec_from_file_location("merge_gm1_component_probe", SCRIPT)
module = importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(module)


def make_reports():
    crosswalk = {
        "runtime_promotion": False,
        "release_promotion": False,
        "sources": {"hd_gm1": {"tile_goods": {
            "record_count": 1032, "data_type": 3, "sha256": "abc123"
        }}},
        "results": {"tile_goods": {
            "status": "MULTIPART_COMPOSITION_NOT_YET_PIXEL_AUDITED",
            "record_count": 1032, "data_type": 3, "sprite_count": 1032
        }},
        "acceptance": "old wording",
    }
    geometry = {
        "runtime_promotion": False,
        "groups": {"tile_goods": {
            "count": 1032, "de_sprite_count": 1032, "hd_decoded_count": 1032,
            "hd_gm1_sha256": "abc123", "exact_dimension_matches": 0,
            "multipart_layout": {
                "group_count": 258, "records_per_group": 4,
                "metadata_validation": "PASS_CONTIGUOUS_PARTS_0_TO_3",
                "de_sprite_group_association": "CANDIDATE_ORDER_ONLY_NOT_PROVEN",
            },
            "alpha_iou": {
                "mean": 0.9474, "median": 0.9481, "p10": 0.9202,
                "p90": 0.9776, "minimum": 0.8184, "maximum": 0.994,
            },
            "colour": {
                "mean_mae_0_255": 37.75, "median_mae_0_255": 36.04,
                "mean_correlation": 0.60, "median_correlation": 0.65,
            },
            "per_record": [
                {"gm1_record": i, "de_suffix": i + 1} for i in range(1032)
            ],
        }}
    }
    return crosswalk, geometry


def test_success_merges_metrics_without_runtime_promotion():
    crosswalk, geometry = make_reports()
    merged = module.merge_reports(crosswalk, geometry)
    goods = merged["results"]["tile_goods"]
    assert goods["status"] == "PER_RECORD_BASE_PLUS_OVERLAY_PIXEL_AUDIT_COMPLETE_NOT_RUNTIME_ACCEPTED"
    assert goods["alpha_iou"]["mean"] == 0.9474
    assert goods["multipart_layout"]["group_count"] == 258
    assert goods["multipart_layout"]["de_sprite_group_association"] == "CANDIDATE_ORDER_ONLY_NOT_PROVEN"
    assert goods["runtime_global_id_mapping_accepted"] is False
    assert merged["runtime_promotion"] is False
    assert merged["release_promotion"] is False


def test_rejects_hash_mismatch():
    crosswalk, geometry = make_reports()
    geometry["groups"]["tile_goods"]["hd_gm1_sha256"] = "different"
    try:
        module.merge_reports(crosswalk, geometry)
    except ValueError as exc:
        assert "SHA-256 differs" in str(exc)
    else:
        raise AssertionError("different source files must fail closed")


def test_rejects_wrong_multipart_layout():
    crosswalk, geometry = make_reports()
    geometry["groups"]["tile_goods"]["multipart_layout"]["records_per_group"] = 3
    try:
        module.merge_reports(crosswalk, geometry)
    except ValueError as exc:
        assert "258 groups of four" in str(exc)
    else:
        raise AssertionError("wrong multipart layout must fail closed")


def test_rejects_incomplete_per_record_table():
    crosswalk, geometry = make_reports()
    geometry["groups"]["tile_goods"]["per_record"].pop()
    try:
        module.merge_reports(crosswalk, geometry)
    except ValueError as exc:
        assert "all 1,032 rows" in str(exc)
    else:
        raise AssertionError("incomplete pixel audit must fail closed")


test_success_merges_metrics_without_runtime_promotion()
test_rejects_hash_mismatch()
test_rejects_wrong_multipart_layout()
test_rejects_incomplete_per_record_table()
print("PASS: GM1 component report merge validation and non-promotion policy")
