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
build_job = workflow.split('name: "GATE-A BUILD', 1)[1]
build_checkout = build_job.split("      - name: Checkout", 1)[1].split("      - name:", 1)[0]
assert "            tools/recon" in build_checkout, "GATE-A sparse checkout must include the PE32 recon tools used by host tests"
assert "            tools/patch_pcrecomp_lifter_for_xenon.py" in build_checkout
assert "            third_party/pcrecomp" in build_checkout
assert '"paths.yaml"' in workflow and '"tools/patch_pcrecomp_lifter_for_xenon.py"' in workflow
assert '".github/workflows/pcrecomp-startup-closure-lift.yml"' in workflow
assert '"tools/tests/test_eh3_store_instruction_eip.py"' in workflow and '"third_party/pcrecomp/**"' in workflow
assert '"tools/recon/stronghold_hd_crt_seed_functions.json"' in workflow
assert '"tools/tests/test_stronghold_hd_crt_seed_manifest.py"' in workflow
hle_host_tests = Path("tools/tests/run_hle_host_tests.sh").read_text(encoding="utf-8")
assert "xbox360/tests/test_x87.c" in hle_host_tests and "/tmp/test_x87_offline" in hle_host_tests, (
    "Gate-A HLE host tests must execute the raw-80 x87 regression suite"
)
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
assert "for sample_index in range(3)" in workflow and "xenia-capture-samples.json" in workflow, (
    "Xenia visual diagnostic must sample the viewport repeatedly during the live boot window"
)
assert "viewport_top = 26" in workflow and "viewport = image.crop" in workflow, (
    "Xenia visual diagnostics must exclude the pinned window title/menu chrome"
)
assert 'find build-artifact -type f -name StrongholdHD.xex' in workflow
present_source = Path("xbox360/xenia_headless_present.c").read_text(encoding="utf-8")
present_header = Path("xbox360/xenia_headless_present.h").read_text(encoding="utf-8")
assert "STRONGHOLD_XENIA_PRESENT_BUFFERS = 2u" in present_source
assert "buffers[2]" in present_header and "fence_pending[2]" in present_header
assert "test_xenia_headless_present_fast" in workflow, "two-buffer Xenia presenter regression must run in Fast Track"


def yaml_paths_after(marker: str, key: str):
    tail = workflow.split(marker, 1)[1]
    lines = tail.splitlines()
    key_index = next(i for i, line in enumerate(lines) if line.strip() == f"{key}: |")
    base_indent = len(lines[key_index]) - len(lines[key_index].lstrip())
    paths = []
    for line in lines[key_index + 1:]:
        if not line.strip():
            continue
        indent = len(line) - len(line.lstrip())
        if indent <= base_indent:
            break
        paths.append(line.strip())
    return paths

distribution_paths = yaml_paths_after(
    "name: StrongholdHD-distribution-${{ github.sha }}", "path"
)
diagnostic_release_paths = yaml_paths_after(
    "body_path: release-out/RELEASE_NOTES.md", "files"
)
final_release_paths = yaml_paths_after(
    "body_path: release-assets/RELEASE_NOTES.md", "files"
)
for label, paths in (
    ("distribution artifact", distribution_paths),
    ("diagnostic release", diagnostic_release_paths),
    ("final release", final_release_paths),
):
    assert not any(path.lower().endswith(".xex") for path in paths), (
        f"{label} must publish the folder ZIP, never a second standalone executable: {paths}"
    )

print("PASS: Fast Track preserves active runs, builds XEX2, and publishes one folder ZIP with one embedded executable")


workflow_text = Path(".github/workflows/fast-track.yml").read_text(encoding="utf-8")
assert "-c tools/research/map_section_stats.c -o /tmp/map_section_stats.o" in workflow_text
assert "/tmp/map_corpus_probe.o /tmp/map_section_stats.o /tmp/map_directory_probe.o" in workflow_text

