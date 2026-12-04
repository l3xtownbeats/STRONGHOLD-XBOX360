#!/usr/bin/env python3
"""Integration tests for the source-labelled MAP corpus runner."""
from __future__ import annotations

import json
import os
import sqlite3
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RUNNER = ROOT / "tools/research/run_map_corpus_probe.py"
SECTION_IDS = (
    "1001", "1002", "1003", "1004", "1005", "1006", "1007",
    "1036", "1037", "1045", "1014", "1091",
)


def make_fake_probe(
    path: Path, mutate_input: bool = False, profile: str = "absent",
) -> None:
    mutation = "with open(sys.argv[1], 'ab') as target: target.write(b'X')\n" if mutate_input else ""
    raw_crc_applicable = "True" if profile == "bad_raw_crc" else "False"
    compressed_crc_ok = "False" if profile == "bad_compressed_crc" else "True"
    profile_code = ""
    if profile != "absent":
        profile_code = f"""sections["1014"] = {{
    "present": True, "decode_ok": True, "compression": 0,
    "crc_applicable": {raw_crc_applicable}, "crc_ok": None, "decoded_bytes": 312000
}}
sections["1091"] = {{
    "present": True, "decode_ok": True, "compression": 1,
    "crc_applicable": True, "crc_ok": {compressed_crc_ok}, "decoded_bytes": 777
}}
"""
    source = f"""#!/usr/bin/env python3
import json
import os
import sys
{mutation}target = sys.argv[1]
sections = {{key: {{"present": False}} for key in {SECTION_IDS!r}}}
{profile_code}print(json.dumps({{"file": target, "file_bytes": os.path.getsize(target), "sections": sections}}))
"""
    path.write_text(source, encoding="utf-8")
    path.chmod(0o755)


def run_runner(maps: Path, probe: Path, cache: Path, report: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [
            sys.executable, str(RUNNER),
            "--maps", str(maps),
            "--probe", str(probe),
            "--source-set", "original63",
            "--jobs", "4",
            "--cache", str(cache),
            "--report", str(report),
        ],
        capture_output=True,
        text=True,
        check=False,
    )


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="stronghold-map-runner-test-") as temp:
        root = Path(temp)
        maps = root / "maps"
        maps.mkdir()
        for index in range(63):
            (maps / f"map-{index:02}.map").write_bytes(b"identical-fixture-map")
        probe = root / "fake_probe.py"
        cache = root / "cache.sqlite3"
        report = root / "report.json"

        make_fake_probe(probe)
        first = run_runner(maps, probe, cache, report)
        assert first.returncode == 0, first.stderr or first.stdout
        data = json.loads(report.read_text(encoding="utf-8"))
        assert data["map_count"] == 63
        assert data["executed_unique"] == 1
        assert data["deduplicated_paths"] == 62
        assert data["failed_files"] == 0
        assert len(data["results"]) == 63

        valid_profile = root / "valid_profile_probe.py"
        make_fake_probe(valid_profile, profile="valid")
        valid_profile_run = run_runner(maps, valid_profile, root / "valid-profile.sqlite3", report)
        assert valid_profile_run.returncode == 0, valid_profile_run.stderr or valid_profile_run.stdout
        profiled = json.loads(report.read_text(encoding="utf-8"))["opaque_section_profiles"]
        assert profiled["1014"]["present_maps"] == 63
        assert profiled["1014"]["all_present_sizes_divisible_by_156"] is True
        assert profiled["1014"]["candidate_record_counts"] == [2000]
        assert "semantics unproven" in profiled["1014"]["interpretation"]
        assert profiled["1091"]["distinct_decoded_sizes"] == [777]

        bad_compressed = root / "bad_compressed_probe.py"
        make_fake_probe(bad_compressed, profile="bad_compressed_crc")
        bad_compressed_run = run_runner(maps, bad_compressed, root / "bad-compressed.sqlite3", report)
        assert bad_compressed_run.returncode == 1
        assert "lacks a verified CRC" in json.loads(report.read_text(encoding="utf-8"))["failures"][0]["error"]

        bad_raw = root / "bad_raw_probe.py"
        make_fake_probe(bad_raw, profile="bad_raw_crc")
        bad_raw_run = run_runner(maps, bad_raw, root / "bad-raw.sqlite3", report)
        assert bad_raw_run.returncode == 1
        assert "non-applicable CRC" in json.loads(report.read_text(encoding="utf-8"))["failures"][0]["error"]

        second = run_runner(maps, probe, cache, report)
        assert second.returncode == 0, second.stderr or second.stdout
        cached = json.loads(report.read_text(encoding="utf-8"))
        assert cached["cache_hits_unique"] == 1
        assert cached["executed_unique"] == 0
        assert cached["failed_files"] == 0

        with sqlite3.connect(cache) as connection:
            connection.execute("UPDATE probe_cache SET result_json = ?", ('{"sections":{}}',))
        corrupt_cache = run_runner(maps, probe, cache, report)
        assert corrupt_cache.returncode == 2
        assert "probe JSON file path does not match the input MAP" in corrupt_cache.stderr

        changed_probe = root / "mutating_probe.py"
        make_fake_probe(changed_probe, mutate_input=True)
        changed = run_runner(maps, changed_probe, root / "mutating-cache.sqlite3", report)
        assert changed.returncode == 1, changed.stderr or changed.stdout
        mutated = json.loads(report.read_text(encoding="utf-8"))
        assert mutated["failed_files"] == 63
        assert all("changed while the probe was running" in item["error"] for item in mutated["failures"])

        wrong_count = subprocess.run(
            [
                sys.executable, str(RUNNER),
                "--maps", str(maps),
                "--probe", str(probe),
                "--source-set", "ed_archive173",
                "--cache", str(root / "unused.sqlite3"),
                "--report", str(root / "wrong-count.json"),
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        assert wrong_count.returncode == 2
        assert "requires exactly 173 MAP files" in wrong_count.stderr

        public_ed_count = subprocess.run(
            [
                sys.executable, str(RUNNER),
                "--maps", str(maps),
                "--probe", str(probe),
                "--source-set", "ed173",
                "--cache", str(root / "unused-ed173.sqlite3"),
                "--report", str(root / "wrong-ed173-count.json"),
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        assert public_ed_count.returncode == 2
        assert "requires exactly 173 MAP files" in public_ed_count.stderr

    print("PASS: corpus count, SHA deduplication, SQLite cache, input immutability and source-set isolation")


if __name__ == "__main__":
    main()
