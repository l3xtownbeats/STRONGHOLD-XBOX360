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
# The retail runtime now decodes original GM1 resources; gm1_decode.c delegates
# packed TGX collection decoding to tgx_decode.c. SHBE remains the baked-atlas
# fallback, not the only permitted asset path.
assert "gm1_decode.c" in runtime_sources
assert "tgx_decode.c" in runtime_sources
assert "shbe_decode.c" in runtime_sources
assert "stronghold_gm1_decode_tiles(" in main
assert "stronghold_gm1_decode_tile_collections(" in main
assert "stronghold_gm1_decode_image(" in main
assert "load_runtime_gm1_tileset(" in main
assert "audit_runtime_gm1_registry();" in main
assert "stronghold_tgx_decode_" not in main, "TGX decode remains encapsulated by the GM1 decoder"
assert "stronghold_shbe_decode_rgba8(" in main
assert "static void append_overlay_text(" in main
assert "append_overlay_text(buffer, buffer_size, runtime_ru_menu_line);" in main
assert "append_overlay_text(buffer, buffer_size, runtime_ru_mission_line);" in main
assert '"%s\\n"' not in main[main.index("static void build_overlay("):main.index("static bool upload_rgba_image(")], "localized overlay strings must use bounded appends"
assert "#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)" in main[main.rfind("runtime_map_world = (StrongholdMapWorld){ 0 };") - 160:main.rfind("runtime_map_world = (StrongholdMapWorld){ 0 };")], "K2/K3 must not reset an undeclared runtime_map_world"
assert "half_tile_milli=%u,%u" in main
assert "result.half_tile_width * 1000.0f" in main
assert "result.half_tile_height * 1000.0f" in main
assert "%0.3f" not in main
assert "game:/GameData/bake/" in main
# Crash handling must not depend on opening device:/storage.
entrypoint = main[main.index("int main(void)"):]
assert entrypoint.index("SetUnhandledExceptionFilter(runtime_unhandled_exception_filter)") < entrypoint.index("runtime_fault_log_open()")
assert "crash handler registered; persistent crash log unavailable" in entrypoint
assert "STRONGHOLD_BAKED_ATLAS_MAX_PAGES = 16" in atlas_pages_header
assert '"game:/data/bake/tile_land8-atlas-%03u.shbe"' in atlas_pages
assert "stronghold_baked_atlas_count_pages(" in main
print("PASS: Xbox runtime has live GM1/TGX decode plus SHBE atlas fallback and bounded page discovery")