assert 'cmake --build build-xbox360 --target StrongholdHD --parallel "$(nproc)"' in workflow
assert "XSDK_REV: 9e6de98f6b5d737bce0fecd2864edae94bdd2637" in workflow
assert "#define MALLOC_ALIGNMENT 16" in workflow
assert "#define MMAP_LEAD (MALLOC_ALIGNMENT - 2 * SIZE_SZ)" in workflow
assert "-DSTRONGHOLD_BUILD_PERF_PROFILE=ON" in workflow
assert 'cmake --build build-xbox360 --target StrongholdHDPerfProfile --parallel "$(nproc)"' in workflow
assert "build-xbox360/StrongholdHDPerfProfile.xex \"$HOME/xsdk/imports/imports.txt\"" in workflow
assert 'name: StrongholdHDPerfProfile-${{ github.sha }}' in workflow
assert "Upload optional CPU/GPU profile XEX (private diagnostic artifact only)" in workflow
assert "if: ${{ success() && github.event.repository.private == true }}" in workflow

assert "-DSTRONGHOLD_BUILD_XENIA_PROFILE=OFF" in workflow
assert "cmake --build build-xbox360 --target StrongholdXeniaProfile" not in workflow
assert "XENIA Canary — primary XEX smoke (non-blocking)" in workflow
assert "continue-on-error: true" in workflow
assert "StrongholdHD-distribution-${{ github.sha }}" in workflow
assert "Stronghold360-distribution-${{ github.sha }}" not in workflow

cmake_text = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "add_executable(StrongholdHD ${STRONGHOLD_SOURCES})" in cmake_text
assert "STRONGHOLD_EXPERIMENTAL_PCRECOMP_ABI_DIR" in cmake_text
assert '"${CMAKE_CURRENT_LIST_DIR}"' in cmake_text, (
    "experimental PCRecomp ABI compilation must also include the Xbox runtime headers"
)
assert 'tools/experimental/pcrecomp_abi' in cmake_text
assert "STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE" in cmake_text
assert 'set_target_properties(StrongholdHD PROPERTIES OUTPUT_NAME "StrongholdHD"' in cmake_text
assert "option(STRONGHOLD_BUILD_PERF_PROFILE" in cmake_text
assert "STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS=1" in cmake_text
source_block = cmake_text.split("set(STRONGHOLD_SOURCES", 1)[1].split(")", 1)[0]
assert "frame_profile.c" not in source_block, (
    "the default StrongholdHD source set must not link the CPU frame profiler"
)
assert "add_executable(StrongholdHDPerfProfile ${STRONGHOLD_SOURCES} frame_profile.c)" in cmake_text
assert "add_executable(StrongholdXeniaProfile ${STRONGHOLD_SOURCES} frame_profile.c)" in cmake_text
assert "target_sources(StrongholdHD PRIVATE frame_profile.c)" in cmake_text
assert cmake_text.count("STRONGHOLD_ENABLE_FRAME_PROFILE=1") >= 3, (
    "CPU profiling must be compiled only into explicit profile targets"
)
main_text = Path("xbox360/main.c").read_text(encoding="utf-8")
assert '#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE) || defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS)\n#include "frame_profile.h"\n#endif' in main_text
assert "#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)" in main_text
assert "stronghold_frame_profile_record(&frame_profile" in main_text
assert "PERF_FRAME_WINDOW" in main_text

assert "CCACHE_DIR: ${{ github.workspace }}/.cache/ccache" in workflow
assert "CCACHE_COMPILERCHECK: content" in workflow
assert "ccache" in workflow.split("Install XSDK build dependencies", 1)[1].split("Build required XSDK libraries", 1)[0]
assert "-DCMAKE_C_COMPILER_LAUNCHER=ccache" in workflow
assert "actions/cache/restore@v4" in workflow and "stronghold-ccache-" in workflow
assert "ccache --show-stats" in workflow

assert "python3-pil" in workflow
assert "ImageGrab.grab()" in workflow
assert "xenia-primary-start.png" in workflow

