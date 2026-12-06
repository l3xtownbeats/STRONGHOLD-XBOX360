#!/usr/bin/env python3
"""Regression tests for the pinned XSDK import-catalogue patch."""
from __future__ import annotations

import importlib.util
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "patch_xsdk_retail.py"
SPEC = importlib.util.spec_from_file_location("patch_xsdk_retail", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def expect_rejected(source: str) -> None:
    try:
        MODULE.patch_import_catalogue(source)
    except ValueError:
        return
    raise AssertionError(f"conflicting import catalogue unexpectedly accepted: {source!r}")


def main() -> None:
    original = "# pinned XSDK imports\nkernel.exe 0x0001 CloseHandle\n"
    patched = MODULE.patch_import_catalogue(original)
    expected = original + "xam.xex 0x7D4 SetUnhandledExceptionFilter\n"
    assert patched == expected
    assert MODULE.patch_import_catalogue(patched) == patched

    already_present = (
        "kernel.exe 0x0001 CloseHandle\n"
        "xam.xex 0x7D4 SetUnhandledExceptionFilter\n"
    )
    assert MODULE.patch_import_catalogue(already_present) == already_present

    expect_rejected("xam.xex 0x7D4 DifferentExport\n")
    expect_rejected("kernel.exe 0x7D4 SetUnhandledExceptionFilter\n")
    expect_rejected(
        "xam.xex 0x7D4 SetUnhandledExceptionFilter\n"
        "xam.xex 0x7D4 SetUnhandledExceptionFilter\n"
    )

    print("PASS: XSDK import patch appends XAM ordinal 0x7D4 once and rejects collisions")


if __name__ == "__main__":
    main()
