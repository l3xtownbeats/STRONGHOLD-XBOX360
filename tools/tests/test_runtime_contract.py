#!/usr/bin/env python3
from pathlib import Path
import tempfile
import subprocess
import sys

scanner = Path("tools/release/scan_runtime_contract.py").resolve()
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

print("PASS: runtime contract rejects POSIX file APIs and double")