legacy_map_audit = Path(".github/workflows/original-map-corpus-audit.yml").read_text(encoding="utf-8")
assert "if: ${{ false }}" in legacy_map_audit, "legacy public-history MAP audit must stay disabled"
assert "71d3638" not in legacy_map_audit and "archive-source" not in legacy_map_audit
assert "Stronghold.part01.rar" not in legacy_map_audit and "ARHIVE/" not in legacy_map_audit
host_probe_workflow = Path(".github/workflows/map-probe-host-build.yml").read_text(encoding="utf-8")
assert "tools/research/map_corpus_probe.c" in host_probe_workflow
assert "xbox360/map_directory.c" in host_probe_workflow
assert "upload-artifact@v4" in host_probe_workflow
assert "ARHIVE/" not in host_probe_workflow and "Stronghold.part01.rar" not in host_probe_workflow

main_controller_source = Path("xbox360/main.c").read_text(encoding="utf-8")
assert "stronghold_pad_commands_will_consume_left_y" not in main_controller_source
assert "stronghold_pad_commands_will_consume_right_y" in main_controller_source

# Owner-supplied Stronghold DE campaign artwork is optional and must precede
# the byte-verified Stronghold 1 fallback without becoming a gameplay texture.
startup_images = main_controller_source.split(
    "static const char *const startup_baked_images[] = {", 1
)[1].split("};", 1)[0]
assert startup_images.index("de-campaign-map-720p.shbe") < startup_images.index("sh1-background-720p.shbe")
assert "game:/GameData/bake/de-campaign-map-720p.shbe" in startup_images


# The JTAG payload must be built from the full lifted closure artifact, never
# the smaller diagnostic Fast Track XEX. Keep the copyrighted GameData package
# behind the private-repository guard and retain exactly one console XEX.
jtag_workflow = Path(
    ".github/workflows/strongholdhd-jtag-release.yml"
).read_text(encoding="utf-8")
assert 'workflows: ["Stronghold HD 1.11 — direct-call closure lift coverage"]' in jtag_workflow
assert "github.event.repository.private == true" in jtag_workflow
assert "StrongholdHD-Direct-Call-Closure-Lift-${{ github.event.workflow_run.head_sha }}" in jtag_workflow
assert 'expected="StrongholdHD-Direct-Call-Closure-Lift-$head_sha"' in jtag_workflow
assert 'echo "artifact_name=$expected" >> "$GITHUB_OUTPUT"' in jtag_workflow
assert "GameData/Stronghold.exe.bin" in jtag_workflow
assert "find stage/StrongholdHD/GameData -type f -iname '*.dll' -delete" in jtag_workflow
assert "ARHIVE_LOCK.json" in jtag_workflow
assert "tools/research/audit_hd_source_media.py" in jtag_workflow
assert "tools/release/stage_hd_owner_media.py" in jtag_workflow
assert "tools/release/verify_hd_media_manifest.py" in jtag_workflow
assert "python3 tools/research/audit_hd_source_media.py" in jtag_workflow
assert "python3 tools/release/stage_hd_owner_media.py" in jtag_workflow
assert "python3 tools/release/verify_hd_media_manifest.py" in jtag_workflow
assert "HD_MEDIA_SHA256.json" in jtag_workflow
assert "HD_MEDIA_SHA256SUMS.txt" in jtag_workflow
assert "original_hd_media=1933_WAV+41_RAW+95_BIK" in jtag_workflow
assert "ffprobe -version" in jtag_workflow
assert "actions/runs/$RUN_ID" in jtag_workflow
assert 'test "$workflow_path" = ".github/workflows/pcrecomp-startup-closure-lift.yml"' in jtag_workflow
assert 'test "$head_branch" = "main"' in jtag_workflow
assert 'test "$conclusion" = "success"' in jtag_workflow
assert 'name: ${{ steps.manual_closure.outputs.artifact_name }}' in jtag_workflow
assert 'closure_run_id }}' in jtag_workflow
assert "JTAG_PACK_FAIL: no downloadable artifact from the verified full-closure run" in jtag_workflow
assert 'if xex != ["StrongholdHD.xex"]' in jtag_workflow
print("PASS: JTAG package consumes full closure XEX and keeps original GameData private")

