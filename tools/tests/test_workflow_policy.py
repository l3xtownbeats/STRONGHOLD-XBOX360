#!/usr/bin/env python3
"""Machine-check project workflow invariants that must not drift from REV.78."""
from pathlib import Path
import json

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
assert "XENIA Canary — offscreen diagnostic-profile XEX only" in workflow
assert "XENIA Canary — real XEX runtime profile" not in workflow, "Xenia diagnostic-only scope must not be mislabeled as a real game runtime"
assert "test_world_runtime_fast" in workflow, "bounded world runtime integration must run in Fast Track"
assert "test_world_runtime_analyzer" in workflow, "bounded world runtime must run under GCC static analysis"
assert "world_runtime.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
present_source = Path("xbox360/xenia_headless_present.c").read_text(encoding="utf-8")
present_header = Path("xbox360/xenia_headless_present.h").read_text(encoding="utf-8")
assert "STRONGHOLD_XENIA_PRESENT_BUFFERS = 2u" in present_source
assert "buffers[2]" in present_header and "fence_pending[2]" in present_header
assert "test_xenia_headless_present_fast" in workflow, "two-buffer Xenia presenter regression must run in Fast Track"
assert 'find "$HOME" -type f -name StrongholdXeniaProfile.log' in workflow, "Xenia cache: profile guest-log fallback is not collected"
assert 'XENIA_GUEST_LOG_FOUND:' in workflow, "Xenia guest-log provenance is not reported"


assert "game/mlb_reader.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "game/tex_reader.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "game/locale_runtime.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "test_locale_runtime_fast" in workflow
assert "stronghold_locale_open_owned" in Path("xbox360/asset_probe.c").read_text(encoding="utf-8")
assert "../game/mlb_reader.h" in Path("xbox360/asset_probe.c").read_text(encoding="utf-8")
assert "../game/tex_reader.h" in Path("xbox360/asset_probe.c").read_text(encoding="utf-8")
assert "stronghold_locale_get_utf8" in Path("xbox360/asset_probe.c").read_text(encoding="utf-8")
assert "stronghold_locale_has_cyrillic" in Path("xbox360/asset_probe.c").read_text(encoding="utf-8")
assert "STRONGHOLD_TEX_MAIN_MENU, 5u" in Path("xbox360/asset_probe.c").read_text(encoding="utf-8")
assert "russian_ui_text_found" in Path("xbox360/asset_probe.h").read_text(encoding="utf-8")
assert "russian_mission_text_found" in Path("xbox360/asset_probe.h").read_text(encoding="utf-8")
assert "test_mlb_reader_fast" in workflow and "test_tex_reader_fast" in workflow

assert "game" in json.loads(Path("paths.yaml").read_text(encoding="utf-8"))["checkouts"][2]["paths"]
runtime_source = Path("xbox360/main.c").read_text(encoding="utf-8")
assert "RU UI: %s" in runtime_source
assert "MAIN MENU EXIT: %s" in runtime_source
assert "MAIN MENU SETTINGS: %s" in runtime_source
assert "main_menu_labels" in runtime_source
assert "RU_MAIN_MENU_BINDINGS=%u/%u" in runtime_source
assert "stronghold_main_menu_text_get_utf8" in runtime_source
assert "game/main_menu_text.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "test_main_menu_text_fast" in workflow
assert "game/dialog_text.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "test_dialog_text_fast" in workflow
assert "RU_DIALOG_BINDINGS=%u/%u" in runtime_source
assert "RU_MILITARY_MISSION_NAMES=%u/21" in runtime_source
assert "RU_ECONOMIC_MISSION_NAMES=%u/5" in runtime_source
assert "mission_text_display" in runtime_source
assert "stronghold_mission_text_get_utf8" in runtime_source
assert "ASSET_RUSSIAN_STATUS ui=%u ui_cyrillic=%u mission=%u mission_cyrillic=%u" in runtime_source
assert Path("docs/NATIVE_RUSSIAN_TEXT_RUNTIME.md").is_file()
print("PASS: Fast Track gates and native Russian TEX/MLB runtime path are wired")


mission_runtime_source = Path("game/mission_text_runtime.c").read_text(encoding="utf-8")
mission_runtime_header = Path("game/mission_text_runtime.h").read_text(encoding="utf-8")
encoding_source = Path("game/text_encoding.c").read_text(encoding="utf-8")
assert "game/mission_text_runtime.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "game/text_encoding.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "test_mission_text_runtime_fast" in workflow
assert "stronghold_mission_text_open_owned" in mission_runtime_source
assert "stronghold_mission_text_get_utf8" in mission_runtime_source
assert "stronghold_mission_text_close" in mission_runtime_source
assert "stronghold_utf16le_to_utf8" in encoding_source
assert "StrongholdMissionTextRuntime *mission" in Path("xbox360/asset_probe.h").read_text(encoding="utf-8")
assert "stronghold_mission_text_get_utf8" in mission_runtime_header
assert "MISSION_TEXT_RUNTIME=%s" in Path("xbox360/main.c").read_text(encoding="utf-8")

assert "stronghold_mission_text_first_nonempty_record" in Path("game/mission_text_runtime.c").read_text(encoding="utf-8")
assert "stronghold_mission_text_get_utf8" in Path("xbox360/main.c").read_text(encoding="utf-8")
assert '"MLB TEXT: %s\\n"' in Path("xbox360/main.c").read_text(encoding="utf-8")

main_menu_source = Path("game/main_menu_text.c").read_text(encoding="utf-8")
main_menu_header = Path("game/main_menu_text.h").read_text(encoding="utf-8")
assert "stronghold_main_menu_text_key" in main_menu_source
assert "stronghold_main_menu_text_get_utf8" in main_menu_source
assert "STRONGHOLD_MAIN_MENU_ITEM_COUNT" in main_menu_header
assert "docs/MAIN_MENU_TEXT_BINDINGS.md" in [p.as_posix() for p in Path("docs").glob("*.md")]

assert "game/campaign_text.c" in Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert "test_campaign_text_fast" in workflow
campaign_source = Path("game/campaign_text.c").read_text(encoding="utf-8")
assert "military_missions[21]" in campaign_source
assert "economic_hints[5]" in campaign_source
assert "stronghold_campaign_text_get_utf8" in Path("xbox360/main.c").read_text(encoding="utf-8")
assert "CAMPAIGN 01 BRIEF: %s" in Path("xbox360/main.c").read_text(encoding="utf-8")
assert "CAMPAIGN 01 OBJECTIVE: %s" in Path("xbox360/main.c").read_text(encoding="utf-8")
assert "CAMPAIGN 01 HINT: %s" in Path("xbox360/main.c").read_text(encoding="utf-8")
