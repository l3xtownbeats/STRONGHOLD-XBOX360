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
assert "tools/tests/make_shlc_runtime_fixture.py" in workflow, "Xenia must stage the synthetic Russian SHLC fixture"
assert "--require-locale-fixture" in workflow, "Xenia verifier must require a runtime Russian-key lookup"
main_source = Path("xbox360/main.c").read_text(encoding="utf-8")
assert "РУССКИЙ ПРИМЕР: %s" in main_source, "runtime catalog sample must enter the rendered diagnostic text layer"
assert "stronghold_ui_text_get" in main_source, "runtime must use the semantic UI text registry"
cmake_source = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "../game/ui_text.c" in cmake_source, "semantic UI text registry must be linked into the native XEX"
assert "game/tests/test_ui_text.c" in workflow, "semantic UI text key registry requires a CI host test"
assert "game/tests/test_mlb_reader.c" in workflow, "HD MLB reader requires a CI host test"
assert "../game/mlb_reader.c" in cmake_source, "HD MLB reader must be linked into native XEX"


print("PASS: Fast Track preserves active runs and verifies native SHLC lookup plus semantic UI text integration")
