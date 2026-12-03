#!/usr/bin/env python3
"""Host tests for automatic ZIP splitting and pre-publication reconstruction."""
from __future__ import annotations
import hashlib, json, subprocess, sys, tempfile, zipfile
from pathlib import Path

def run(*args, expect=0):
    result = subprocess.run(args, text=True, capture_output=True)
    if result.returncode != expect:
        raise AssertionError(f"command returned {result.returncode}, expected {expect}: {args}\n{result.stdout}\n{result.stderr}")
    return result.stdout

def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: test_split_release.py SPLITTER VERIFIER")
    splitter, verifier = str(Path(sys.argv[1]).resolve()), str(Path(sys.argv[2]).resolve())
    with tempfile.TemporaryDirectory(prefix="stronghold-split-test-") as temp:
        root = Path(temp)
        archive, payload = root / "fixture.zip", bytes(range(256)) * 1200
        with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_STORED) as target:
            target.writestr("payload.bin", payload)
        whole_sha = hashlib.sha256(archive.read_bytes()).hexdigest()
        output = root / "split"
        log = run(sys.executable, splitter, str(archive), str(output), "--chunk-bytes", "32768")
        assert "split=true" in log
        metadata = json.loads((output / "RELEASE_ARCHIVE.json").read_text())
        assert metadata["whole_sha256"] == whole_sha and metadata["archive"] == "fixture.zip"
        names = [item["name"] for item in metadata["parts"]]
        assert names[:3] == ["fixture.zip.part-aa", "fixture.zip.part-ab", "fixture.zip.part-ac"]
        assert not (output / "fixture.zip").exists()
        restored = root / "restored.zip"
        assert "SPLIT_VERIFY_PASS mode=reconstructed" in run(
            sys.executable, verifier, str(output), "fixture.zip", "--output", str(restored))
        with zipfile.ZipFile(restored) as result:
            assert result.testzip() is None and result.read("payload.bin") == payload

        part = output / names[0]
        saved = part.read_bytes()
        part.write_bytes(saved[:-1] + bytes([saved[-1] ^ 0xFF]))
        run(sys.executable, verifier, str(output), "fixture.zip", expect=1)
        part.write_bytes(saved)
        missing = output / names[-1]
        missing_data = missing.read_bytes()
        missing.unlink()
        run(sys.executable, verifier, str(output), "fixture.zip", expect=1)
        missing.write_bytes(missing_data)

        small_output = root / "small"
        run(sys.executable, splitter, str(archive), str(small_output), "--chunk-bytes", str(archive.stat().st_size + 1))
        small_meta = json.loads((small_output / "RELEASE_ARCHIVE.json").read_text())
        assert small_meta["split"] is False and small_meta["parts"] == []
        assert (small_output / "fixture.zip").is_file()
        run(sys.executable, verifier, str(small_output), "fixture.zip")
    print("SPLIT_RELEASE_HOST_TEST_PASS: split, checksum, reconstruction, corruption, missing-volume and single-ZIP paths")

if __name__ == "__main__":
    main()
