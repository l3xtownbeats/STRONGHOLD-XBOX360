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
print("PASS: bounded DE-to-HD silhouette fit and empty-alpha fail-closed")

# Regression: the C tile exporter uses "record", while the GM1 metadata
# exporter uses "index". Both schemas must remain explicit and fail closed.
import csv, tempfile
from pathlib import Path
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/"c-manifest.csv"
    p.write_text("record,width,height,rgba_bytes\\n0,30,17,2040\\n511,30,17,2040\\n",encoding="utf-8")
    rows=module.rows(p)
    assert [int(r["record"]) for r in rows]==[0,511]
    assert [f"c_group_{int(r['record']):04d}.rgba" for r in rows]==["c_group_0000.rgba","c_group_0511.rgba"]
    assert all("index" not in r for r in rows)
print("PASS: tile_land8 C-manifest record column and output filename mapping")
