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
MEMORY = (
    "PERF_MEMORY_SAMPLE phase=start title_physical_bytes=33554432 "
    "title_heap_bytes=16777216 xenos_texture_bytes=4194304 "
    "xenos_texture_peak_bytes=4194304 texture_budget_bytes=100663296\n"
    "PERF_MEMORY_SAMPLE phase=periodic title_physical_bytes=33554432 "
    "title_heap_bytes=16777216 xenos_texture_bytes=4194304 "
    "xenos_texture_peak_bytes=4194304 texture_budget_bytes=100663296\n"
)


PROFILE_HEADER = (
    "XENIA_PROFILE_MODE=OFFSCREEN_XENOS width=1280 height=720 display=none\n"
    "XENIA_PROFILE_FIXTURE=GENERATED_DIAGNOSTIC_ONLY status=READY\n"
    "XENIA_PROFILE_RENDERER=TEXTURED_QUAD_READY\n"
)


def run(
    root: Path,
    log: str,
    profile_header: str = PROFILE_HEADER,
    require_locale_fixture: bool = False,
) -> subprocess.CompletedProcess[str]:
    log_path = root / "xenia.log"
    log_path.write_text(profile_header + log, encoding="utf-8")
    xex = root / "StrongholdXbox360.xex"
    xex.write_bytes(b"XEX2-fixture")
    command = [
        sys.executable, str(SCRIPT), "--log", str(log_path),
        "--xex", str(xex), "--xenia-revision", "60622f4",
        "--output", str(root / "profile.json"),
    ]
    if require_locale_fixture:
        command.append("--require-locale-fixture")
    return subprocess.run(
        command, cwd=Path.cwd(), capture_output=True, text=True, check=False
    )


