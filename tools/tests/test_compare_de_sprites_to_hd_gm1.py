#!/usr/bin/env python3
from pathlib import Path
import importlib.util
import numpy as np
SCRIPT=Path(__file__).resolve().parents[1]/"research"/"compare_de_sprites_to_hd_gm1.py"
spec=importlib.util.spec_from_file_location("de_hd_gm1_probe",SCRIPT)
module=importlib.util.module_from_spec(spec);assert spec and spec.loader;spec.loader.exec_module(module)
de=np.zeros((64,64,4),dtype=np.uint8);de[16:48,16:48]=[30,150,70,255]
hd=np.zeros((32,32,4),dtype=np.uint8);hd[8:24,8:24]=[25,145,65,255]
r=module.compare_pair(de,hd)
assert r["iou"]==1.0 and r["scale"]==0.5 and r["common_opaque_pixels"]==256,r
empty=np.zeros((64,64,4),dtype=np.uint8);r2=module.compare_pair(empty,hd)
assert r2["iou"]==0.0,r2
assert module.BANKS["tile_land8"] == 512
print("PASS: bounded DE-to-HD silhouette fit, empty-alpha fail-closed and selected-group registry")

# Regression: the C tile exporter uses "record", while the GM1 metadata
# exporter uses "index". Both schemas must remain explicit and fail closed.
import tempfile
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/"c-manifest.csv"
    manifest="record,width,height,rgba_bytes\n"+"".join(
        f"{i},30,17,2040\n" for i in range(512))
    p.write_text(manifest,encoding="utf-8")
    rows=module.rows(p)
    normalized=module.normalize_tile_land8_manifest(rows)
    assert len(normalized)==512
    assert [normalized[0]["file"],normalized[-1]["file"]]==[
        "c_group_0000.rgba","c_group_0511.rgba"]
    assert [normalized[0]["status"],normalized[-1]["status"]]==["PASS","PASS"]
    assert [normalized[0]["record"],normalized[-1]["record"]]==["0","511"]
    try:
        module.normalize_tile_land8_manifest([{"record":"1","width":"30","height":"17","rgba_bytes":"2040"}])
    except ValueError as exc:
        assert "record order mismatch" in str(exc)
    else:
        raise AssertionError("out-of-order C manifest must fail closed")
print("PASS: tile_land8 C-manifest contiguous record order and output filename mapping")


def test_decoded_manifest_canvas_dimensions() -> None:
    assert module.decoded_dimensions({"width": "28", "height": "14"}) == (28, 14)
    assert module.decoded_dimensions({
        "width": "28", "height": "14", "decoded_width": "28", "decoded_height": "16"
    }) == (28, 16)
    try:
        module.decoded_dimensions({
            "width": "28", "height": "14", "decoded_width": "0", "decoded_height": "16"
        })
    except ValueError as exc:
        assert "out of bounds" in str(exc)
    else:
        raise AssertionError("invalid decoded canvas dimensions must fail closed")


def test_tile_goods_multipart_record_layout() -> None:
    manifest = [
        {"index": str(i), "part": str(i % 4), "parts": "4"}
        for i in range(1032)
    ]
    summary = module.validate_tile_goods_multipart(manifest)
    assert summary["group_count"] == 258
    assert summary["records_per_group"] == 4
    assert summary["de_sprite_group_association"] == "CANDIDATE_ORDER_ONLY_NOT_PROVEN"
    manifest[1]["part"] = "2"
    try:
        module.validate_tile_goods_multipart(manifest)
    except ValueError as exc:
        assert "multipart metadata mismatch" in str(exc)
    else:
        raise AssertionError("invalid multipart ordering must fail closed")


test_decoded_manifest_canvas_dimensions()
test_tile_goods_multipart_record_layout()
print("PASS: decoded tile canvas bounds and four-part GM1 group contract")
