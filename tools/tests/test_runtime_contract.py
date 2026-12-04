#!/usr/bin/env python3
from pathlib import Path
import tempfile
import subprocess
import sys

scanner = Path("tools/release/scan_runtime_contract.py").resolve()
cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
main = Path("xbox360/main.c").read_text(encoding="utf-8")
localization = Path("game/localization.c").read_text(encoding="utf-8")
asset_probe = Path("xbox360/asset_probe.c").read_text(encoding="utf-8")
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
assert "mlb_reader.c" in runtime_sources
assert "tex_reader.c" in runtime_sources
assert "stronghold_mlb_open(" in asset_probe
assert "stronghold_mlb_get_record(" in asset_probe
assert "stronghold_tex_open(" in asset_probe
assert "stronghold_tex_get_record(" in asset_probe
assert "stronghold_tex_record_has_cyrillic(" in asset_probe
assert "stronghold_platform_read_file(" not in asset_probe
assert "MAX_TEX_FILE_BYTES = 512 * 1024" in asset_probe
assert "ASSET_TEX_SUMMARY" in asset_probe
assert "tex_cyrillic_strings" in asset_probe
assert "STRONGHOLD_TEX_MAIN_MENU" in main
assert "STRONGHOLD_TEX_MAIN_MENU, 5u" in asset_probe
assert "T_MAIN_MENU record 5" in asset_probe
assert "localization->audit.tex_cyrillic_records" in main
assert "localization->audit.mlb_cyrillic_records" in main
assert "stronghold_localization_get_first_russian_tex_utf8(" in main
assert "stronghold_localization_get_first_russian_mlb_utf8(" in main
assert "stronghold_localization_find_russian_mlb_utf8(" in localization
assert "mlb_cursor_select(" in main
assert "mlb_cursor_step(" in main
assert main.index("bool browsing_mlb = false;") < main.index("build_overlay(overlay")
assert "StrongholdMlbCursor" in main
assert "HD_RUSSIAN_MLB_CURSOR record=%u" in main
assert "HD_RUSSIAN_BROWSER_SOURCE=%s" in main
assert "RB+Y: SH.TEX / MLB" in main
assert "RB+D-PAD: НАВИГАЦИЯ" in main
assert "localization_y_down" in main
assert "stronghold_localization_find_russian_tex_utf8(" in main
assert "complete = stronghold_localization_get_tex_utf8(" in main
assert "sizeof(selected_text) - 4u" in main
assert 'memcpy(selected_text + used, "\\xE2\\x80\\xA6"' in main
assert "The converter writes only complete UTF-8 code points" in localization
assert "if (!complete && output[0] == '\\0')" in localization
assert "const bool complete = mlb_record_to_utf8(" in localization
assert "stronghold_localization_find_russian_mlb_utf8(" in localization
assert "localization_cursor_step_section(" in main
assert "localization_cursor_step_record(" in main
assert "RB+D-PAD: НАВИГАЦИЯ" in main
assert "0x0200u | 0x0004u" in main
assert "0x0200u | 0x0008u" in main
assert "0x0200u | 0x0001u" in main
assert "0x0200u | 0x0002u" in main
assert "russian_ui_text_found" in asset_probe
assert "russian_mission_text_found" in asset_probe
assert "РУССКАЯ ЛОКАЛИЗАЦИЯ" in main
assert "МЕНЮ ВЫХОД: %s" in main
assert "ТИТРЫ: %s" in main
assert "ОБУЧЕНИЕ: %s" in main
assert "БОЙ: %s" in main
assert "ЭКОНОМИКА: %s" in main
assert "РЕДАКТОР: %s" in main
assert "ЗАГРУЗКА: %s" in main
assert "НАСТРОЙКИ: %s" in main
assert "stronghold_main_menu_text_get_utf8(" in main
assert "STRONGHOLD_MAIN_MENU_ITEM_COUNT" in main
assert "StrongholdMainMenuItem main_menu_focus" in main
assert main.index("StrongholdMainMenuItem main_menu_focus") < main.index("build_overlay(overlay")
assert "LB+ВВЕРХ/ВНИЗ: ФОКУС МЕНЮ" in main
assert "LB+A: ЗАПРОС ВЫБОРА" in main
assert "menu_focus_up_pressed" in main
assert "menu_focus_down_pressed" in main
assert "stronghold_main_menu_focus_step(" in main
assert "MAIN_MENU_ACTION_REQUESTED item=%u" in main
assert "main_menu_labels[(unsigned)focused_menu_item]" in main
assert "ЗДАНИЯ: %s" in main
assert "ЮНИТЫ: %s" in main
assert "ЭКРАН: %s (%ux%u)" in main
assert "stronghold_runtime_localization_open(" in main
assert "stronghold_runtime_localization_close(" in main
assert "STRONGHOLD_TEX_BUILDINGS" in main
assert "STRONGHOLD_TEX_UNIT_TYPES" in main
assert "localization_runtime.c" in runtime_sources
assert "../game/localization.c" in runtime_sources
assert "../game/campaign_text.c" in runtime_sources
assert "../game/main_menu_text.c" in runtime_sources
assert '#include "../game/campaign_text.h"' in main
campaign_text = Path("game/campaign_text.c").read_text(encoding="utf-8")
assert "stronghold_campaign_text_resolve_section(" in campaign_text
assert "stronghold_campaign_text_get_preview_utf8(" in main
assert "КАМП.1 БРИФ: %s" in main
assert "ЦЕЛЬ: %s" in main
assert "ПОДСКАЗКА: %s" in main
assert "tex_empty_strings" in asset_probe
assert "for (uint32_t i = 0u; valid && i < entries; ++i)" not in asset_probe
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

# Optional HD art is loaded from the exact game:/data/bake paths and can be
# cycled while retaining only one replacement image texture at a time.
# The 1920x1080 SHBE variant must stay under the whole-file XEX read cap.
assert "MAX_BAKED_IMAGE_FILE_BYTES = 8 * 1024 * 1024" in main
assert 16 + 8 + (1920 * 1080 * 4) < 8 * 1024 * 1024

for name in (
    "sh1-background-720p.shbe",
    "startup-screen-hd.shbe",
    "frontend-background-720p.shbe",
    "frontend-main.shbe",
    "frontend-loading-hd.shbe",
    "frontend-main-alt-hd.shbe",
    "interface-buttons-extra-atlas.shbe",
    "victory-military-small-hd.shbe",
    "victory-banquet-hd.shbe",
    "de-campaign-map-1080p.shbe",
    "de-siege-trail-map-1080p.shbe",
    "de-siege-trail-map2-1080p.shbe",
    "de-victory-military-small-1080p.shbe",
    "de-victory-banquet-1080p.shbe",
    "de-firefly-logo-1080p.shbe",
    "de-stronghold-sh-logo-720p.shbe",
):
    assert f'"game:/data/bake/{name}"' in main, f"missing HD artwork runtime path: {name}"
assert "load_adjacent_startup_image(" in main
assert "HD_VISUAL_SELECTED index=%u path=%s" in main
assert "LB+B: ПРЕДЫДУЩИЙ" in main
assert "atlas_previous_pressed" in main
assert "release_image(&image);" in main
print("PASS: Xbox runtime uses SHBE images; optional HD art cycling; bounded atlas pages; GM1/TGX decoders excluded")
