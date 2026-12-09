#!/usr/bin/env python3
"""Unsupported dispatch must not be mistaken for a normal process exit."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]


def macro_value(path: str, name: str) -> int:
    source = (ROOT / path).read_text(encoding="utf-8")
    match = re.search(
        rf"^#define\\s+{re.escape(name)}\\s+UINT32_C\\(0x([0-9A-Fa-f]+)\\)",
        source,
        re.MULTILINE,
    )
    assert match, f"missing status definition: {name}"
    return int(match.group(1), 16)


def main() -> None:
    unsupported = macro_value(
        "xbox360/recomp_cpu.h", "STRONGHOLD_X86_STATUS_UNSUPPORTED"
    )
    process_exit = macro_value(
        "xbox360/win32_hle.h", "STRONGHOLD_WIN32_STATUS_PROCESS_EXIT"
    )
    access_violation = macro_value(
        "xbox360/recomp_cpu.h", "STRONGHOLD_X86_STATUS_ACCESS_VIOLATION"
    )

    assert unsupported != process_exit, (
        "unresolved dispatch must not be classified as a normal process exit"
    )
    assert unsupported != access_violation
    assert process_exit != access_violation

    dispatch = (ROOT / "xbox360/recomp_dispatch.c").read_text(encoding="utf-8")
    bootstrap = (ROOT / "xbox360/pe32_bootstrap.c").read_text(encoding="utf-8")
    assert "cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;" in dispatch
    assert "bootstrap->cpu.exception_code ==" in bootstrap
    assert "STRONGHOLD_WIN32_STATUS_PROCESS_EXIT" in bootstrap

    print(
        "PASS: unsupported dispatch, process exit, and access violation "
        "use distinct status codes"
    )


if __name__ == "__main__":
    main()
