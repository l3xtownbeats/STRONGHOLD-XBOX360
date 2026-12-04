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
assert "pull_request:\n    branches: [main]" in workflow, "MAP probe PRs must execute the full Fast Track"
assert '"tools/research/map_corpus_probe.c"' in workflow
assert "-fanalyzer -Ixbox360" in workflow
assert "xbox360/third_party/zlib_blast/blast.c -o /tmp/blast_probe.o" in workflow
assert "map_corpus_probe.o /tmp/map_directory_probe.o /tmp/blast_probe.o" in workflow
assert "python3 tools/release/scan_console_safety.py" in workflow
assert "python3 tools/release/inspect_xex2.py" in workflow
assert "XENIA Canary — real XEX runtime profile" in workflow
present_source = Path("xbox360/xenia_headless_present.c").read_text(encoding="utf-8")
present_header = Path("xbox360/xenia_headless_present.h").read_text(encoding="utf-8")
assert "STRONGHOLD_XENIA_PRESENT_BUFFERS = 2u" in present_source
assert "buffers[2]" in present_header and "fence_pending[2]" in present_header
assert "test_xenia_headless_present_fast" in workflow, "two-buffer Xenia presenter regression must run in Fast Track"
assert 'find "$HOME" -type f -name StrongholdXeniaProfile.log' in workflow, "Xenia cache: profile guest-log fallback is not collected"
assert 'XENIA_GUEST_LOG_FOUND:' in workflow, "Xenia guest-log provenance is not reported"

print("PASS: Fast Track preserves active runs and wires R101, retail-import and Xenia gates")


# REV.91 native Russian localization contract.
locale_source = Path("xbox360/locale_catalog.c").read_text(encoding="utf-8")
locale_header = Path("xbox360/locale_catalog.h").read_text(encoding="utf-8")
locale_main = Path("xbox360/main.c").read_text(encoding="utf-8")
locale_cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
checkout_manifest = Path("paths.yaml").read_text(encoding="utf-8")
assert "locale_catalog.c" in locale_cmake
assert "STRONGHOLD_LOCALE_MAX_FILE_BYTES" in locale_header
assert "valid_utf8" in locale_source and "locale_crc32" in locale_source
assert "stronghold_locale_tex_key(5u, 0u)" in locale_main
assert "RU_LOCALE_READY" in locale_main and "xsdk_text" in locale_main
assert "tools/localization" in checkout_manifest
assert "python3 tools/tests/test_russian_localization.py" in workflow
assert "test_locale_catalog.c" in workflow
