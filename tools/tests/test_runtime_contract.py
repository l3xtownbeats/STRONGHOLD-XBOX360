#!/usr/bin/env python3
from pathlib import Path
import tempfile
import subprocess
import sys

scanner = Path("tools/release/scan_runtime_contract.py").resolve()
cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
main = Path("xbox360/main.c").read_text(encoding="utf-8")
atlas_pages = Path("xbox360/baked_atlas_pages.c").read_text(encoding="utf-8")
atlas_pages_header = Path("xbox360/baked_atlas_pages.h").read_text(encoding="utf-8")
with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    (root / "safe.c").write_text("void f(void) {}\n", encoding="utf-8")
    subprocess.run([sys.executable, str(scanner), "--source-root", str(root)], check=True)

    (root / "bad.c").write_text("void f(void) { FILE *p = fopen(\"x\", \"rb\"); }\n", encoding="utf-8")
    failed = subprocess.run([sys.executable, str(scanner), "--source-root", str(root)],
                            capture_output=True, text=True)
    assert failed.returncode == 1 and "fopen" in failed.stderr

    (root / "bad.c").write_text("void f(void) { double elapsed = 0.0; }\n", encoding="utf-8")
    failed = subprocess.run([sys.executable, str(scanner), "--source-root", str(root)],
                            capture_output=True, text=True)
    assert failed.returncode == 1 and "double" in failed.stderr


runtime_sources = cmake.split("set(STRONGHOLD_SOURCES", 1)[1].split(")", 1)[0]
for forbidden in ("gm1_decode.c", "tgx_decode.c"):
    assert forbidden not in runtime_sources, f"runtime links forbidden asset decoder: {forbidden}"
assert "shbe_decode.c" in runtime_sources
for forbidden in ("stronghold_gm1_decode_", "stronghold_tgx_decode_"):
    assert forbidden not in main, f"raw asset decoder remains in Xbox runtime: {forbidden}"
assert "stronghold_shbe_decode_rgba8(" in main
assert "half_tile_milli=%u,%u" in main
assert "result.half_tile_width * 1000.0f" in main
assert "result.half_tile_height * 1000.0f" in main
assert "%0.3f" not in main
assert "game:/data/bake/" in main
# Crash handling must not depend on opening device:/storage.
entrypoint = main[main.index("int main(void)"):]
assert entrypoint.index("SetUnhandledExceptionFilter(runtime_unhandled_exception_filter)") < entrypoint.index("runtime_fault_log_open()")
assert "crash handler registered; persistent crash log unavailable" in entrypoint
assert "STRONGHOLD_BAKED_ATLAS_MAX_PAGES = 16" in atlas_pages_header
assert '"game:/data/bake/tile_land8-atlas-%03u.shbe"' in atlas_pages
assert "stronghold_baked_atlas_count_pages(" in main
print("PASS: Xbox runtime uses SHBE images; bounded atlas-page discovery; GM1/TGX decoders excluded")

assert "../game/mission_text_runtime.c" in runtime_sources
assert "../game/text_encoding.c" in runtime_sources
mission_runtime = Path("game/mission_text_runtime.c").read_text(encoding="utf-8")
assert "stronghold_mission_text_get_utf8" in mission_runtime
assert "stronghold_mission_text_close(&mission_text_runtime)" in main
assert "stronghold_asset_probe(&locale_runtime, &mission_text_runtime)" in main

assert "stronghold_mission_text_first_nonempty_record" in Path("xbox360/main.c").read_text(encoding="utf-8")
assert "mission_text_display" in Path("xbox360/main.c").read_text(encoding="utf-8")

main_menu_source = Path("game/main_menu_text.c").read_text(encoding="utf-8")
main_menu_header = Path("game/main_menu_text.h").read_text(encoding="utf-8")
assert "../game/main_menu_text.c" in runtime_sources
assert "stronghold_main_menu_text_key" in main_menu_source
assert "stronghold_main_menu_text_get_utf8" in main_menu_source
assert "STRONGHOLD_MAIN_MENU_ITEM_COUNT" in main_menu_header
assert "RU_MAIN_MENU_BINDINGS=%u/%u" in main
assert "MAIN MENU EXIT: %s" in main
assert "MAIN MENU SETTINGS: %s" in main
assert "main_menu_labels" in main
dialog_source = Path("game/dialog_text.c").read_text(encoding="utf-8")
dialog_header = Path("game/dialog_text.h").read_text(encoding="utf-8")
assert "../game/dialog_text.c" in runtime_sources
assert "stronghold_dialog_text_get_utf8" in dialog_source
assert "stronghold_military_mission_name_get_utf8" in dialog_source
assert "stronghold_economic_mission_name_get_utf8" in dialog_source
assert "RU_ECONOMIC_MISSION_NAMES=%u/5" in main
assert "STRONGHOLD_DIALOG_TEXT_COUNT" in dialog_header
assert "RU_MILITARY_MISSION_NAMES=%u/21" in main

assert "../game/campaign_text.c" in runtime_sources
campaign_source = Path("game/campaign_text.c").read_text(encoding="utf-8")
assert "stronghold_campaign_text_resolve_section" in campaign_source
assert "stronghold_campaign_text_get_utf8" in campaign_source
assert "CAMPAIGN 01 BRIEF: %s" in main
assert "STRONGHOLD_CAMPAIGN_MILITARY, 1u" in main
