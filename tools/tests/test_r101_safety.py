#!/usr/bin/env python3
from pathlib import Path
import tempfile
import subprocess
import sys

scanner = Path("tools/release/scan_console_safety.py").resolve()

with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    source = root / "runtime"
    source.mkdir()
    readme = root / "README.md"
    readme.write_text(
        "The port does not access NAND: neither reading nor writing.\n",
        encoding="utf-8",
    )
    clean = source / "clean.c"
    clean.write_text("void title_main(void) {}\n", encoding="utf-8")
    subprocess.run(
        [sys.executable, str(scanner), "--source-root", str(source),
         "--readme", str(readme)],
        check=True,
    )

    clean.write_text("void bad(void) { XeKeysGetKey(0); }\n", encoding="utf-8")
    failed = subprocess.run(
        [sys.executable, str(scanner), "--source-root", str(source),
         "--readme", str(readme)],
        capture_output=True,
        text=True,
    )
    assert failed.returncode == 1
    assert "XeKeys" in failed.stderr

    clean.write_text('const char *p = "flash:";\n', encoding="utf-8")
    failed = subprocess.run(
        [sys.executable, str(scanner), "--source-root", str(source),
         "--readme", str(readme)],
        capture_output=True,
        text=True,
    )
    assert failed.returncode == 1
    assert "device path" in failed.stderr

print("PASS: R101 rejects XeKeys calls and NAND/flash paths")
