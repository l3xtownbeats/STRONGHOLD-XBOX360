#!/usr/bin/env python3
"""Unsupported dispatch must not be mistaken for a normal process exit."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def macro_value(path: str, name: str) -> int:
    source = (ROOT / path).read_text(encoding="utf-8")
    prefix = f"#define {name} "
    for line in source.splitlines():
        if line.startswith(prefix):
            value = line.split("UINT32_C(", 1)[1].split(")", 1)[0]
            return int(value, 16)
    raise AssertionError(f"missing status definition: {name}")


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
    clock_unavailable = macro_value(
        "xbox360/win32_hle.h", "STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE"
    )

    assert unsupported != process_exit, (
        "unresolved dispatch must not be classified as a normal process exit"
    )
    assert unsupported != access_violation
    assert process_exit != access_violation
    assert unsupported != clock_unavailable, (
        "unsupported dispatch must not collide with the clock-unavailable status"
    )
    assert process_exit != clock_unavailable
    assert access_violation != clock_unavailable

    dispatch = (ROOT / "xbox360/recomp_dispatch.c").read_text(encoding="utf-8")
    bootstrap = (ROOT / "xbox360/pe32_bootstrap.c").read_text(encoding="utf-8")
    assert "cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;" in dispatch
    assert "bootstrap->cpu.exception_code ==" in bootstrap
    assert "STRONGHOLD_WIN32_STATUS_PROCESS_EXIT" in bootstrap

    print(
        "PASS: unsupported dispatch, process exit, access violation, and "
        "clock-unavailable statuses are pairwise distinct"
    )


if __name__ == "__main__":
    main()
