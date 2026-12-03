#!/usr/bin/env python3
import csv, hashlib, json, struct, sys
from pathlib import Path
from PIL import Image, ImageChops

if len(sys.argv) != 4:
    raise SystemExit("usage: compare_gm1.py input.gm1 oracle-dir c-output-dir")
gm1_path, oracle_dir, c_dir = map(Path, sys.argv[1:])
gm1 = gm1_path.read_bytes()
source_sha = hashlib.sha256(gm1).hexdigest()
oracle_dir = Path(oracle_dir)
c_dir = Path(c_dir)
oracle_manifest = list(csv.DictReader((oracle_dir / "manifest.csv").open(newline="")))
c_manifest = list(csv.DictReader((c_dir / "c-manifest.csv").open(newline="")))
source_metadata = {}
for line in (oracle_dir / "source.txt").read_text(encoding="utf-8").splitlines():
    if "=" in line:
        key, value = line.split("=", 1)
        source_metadata[key] = value
if source_metadata.get("source_sha256") != source_sha:
    raise SystemExit("oracle source SHA-256 does not match the GM1 input")
if source_metadata.get("reference_revision") != "8402c8ddd232739052ef1de059a031a7b59fdc90":
    raise SystemExit("oracle revision is not the pinned MIT reference")
if source_metadata.get("reference_repository") != "https://github.com/PodeCaradox/Gm1KonverterCrossPlatform" or source_metadata.get("reference_license") != "MIT":
    raise SystemExit("unexpected GM1 oracle provenance or license")
if len(oracle_manifest) != 512 or len(c_manifest) != 512:
    raise SystemExit("expected 512 oracle groups and 512 C-rendered records")

matched = 0
pixels_compared = 0
mismatches = []
oracle_output_hashes = []
c_output_hashes = []
for i, (oracle_rec, c_rec) in enumerate(zip(oracle_manifest, c_manifest)):
    if int(oracle_rec["first_image"]) != i or int(oracle_rec["part_count"]) != 1:
        raise SystemExit(f"oracle groups are not a 1:1 partition at record {i}")
    if int(c_rec["record"]) != i:
        raise SystemExit(f"C record order mismatch at {i}")
    ow, oh = int(oracle_rec["width"]), int(oracle_rec["height"])
    cw, ch = int(c_rec["width"]), int(c_rec["height"])
    if (ow, oh) != (cw, ch):
        mismatches.append({"record": i, "dimension_mismatch": True,
                           "oracle": [ow, oh], "c": [cw, ch], "pixel_mismatches": None})
        continue
    oracle_raw = (oracle_dir / f"group_{i:04d}.argb1555").read_bytes()
    c_raw = (c_dir / f"c_group_{i:04d}.rgba").read_bytes()
    if len(oracle_raw) != ow * oh * 2 or len(c_raw) != cw * ch * 4:
        raise SystemExit(f"render byte-size mismatch at record {i}")
    oracle_hash = hashlib.sha256(oracle_raw).hexdigest()
    if oracle_rec.get("sha256") != oracle_hash:
        raise SystemExit(f"oracle render SHA-256 mismatch at group {i}")
    oracle_output_hashes.append(oracle_hash)
    c_output_hashes.append(hashlib.sha256(c_raw).hexdigest())
    local_diff = 0
    diff = Image.new("RGBA", (ow, oh))
    diff_pixels = []
    for pindex in range(ow * oh):
        p = struct.unpack_from("<H", oracle_raw, pindex * 2)[0]
        expected = (((p >> 10) & 31) << 3, ((p >> 5) & 31) << 3,
                    (p & 31) << 3, 255 if p & 0x8000 else 0)
        actual = tuple(c_raw[pindex * 4:pindex * 4 + 4])
        pixels_compared += 1
        if actual != expected:
            local_diff += 1
            diff_pixels.append((pindex % ow, pindex // ow))
    if local_diff == 0:
        matched += 1
    else:
        mismatches.append({"record": i, "pixel_mismatches": local_diff,
                           "oracle_width": ow, "oracle_height": oh})
        # Side-by-side deterministic visual diagnostic, only for the top ten records.
        if len([m for m in mismatches if "pixel_mismatches" in m]) <= 10:
            for pindex in range(ow * oh):
                p = struct.unpack_from("<H", oracle_raw, pindex * 2)[0]
                expected = (((p >> 10) & 31) << 3, ((p >> 5) & 31) << 3,
                            (p & 31) << 3, 255 if p & 0x8000 else 0)
                actual = tuple(c_raw[pindex * 4:pindex * 4 + 4])
                diff.putpixel((pindex % ow, pindex // ow),
                              (255, 0, 0, 255) if actual != expected else expected)
            diff.save(oracle_dir / f"diff_{i:04d}.png")

report = {
    "status": "FULL_SINGLE_PART_TILE_OBJECT_PIXEL_COMPARISON",
    "gm1_sha256": source_sha,
    "gm1_bytes": len(gm1),
    "reference_repository": source_metadata["reference_repository"],
    "reference_license": source_metadata["reference_license"],
    "oracle_source_manifest_sha256": hashlib.sha256((oracle_dir / "source.txt").read_bytes()).hexdigest(),
    "oracle_output_sha256": oracle_output_hashes,
    "c_output_sha256": c_output_hashes,
    "oracle_reference_revision": "8402c8ddd232739052ef1de059a031a7b59fdc90",
    "oracle_records": len(oracle_manifest),
    "oracle_groups": len(oracle_manifest),
    "c_records": len(c_manifest),
    "one_to_one_single_part_groups": True,
    "matched_records": matched,
    "records_total": 512,
    "pixels_compared": pixels_compared,
    "pixel_mismatch_records": mismatches,
    "overlays": "decoded and composited by C RLE path before ground diamond",
    "g3_closed": matched == 512 and not mismatches
}
(oracle_dir / "pixel-diff-report.json").write_text(json.dumps(report, indent=2) + "\n")
print(json.dumps(report, indent=2))
if matched != 512 or mismatches:
    raise SystemExit(1)