# Public HD archive validation is isolated to the 23 HD volumes and emits metadata only.
hd_validation = Path(".github/workflows/hd-owner-archive-validation.yml").read_text(encoding="utf-8")
assert "ARHIVE/Stronghold HD.part*.rar" in hd_validation
for index in range(1, 24):
    assert f"ARHIVE/Stronghold HD.part{index:02d}.rar" in hd_validation
for forbidden in ("Stronghold HD VIDEO.part", "Assets DE.part", "resources.assets.part", "Stronghold 2001", "Stronghold DE"):
    assert forbidden not in hd_validation, f"HD-only validation must not import {forbidden}"
assert "7z t -bd" in hd_validation and "7z x -bd" in hd_validation
assert "7zip-rar" in hd_validation and "7zip" in hd_validation
assert "HD_SYMLINK_AUDIT_PASS" in hd_validation and "HD_EXTRACT_COUNTS" in hd_validation
assert "tools/research/verify_archive_lock.py" in hd_validation
assert "tools/research/audit_hd_source_media.py" in hd_validation and "--rar-tested" in hd_validation
assert "tools/research/map_corpus_probe.c" in hd_validation
assert "tools/gm1-reference/compare_gm1.py" in hd_validation
assert "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0" in hd_validation
assert "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7" in hd_validation
assert "maps=104" in hd_validation
hd_upload = hd_validation.split("name: Upload metadata-only HD corpus reports", 1)[1]
assert "path: report/" in hd_upload
assert "HD_ROOT" not in hd_upload and "StrongholdHD.xex" not in hd_upload
assert "HD_ARCHIVE_ARTIFACT_POLICY_FAIL" in hd_validation


# The in-job Xenia smoke records a live-process marker before asking timeout
# to stop Xenia. GNU timeout may return 137 when its kill-after escalation is
# needed; that is acceptable only after the 14-second marker and fatal-log
# checks, not as evidence that the guest itself crashed.
xenia_inline = workflow.split(
    "- name: Xenia Canary smoke on in-job XEX (no artifact publication)", 1
)[1].split(
    "- name: Compile experimental four-function startup slice", 1
)[0]
assert xenia_inline.index('kill -0 "$pid"') < xenia_inline.index(
    'printf "XENIA_PROCESS_ALIVE_AT_14S'
)
assert xenia_inline.index('printf "XENIA_PROCESS_ALIVE_AT_14S') < xenia_inline.index(
    'if ! grep -Fq "XENIA_PROCESS_ALIVE_AT_14S"'
)
assert '137) echo "XENIA_TIMEOUT_FORCED_SHUTDOWN_AFTER_14S=EXPECTED' in xenia_inline
assert xenia_inline.index('if ! grep -Fq "XENIA_PROCESS_ALIVE_AT_14S"') < xenia_inline.index(
    'case "$status" in'
)
assert "unhandled exception|guest.*crash|assertion failed|fatal error" in xenia_inline
print("PASS: Xenia 14-second survival precedes and validates forced timeout shutdown")

closure_workflow = Path(
    ".github/workflows/pcrecomp-startup-closure-lift.yml"
).read_text(encoding="utf-8")
assert "group: stronghold-hd111-direct-call-closure-lift" in closure_workflow
assert "cancel-in-progress: false" in closure_workflow, (
    "full-closure lift evidence must not be cancelled by a later push"
)
print("PASS: full-closure lift workflow preserves active runs across pushes")


# The PE compatibility path must use the separately host-tested XAM -> USER32
# adapter; keep input mapping out of the main loop and out of unverified RTS stubs.
assert "gamepad_win32_adapter.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "stronghold_gamepad_win32_apply(" in Path("xbox360/main.c").read_text(encoding="utf-8")
assert "test_gamepad_win32_adapter.c" in Path("tools/tests/run_hle_host_tests.sh").read_text(encoding="utf-8")
print("PASS: XAM-to-Win32 input adapter is linked, invoked and host-tested")