with tempfile.TemporaryDirectory(prefix="stronghold-xenia-profile-") as directory:
    root = Path(directory)
    passed = run(root, (WINDOW * 3) + MEMORY)
    assert passed.returncode == 0, passed.stdout + passed.stderr
    assert "XENIA_DIAGNOSTIC_PASS scope=diagnostic_only" in passed.stdout
    report = (root / "profile.json").read_text()
    assert '"window_count": 3' in report
    assert '"status": "DIAGNOSTIC_PASS"' in report
    assert '"acceptance_scope": "diagnostic_only"' in report
    assert '"render_mode": "offscreen_xenos"' in report
    assert '"display_output": "none"' in report
    assert '"profile_fixture": "generated_diagnostic_only_checkerboard"' in report
    assert '"renderer": "shared_tgx_textured_quad"' in report
    assert '"memory_sample_count": 2' in report
    assert '"maximum_physical_growth_bytes": 0' in report
    assert '"peak_xenos_texture_bytes": 4194304' in report

    original_map_header = (
        "XENIA_PROFILE_MODE=OFFSCREEN_XENOS width=1280 height=720 display=none\n"
        "XENIA_PROFILE_FIXTURE=ORIGINAL_MAP_PREVIEW status=READY\n"
        "XENIA_PROFILE_RENDERER=TEXTURED_QUAD_READY\n"
        "map: preview game:/data/maps/test.map is 200x200; CRC valid\n"
        "XENIA_PROFILE_STAGE=MAP_MESH_DRAW_COMPLETE\n"
    )
    original = run(root, (WINDOW * 3) + MEMORY, original_map_header)
    assert original.returncode == 0, original.stdout + original.stderr
    assert "XENIA_PROFILE_PASS scope=original_map_preview" in original.stdout
    original_report = (root / "profile.json").read_text()
    assert '"status": "PASS"' in original_report
    assert '"acceptance_scope": "original_map_preview"' in original_report

    locale_log = (
        "RU_LOCALE_RUNTIME=READY entries=1 bytes=68\n"
        "RU_LOCALE_LOOKUP_PASS key=0x014F0002 bytes=29 text=ТЕСТОВАЯ СТРОКА\n"
    )
    locale_pass = run(root, (WINDOW * 3) + MEMORY + locale_log, require_locale_fixture=True)
    assert locale_pass.returncode == 0, locale_pass.stdout + locale_pass.stderr
    assert "locale_fixture=PASS" in locale_pass.stdout
    locale_report = (root / "profile.json").read_text()
    assert '"runtime_locale_fixture": "PASS"' in locale_report
    assert '"runtime_locale_scope": "synthetic_shlc_reader_and_key_lookup_only"' in locale_report

    missing_locale = run(root, (WINDOW * 3) + MEMORY, require_locale_fixture=True)
    assert missing_locale.returncode == 1
    assert "did not load as a one-entry catalog" in missing_locale.stderr

    run(root, (WINDOW * 3) + MEMORY)
    diagnostic_required = subprocess.run([
        sys.executable, str(SCRIPT), "--log", str(root / "xenia.log"),
        "--xex", str(root / "StrongholdXbox360.xex"), "--xenia-revision", "60622f4",
        "--output", str(root / "profile-required.json"), "--require-original-map",
    ], cwd=Path.cwd(), capture_output=True, text=True, check=False)
    assert diagnostic_required.returncode == 1
    assert "only diagnostic checkerboard" in diagnostic_required.stderr

    missing_fixture = run(
        root, (WINDOW * 3) + MEMORY,
        "XENIA_PROFILE_MODE=OFFSCREEN_XENOS width=1280 height=720 display=none\n",
    )
    assert missing_fixture.returncode == 1 and "neither original MAP preview nor diagnostic fixture was uploaded" in missing_fixture.stderr

    missing_renderer = run(
        root, (WINDOW * 3) + MEMORY,
        PROFILE_HEADER.replace("XENIA_PROFILE_RENDERER=TEXTURED_QUAD_READY\n", ""),
    )
    assert missing_renderer.returncode == 1 and "textured-quad renderer did not initialise" in missing_renderer.stderr

    missing_memory = run(root, WINDOW * 3)
    assert missing_memory.returncode == 1 and "PERF_MEMORY_SAMPLE records" in missing_memory.stderr

    heap_growth = MEMORY.replace(
        "phase=periodic title_physical_bytes=33554432 title_heap_bytes=16777216",
        "phase=periodic title_physical_bytes=33554432 title_heap_bytes=16781312",
    )
    changed = run(root, (WINDOW * 3) + heap_growth)
    assert changed.returncode == 1 and "title heap grew by 4096 bytes" in changed.stderr

    physical_growth = MEMORY.replace(
        "phase=periodic title_physical_bytes=33554432",
        "phase=periodic title_physical_bytes=33558528",
    )
    changed = run(root, (WINDOW * 3) + physical_growth)
    assert changed.returncode == 1 and "title physical memory grew by 4096 bytes" in changed.stderr

    texture_over = MEMORY.replace(
        "xenos_texture_peak_bytes=4194304",
        "xenos_texture_peak_bytes=100663297",
    )
    changed = run(root, (WINDOW * 3) + texture_over)
    assert changed.returncode == 1 and "Xenos texture peak" in changed.stderr

    heap_over = MEMORY.replace(
        "title_heap_bytes=16777216",
        "title_heap_bytes=134217729",
    )
    changed = run(root, (WINDOW * 3) + heap_over)
    assert changed.returncode == 1 and "title heap" in changed.stderr

    bad_budget = MEMORY.replace(
        "texture_budget_bytes=100663296",
        "texture_budget_bytes=100663295",
    )
    changed = run(root, (WINDOW * 3) + bad_budget)
    assert changed.returncode == 1 and "does not match" in changed.stderr

    slow = run(root, (WINDOW.replace("fps_milli=60000", "fps_milli=29000") * 3) + MEMORY)
    assert slow.returncode == 1 and "below 30.000" in slow.stderr

    frozen = run(root, (WINDOW.replace("freezes_gt_50ms=0", "freezes_gt_50ms=1") * 3) + MEMORY)
    assert frozen.returncode == 1 and "50ms freeze threshold" in frozen.stderr

    missing = run(root, "Xenia started but no Stronghold profile records were emitted\n")
    assert missing.returncode == 1 and "no valid sustained profile" in missing.stderr

    crashed = run(root, (WINDOW * 3) + MEMORY + "STRONGHOLD FATAL operation=test status=0xC0000005\n")
    assert crashed.returncode == 1 and "fatal fault/crash" in crashed.stderr

print("PASS: Xenia profile validates FPS, freezes, stable title memory, heap and Xenos texture budgets")
