#!/usr/bin/env python3
"""Host contract tests for the GitHub Release asset manifest verifier."""
from __future__ import annotations
import hashlib, subprocess, sys, tempfile
from pathlib import Path

def run(verifier: str, root: Path, expected: int):
    result = subprocess.run(
        [sys.executable, verifier, str(root)],
        text=True,
        capture_output=True,
    )
    if result.returncode != expected:
        raise AssertionError(
            f"verify_release_assets returned {result.returncode}, expected {expected}\n"
            f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}"
        )
    return result.stdout

def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: test_release_assets.py PATH_TO_VERIFIER")
    verifier = str(Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory(prefix="release-asset-test-") as temp:
        root = Path(temp)
        asset = root / "probe.zip"
        asset.write_bytes(b"PK\x03\x04-test-folder-package")
        sha = hashlib.sha256(asset.read_bytes()).hexdigest()
        manifest = root / "RELEASE_ASSET_SHA256.txt"
        manifest.write_text(f"{sha}  probe.zip\n", encoding="utf-8")
        assert "RELEASE_ASSET_LIMIT_PASS count=1" in run(verifier, root, 0)

        asset.write_bytes(b"tampered")
        run(verifier, root, 1)
        asset.unlink()
        run(verifier, root, 1)

        xex = root / "probe.xex"
        xex.write_bytes(b"XEX2-standalone-must-not-be-a-release-asset")
        xex_sha = hashlib.sha256(xex.read_bytes()).hexdigest()
        manifest.write_text(f"{xex_sha}  probe.xex\n", encoding="utf-8")
        run(verifier, root, 1)
        xex.unlink()

        manifest.write_text(f"{sha}  ../probe.zip\n", encoding="utf-8")
        run(verifier, root, 1)

    print("RELEASE_ASSET_VERIFIER_HOST_TEST_PASS: valid ZIP hash, corruption, missing file, standalone-XEX rejection and path traversal")

if __name__ == "__main__":
    main()
