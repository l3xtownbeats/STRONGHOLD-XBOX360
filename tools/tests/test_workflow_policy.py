#!/usr/bin/env python3
"""Machine-check project workflow invariants that must not drift from REV.78."""
from pathlib import Path

workflow_path = Path(".github/workflows/fast-track.yml")
workflow = workflow_path.read_text(encoding="utf-8")

expected_concurrency = (
    "concurrency:\n"
    "  group: stronghold-fast-track-v3-${{ github.ref }}\n"
    "  cancel-in-progress: false\n"
)
assert expected_concurrency in workflow, "REV.78 must preserve active CI runs across new pushes"
assert "cancel-in-progress: true" not in workflow, "new push must not cancel an active evidence run"
assert "python3 tools/tests/test_workflow_policy.py" in workflow
assert '"game/**"' in workflow
assert "            game" in workflow, "GATE-A sparse checkout must include the game runtime sources"
assert "game/mlb_reader.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "pull_request:\n    branches: [main]" in workflow, "MAP probe PRs must execute the full Fast Track"
assert '"tools/research/map_corpus_probe.c"' in workflow
assert "-fanalyzer -Ixbox360" in workflow
assert "xbox360/third_party/zlib_blast/blast.c -o /tmp/blast_probe.o" in workflow
assert "map_corpus_probe.o /tmp/map_section_stats.o /tmp/map_directory_probe.o /tmp/blast_probe.o" in workflow
assert '"tools/research/map_section_stats.c"' in workflow
assert "test_map_section_stats_fast" in workflow
assert "xbox360/map_tiles.c xbox360/map_projection.c xbox360/camera.c" in workflow
assert "python3 tools/release/scan_console_safety.py" in workflow
assert "python3 tools/release/inspect_xex2.py" in workflow
assert "Boot the exact StrongholdHD.xex in Xenia Canary" in workflow
assert "XENIA_PRIMARY_BOOT_SURVIVAL_PASS" in workflow
assert 'find build-artifact -type f -name StrongholdHD.xex' in workflow
present_source = Path("xbox360/xenia_headless_present.c").read_text(encoding="utf-8")
present_header = Path("xbox360/xenia_headless_present.h").read_text(encoding="utf-8")
assert "STRONGHOLD_XENIA_PRESENT_BUFFERS = 2u" in present_source
assert "buffers[2]" in present_header and "fence_pending[2]" in present_header
assert "test_xenia_headless_present_fast" in workflow, "two-buffer Xenia presenter regression must run in Fast Track"

# A diagnostic prerelease must expose exactly one runnable title, never K1-K4.
assert "release-out/StrongholdHD.xex" in workflow
for diagnostic_xex in ("StrongholdK1.xex", "StrongholdK2.xex", "StrongholdK3.xex", "StrongholdK4.xex"):
    assert diagnostic_xex not in workflow, f"non-primary XEX must not be published: {diagnostic_xex}"

print("PASS: Fast Track preserves active runs, wires build gates, and publishes only StrongholdHD.xex")


workflow_text = Path(".github/workflows/fast-track.yml").read_text(encoding="utf-8")
assert "-c tools/research/map_section_stats.c -o /tmp/map_section_stats.o" in workflow_text
assert "/tmp/map_corpus_probe.o /tmp/map_section_stats.o /tmp/map_directory_probe.o" in workflow_text

assert 'cmake --build build-xbox360 --target StrongholdHD --parallel "$(nproc)"' in workflow

assert "-DSTRONGHOLD_BUILD_XENIA_PROFILE=OFF" in workflow
assert "cmake --build build-xbox360 --target StrongholdXeniaProfile" not in workflow
assert "StrongholdXeniaProfile.xex" not in workflow
assert "XENIA Canary — primary XEX smoke (non-blocking)" in workflow
assert "continue-on-error: true" in workflow
assert "StrongholdHD-distribution-${{ github.sha }}" in workflow
assert "Stronghold360-distribution-${{ github.sha }}" not in workflow

cmake_text = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "add_executable(StrongholdHD ${STRONGHOLD_SOURCES})" in cmake_text
assert "default.xex" not in cmake_text.lower(), "the canonical CMake build must never emit default.xex"
assert "StrongholdXbox360.xex" not in cmake_text, "legacy executable identity must not return"
assert workflow.count("release-out/StrongholdHD.xex") == 1
assert not any(f"release-out/StrongholdK{i}.xex" in workflow for i in range(1, 5))

assert "CCACHE_DIR: ${{ github.workspace }}/.cache/ccache" in workflow
assert "CCACHE_COMPILERCHECK: content" in workflow
assert "ccache" in workflow.split("Install XSDK build dependencies", 1)[1].split("Build required XSDK libraries", 1)[0]
assert "-DCMAKE_C_COMPILER_LAUNCHER=ccache" in workflow
assert "actions/cache/restore@v4" in workflow and "stronghold-ccache-" in workflow
assert "ccache --show-stats" in workflow
