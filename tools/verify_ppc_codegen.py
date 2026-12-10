#!/usr/bin/env python3
"""Verify that the local Clang can emit a big-endian 32-bit PowerPC object.

This is a compiler-backend smoke test only. It does not validate Xenon-specific
instructions, the Xbox 360 ABI, XEX linking, or game/runtime compatibility.
"""
from __future__ import annotations

import argparse
import json
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path


SOURCE = r"""
#include <stdint.h>

uint32_t stronghold_ppc_probe(uint32_t a, uint32_t b) {
    uint32_t value = (a << 3) ^ (b + 0x360u);
    return value < 0x10000u ? value : (value >> 5);
}
"""


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clang", default="clang", help="Clang executable (default: clang on PATH)")
    args = parser.parse_args()

    clang = shutil.which(args.clang) or (args.clang if Path(args.clang).is_file() else None)
    if not clang:
        raise SystemExit(f"Clang not found: {args.clang}")

    with tempfile.TemporaryDirectory(prefix="stronghold-ppc-probe-") as directory:
        root = Path(directory)
        source = root / "probe.c"
        output = root / "probe.o"
        source.write_text(SOURCE, encoding="utf-8")

        command = [
            clang,
            "--target=powerpc-unknown-elf",
            "-mcpu=970",
            "-mbig-endian",
            "-m32",
            "-O2",
            "-ffreestanding",
            "-fno-stack-protector",
            "-c",
            str(source),
            "-o",
            str(output),
        ]
        completed = subprocess.run(command, capture_output=True, text=True, check=False)
        if completed.returncode != 0:
            raise SystemExit(
                "PowerPC cross-compilation failed:\n"
                + completed.stdout
                + completed.stderr
            )

        obj = output.read_bytes()
        if len(obj) < 20 or obj[:4] != b"\x7fELF":
            raise SystemExit("Clang did not produce an ELF object")
        elf_class = obj[4]
        elf_data = obj[5]
        machine = struct.unpack_from(">H" if elf_data == 2 else "<H", obj, 18)[0]
        if (elf_class, elf_data, machine) != (1, 2, 20):
            raise SystemExit(
                f"Unexpected ELF target: class={elf_class}, data={elf_data}, e_machine={machine}"
            )

        print(json.dumps({
            "status": "PASS",
            "target": "powerpc-unknown-elf",
            "cpu_baseline": "970",
            "object_format": "ELF32",
            "endianness": "big",
            "elf_machine": "EM_PPC (20)",
            "object_bytes": len(obj),
            "limitation": (
                "PPC32 big-endian backend only; not Xenon/VMX128 validation, "
                "Xbox 360 ABI validation, XEX linking, or console execution"
            ),
        }, indent=2))


if __name__ == "__main__":
    main()
