#!/usr/bin/env python3
"""Verify the pinned XAM crash-filter import is added exactly once."""
from __future__ import annotations

import sys
from pathlib import Path

sys.path.insert(0, str(Path("tools/release").resolve()))
from patch_xsdk_retail import patch_import_catalogue  # noqa: E402

BASE = (
    "# import catalog fixture\n"
    "xboxkrnl.exe  0x003  DbgPrint\n"
    "xam.xex       0x191  XamInputGetState\n"
)

patched = patch_import_catalogue(BASE)
assert patched.count("xam.xex 0x7D4 SetUnhandledExceptionFilter") == 1
assert patched.endswith("xam.xex 0x7D4 SetUnhandledExceptionFilter\\n")
assert not patched.endswith("\\\\n")
assert "\\\\n" not in patched
assert patch_import_catalogue(patched) == patched
no_final_newline = patch_import_catalogue("xam.xex 0x191 XamInputGetState")
assert no_final_newline.splitlines()[-1] == "xam.xex 0x7D4 SetUnhandledExceptionFilter"
assert no_final_newline.count("\\\\n") == 0

try:
    patch_import_catalogue(BASE + "xam.xex 0x7D4 OtherExport\n")
except ValueError as error:
    assert "already assigned" in str(error)
else:
    raise AssertionError("conflicting XAM ordinal accepted")

try:
    patch_import_catalogue(BASE + "xboxkrnl.exe 0x7D4 SetUnhandledExceptionFilter\n")
except ValueError as error:
    assert "conflicts" in str(error)
else:
    raise AssertionError("same import name from wrong library accepted")

try:
    patch_import_catalogue(
        BASE + "xam.xex 0x7D4 SetUnhandledExceptionFilter\n"
        "xam.xex 0x7D4 SetUnhandledExceptionFilter\n"
    )
except ValueError as error:
    assert "duplicate" in str(error)
else:
    raise AssertionError("duplicate XAM import accepted")

print("PASS: XAM SetUnhandledExceptionFilter ordinal 0x7D4 is pinned and collision-checked")
