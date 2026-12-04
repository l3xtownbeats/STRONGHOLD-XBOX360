#!/usr/bin/env python3
"""Host tests for the Xenia profile parser and performance acceptance contract."""
from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path("tools/release/verify_xenia_profile.py").resolve()
WINDOW = (
    "PERF_FRAME_WINDOW frames=60 elapsed_us=1000000 fps_milli=60000 "
    "avg_frame_us=16666 max_frame_us=16667 freezes_gt_50ms=0\n"
)


def run(root: Path, log: str) -> subprocess.CompletedProcess[str]:
    log_path = root / "xenia.log"
    log_path.write_text(log, encoding="utf-8")
    xex = root / "StrongholdXbox360.xex"
    xex.write_bytes(b"XEX2-fixture")
    return subprocess.run([
        sys.executable, str(SCRIPT), "--log", str(log_path),
        "--xex", str(xex), "--xenia-revision", "60622f4",
        "--output", str(root / "profile.json"),
    ], cwd=Path.cwd(), capture_output=True, text=True, check=False)


with tempfile.TemporaryDirectory(prefix="stronghold-xenia-profile-") as directory:
    root = Path(directory)
    passed = run(root, WINDOW * 3)
    assert passed.returncode == 0, passed.stdout + passed.stderr
    assert "XENIA_PROFILE_PASS" in passed.stdout
    assert '"window_count": 3' in (root / "profile.json").read_text()

    slow = run(root, WINDOW.replace("fps_milli=60000", "fps_milli=29000") * 3)
    assert slow.returncode == 1 and "below 30.000" in slow.stderr

    frozen = run(root, WINDOW.replace("freezes_gt_50ms=0", "freezes_gt_50ms=1") * 3)
    assert frozen.returncode == 1 and "50ms freeze threshold" in frozen.stderr

    missing = run(root, "Xenia started but no Stronghold profile records were emitted\n")
    assert missing.returncode == 1 and "no valid sustained profile" in missing.stderr

    crashed = run(root, (WINDOW * 3) + "STRONGHOLD FATAL operation=test status=0xC0000005\n")
    assert crashed.returncode == 1 and "fatal fault/crash" in crashed.stderr

print("PASS: Xenia profile requires sustained FPS windows, zero >50ms freezes, and no fatal runtime faults")
