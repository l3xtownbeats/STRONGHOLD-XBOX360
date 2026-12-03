#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import json
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

SCRIPT = Path("tools/bake/rgba8_image_shbe.py").resolve()


def run(args: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(SCRIPT), *args],
        capture_output=True,
        text=True,
        check=False,
    )


with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    asset_path = "data/gfx/logo1.tgx"
    source_bytes = b"unit-test-only input bytes"
    (root / asset_path).parent.mkdir(parents=True)
    (root / asset_path).write_bytes(source_bytes)

    source_sha256 = hashlib.sha256(source_bytes).hexdigest()
    manifest_bytes = f"{source_sha256}  {asset_path}\n".encode("utf-8")
    manifest_path = root / "SHA256SUMS.txt"
    manifest_path.write_bytes(manifest_bytes)
    manifest_sha256 = hashlib.sha256(manifest_bytes).hexdigest()

    rgba = bytes([255, 0, 0, 255, 0, 255, 0, 255])
    rgba_path = root / "logo.rgba"
    rgba_path.write_bytes(rgba)
    output_path = root / "out" / "logo.shbe"

    decode_report = {
        "source_asset": asset_path,
        "source_asset_sha256": source_sha256,
        "decoded_rgba_sha256": hashlib.sha256(rgba).hexdigest(),
        "decoder": "unit-test-fixture",
        "decoder_commit": "a" * 40,
        "decoder_license": "MIT",
        "width": 2,
        "height": 1,
    }
    decode_report_path = root / "decode-report.json"
    decode_report_path.write_text(json.dumps(decode_report), encoding="utf-8")

    args = [
        "--source-root", str(root),
        "--manifest", str(manifest_path),
        "--manifest-sha256", manifest_sha256,
        "--source-asset", asset_path,
        "--rgba", str(rgba_path),
        "--decode-report", str(decode_report_path),
        "--width", "2",
        "--height", "1",
        "--output", str(output_path),
    ]

    completed = run(args)
    assert completed.returncode == 0, completed.stderr

    encoded = output_path.read_bytes()
    assert encoded[:4] == b"SHBE"
    assert len(encoded) == 32
    assert int.from_bytes(encoded[8:12], "big") == 2
    assert int.from_bytes(encoded[12:16], "big") == (
        zlib.crc32(encoded[16:]) & 0xFFFFFFFF
    )

    provenance_path = output_path.with_name(output_path.name + ".provenance.json")
    provenance = json.loads(provenance_path.read_text(encoding="utf-8"))
    assert provenance["source_asset_sha256"] == source_sha256
    assert provenance["source_manifest_sha256"] == manifest_sha256
    assert provenance["decoder_commit"] == "a" * 40
    assert provenance["decoded_rgba_sha256"] == hashlib.sha256(rgba).hexdigest()

    bad_manifest = args.copy()
    bad_manifest[bad_manifest.index("--manifest-sha256") + 1] = "0" * 64
    bad_manifest[bad_manifest.index("--output") + 1] = str(root / "out" / "bad.shbe")
    completed = run(bad_manifest)
    assert completed.returncode == 1
    assert "manifest digest mismatch" in completed.stderr

    (root / asset_path).write_bytes(b"tampered")
    tampered_source = args.copy()
    tampered_source[tampered_source.index("--output") + 1] = str(
        root / "out" / "tampered.shbe"
    )
    completed = run(tampered_source)
    assert completed.returncode == 1
    assert "source asset SHA-256 mismatch" in completed.stderr

    # Restore the manifest-verified fixture before checking report validation.
    (root / asset_path).write_bytes(source_bytes)

    traversal = args.copy()
    traversal[traversal.index("--source-asset") + 1] = "../logo.rgba"
    traversal[traversal.index("--output") + 1] = str(root / "out" / "traversal.shbe")
    completed = run(traversal)
    assert completed.returncode == 1
    assert "traversal-free" in completed.stderr

    missing_report = args.copy()
    missing_report[missing_report.index("--decode-report") + 1] = str(
        root / "missing-report.json"
    )
    missing_report[missing_report.index("--output") + 1] = str(
        root / "out" / "missing-report.shbe"
    )
    completed = run(missing_report)
    assert completed.returncode == 1

    with tempfile.TemporaryDirectory() as extra:
        malformed_report_path = Path(extra) / "report.json"
        malformed_report_path.write_text("[]", encoding="utf-8")
        malformed_report = args.copy()
        malformed_report[malformed_report.index("--decode-report") + 1] = str(
            malformed_report_path
        )
        malformed_report[malformed_report.index("--output") + 1] = str(
            Path(extra) / "bad-shape.shbe"
        )
        completed = run(malformed_report)
        assert completed.returncode == 1
        assert "JSON object" in completed.stderr

        wrong_dimensions = decode_report.copy()
        wrong_dimensions["width"] = 3
        malformed_report_path.write_text(
            json.dumps(wrong_dimensions), encoding="utf-8"
        )
        completed = run(malformed_report)
        assert completed.returncode == 1
        assert "dimensions" in completed.stderr

    wrong_rgba_hash = decode_report.copy()
    wrong_rgba_hash["decoded_rgba_sha256"] = "0" * 64
    decode_report_path.write_text(
        json.dumps(wrong_rgba_hash), encoding="utf-8"
    )
    completed = run(args)
    assert completed.returncode == 1
    assert "does not bind to the supplied RGBA bytes" in completed.stderr

print("PASS: SHBE bake binds original source, decoder report and manifest digests")
