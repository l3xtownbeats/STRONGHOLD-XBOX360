#!/usr/bin/env python3
from __future__ import annotations
import csv, hashlib, json, subprocess, sys, tempfile, zlib
from pathlib import Path

SCRIPT = Path("tools/bake/gm1_tgx_reference_to_shbe.py").resolve()


def run(command):
    return subprocess.run(command, capture_output=True, text=True, check=False)


def pixel(path: Path, x: int, y: int):
    raw = path.read_bytes()
    assert raw[:4] == b"SHBE"
    width = int.from_bytes(raw[16:20], "big")
    height = int.from_bytes(raw[20:24], "big")
    assert 0 <= x < width and 0 <= y < height
    assert len(raw) == 24 + width * height * 4
    assert int.from_bytes(raw[12:16], "big") == (zlib.crc32(raw[16:]) & 0xFFFFFFFF)
    start = 24 + (y * width + x) * 4
    return raw[start:start+4]


with tempfile.TemporaryDirectory() as td:
    root = Path(td)
    private = root / "private"
    private.mkdir()
    gm1_rel, tgx_rel = "data/gm/tile_land8.gm1", "data/gfx/logo1.tgx"
    gm1_bytes, tgx_bytes = b"unit-test GM1 source", b"unit-test TGX source"
    (private / gm1_rel).parent.mkdir(parents=True)
    (private / tgx_rel).parent.mkdir(parents=True)
    (private / gm1_rel).write_bytes(gm1_bytes)
    (private / tgx_rel).write_bytes(tgx_bytes)
    gm1_sha, tgx_sha = hashlib.sha256(gm1_bytes).hexdigest(), hashlib.sha256(tgx_bytes).hexdigest()
    manifest_bytes = f"{gm1_sha}  {gm1_rel}\n{tgx_sha}  {tgx_rel}\n".encode()
    manifest = private / "SHA256SUMS.txt"
    manifest.write_bytes(manifest_bytes)
    manifest_sha = hashlib.sha256(manifest_bytes).hexdigest()

    # Unit-only ARGB1555 input: opaque red then opaque green.
    raw_pixels = (0xFC00).to_bytes(2, "little") + (0x83E0).to_bytes(2, "little")
    raw_sha = hashlib.sha256(raw_pixels).hexdigest()
    gm1_export = root / "gm1-export"
    gm1_export.mkdir()
    (gm1_export / "source.txt").write_text(
        "reference_repository=https://github.com/PodeCaradox/Gm1KonverterCrossPlatform\n"
        "reference_revision=8402c8ddd232739052ef1de059a031a7b59fdc90\n"
        "reference_license=MIT\n"
        f"source_sha256={gm1_sha}\nsource_bytes={len(gm1_bytes)}\n"
        "type_tile_records=512\nrendered_groups=1\n", encoding="utf-8")
    (gm1_export / "group_0000.argb1555").write_bytes(raw_pixels)
    with (gm1_export / "manifest.csv").open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["group","first_image","part_count","width","height","tile_offset_y","raw_argb1555_bytes","sha256"])
        writer.writerow([0,0,512,2,1,0,4,raw_sha])

    output = root / "deployment" / "data" / "bake"
    common = [sys.executable,str(SCRIPT),"--source-root",str(private),
        "--manifest",str(manifest),"--manifest-sha256",manifest_sha,
        "--reference-output",str(gm1_export),"--output-dir",str(output)]
    result = run(common + ["--kind","gm1","--source-asset",gm1_rel])
    assert result.returncode == 0, result.stdout + result.stderr
    atlas = output / "tile_land8-atlas.shbe"
    index=json.loads((output/"GM1_SHBE_BAKE_MANIFEST.json").read_text())
    assert index["source_records"] == 512
    placement = index["placements"][0]
    assert placement["page"] == 0
    assert pixel(atlas,placement["x"],placement["y"]) == bytes([255,0,0,255])
    assert pixel(atlas,placement["x"]+1,placement["y"]) == bytes([0,255,0,255])
    provenance=json.loads((output/"tile_land8-atlas.shbe.provenance.json").read_text())
    assert provenance["source_asset_sha256"] == gm1_sha

    # Force both horizontal and vertical atlas rollover: each 1500x600 group
    # fits alone, but the second group cannot fit on the first 2048x1022 page.
    rollover = root / "gm1-rollover"
    rollover.mkdir()
    large_raw = bytes([0xff, 0x7f]) * (1500 * 600)
    large_sha = hashlib.sha256(large_raw).hexdigest()
    (rollover / "source.txt").write_text(
        "reference_repository=https://github.com/PodeCaradox/Gm1KonverterCrossPlatform\n"
        "reference_revision=8402c8ddd232739052ef1de059a031a7b59fdc90\n"
        "reference_license=MIT\n"
        f"source_sha256={gm1_sha}\nsource_bytes={len(gm1_bytes)}\n"
        "type_tile_records=512\nrendered_groups=2\n", encoding="utf-8")
    (rollover / "group_0000.argb1555").write_bytes(large_raw)
    (rollover / "group_0001.argb1555").write_bytes(large_raw)
    with (rollover / "manifest.csv").open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["group","first_image","part_count","width","height","tile_offset_y","raw_argb1555_bytes","sha256"])
        writer.writerow([0,0,256,1500,600,0,len(large_raw),large_sha])
        writer.writerow([1,256,256,1500,600,0,len(large_raw),large_sha])
    rollover_output = root / "rollover-output"
    rollover_command = [sys.executable,str(SCRIPT),"--kind","gm1",
        "--source-root",str(private),"--manifest",str(manifest),
        "--manifest-sha256",manifest_sha,"--source-asset",gm1_rel,
        "--reference-output",str(rollover),"--output-dir",str(rollover_output)]
    result = run(rollover_command)
    assert result.returncode == 0, result.stdout + result.stderr
    rollover_index = json.loads((rollover_output/"GM1_SHBE_BAKE_MANIFEST.json").read_text())
    assert len(rollover_index["pages"]) == 2
    assert [p["page"] for p in rollover_index["placements"]] == [0, 1]
    assert (rollover_output/"tile_land8-atlas.shbe").is_file()
    assert (rollover_output/"tile_land8-atlas-001.shbe").is_file()

    tgx_export = root / "tgx-export"
    tgx_export.mkdir()
    (tgx_export/"source.txt").write_text(
        "reference_repository=https://github.com/PodeCaradox/Gm1KonverterCrossPlatform\n"
        "reference_revision=8402c8ddd232739052ef1de059a031a7b59fdc90\n"
        "reference_license=MIT\n"
        f"source_sha256={tgx_sha}\nsource_bytes={len(tgx_bytes)}\n"
        "width=2\nheight=1\n"
        f"raw_argb1555_sha256={raw_sha}\n", encoding="utf-8")
    (tgx_export/"image.argb1555").write_bytes(raw_pixels)
    result=run([sys.executable,str(SCRIPT),"--kind","tgx",
        "--source-root",str(private),"--manifest",str(manifest),
        "--manifest-sha256",manifest_sha,"--source-asset",tgx_rel,
        "--reference-output",str(tgx_export),"--output-dir",str(output),
        "--output-name","logo1.shbe","--target-width","2","--target-height","2"])
    assert result.returncode == 0, result.stdout + result.stderr
    assert pixel(output/"logo1.shbe",0,0) == bytes([255,0,0,255])
    assert pixel(output/"logo1.shbe",1,0) == bytes([0,255,0,255])
    baked_raw=(output/"logo1.shbe").read_bytes()
    assert int.from_bytes(baked_raw[16:20],"big") == 2
    assert int.from_bytes(baked_raw[20:24],"big") == 2
    tgx_provenance=json.loads((output/"logo1.shbe.provenance.json").read_text())
    assert tgx_provenance["source_dimensions"] == [2,1]
    assert tgx_provenance["processing"]["operation"] == "lanczos-downscale-letterbox"
    assert tgx_provenance["processing"]["upscale"] is False

    bad=common+["--kind","gm1","--source-asset",gm1_rel]
    bad[bad.index("--manifest-sha256")+1]="0"*64
    bad[bad.index("--output-dir")+1]=str(root/"bad-output")
    result=run(bad)
    assert result.returncode == 1 and "SHA256SUMS.txt digest mismatch" in result.stderr

    unsafe=[sys.executable,str(SCRIPT),"--kind","tgx","--source-root",str(private),
        "--manifest",str(manifest),"--manifest-sha256",manifest_sha,
        "--source-asset",tgx_rel,"--reference-output",str(tgx_export),
        "--output-dir",str(output),"--output-name","../escape.shbe"]
    result=run(unsafe)
    assert result.returncode == 1 and "plain .shbe filename" in result.stderr

print("PASS: verified GM1/TGX reference exports -> original-source SHBE")
