#!/usr/bin/env python3
"""Verify the locked PE32 memmove short-copy jump table from objdump bytes."""
from __future__ import annotations

import re
import sys
from pathlib import Path


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: test_stronghold_memmove_jump_table_disassembly.py <objdump-log>")
    text = Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")
    image_bytes: dict[int, int] = {}

    # objdump decodes the table as instructions, so rebuild the byte stream
    # from address-prefixed byte columns rather than trusting its mnemonics.
    line_re = re.compile(r"^\s*([0-9a-f]{6,8}):\s*((?:[0-9a-f]{2}\s+)+)", re.IGNORECASE)
    for line in text.splitlines():
        match = line_re.match(line)
        if not match:
            continue
        address = int(match.group(1), 16)
        values = re.findall(r"[0-9a-f]{2}", match.group(2), re.IGNORECASE)
        for offset, value in enumerate(values):
            va = address + offset
            byte = int(value, 16)
            if va in image_bytes:
                assert image_bytes[va] == byte, (hex(va), image_bytes[va], byte)
            image_bytes[va] = byte

    def bytes_at(address: int, size: int) -> bytes:
        missing = [hex(va) for va in range(address, address + size) if va not in image_bytes]
        assert not missing, ("missing PE32 disassembly bytes", missing)
        return bytes(image_bytes[va] for va in range(address, address + size))

    assert bytes_at(0x005369FB, 3) == bytes.fromhex("83 e9 04")  # sub ecx,4
    assert bytes_at(0x005369FE, 2) == bytes.fromhex("72 0c")     # jb 0x536a0c
    assert bytes_at(0x00536A0C, 7) == bytes.fromhex("ff 24 8d 14 6b 53 00")

    table = bytes_at(0x00536B04, 16)
    targets = [int.from_bytes(table[i:i + 4], "little") for i in range(0, 16, 4)]
    expected = [0x00536B14, 0x00536B1C, 0x00536B28, 0x00536B3C]
    assert targets == expected, ([hex(x) for x in targets], [hex(x) for x in expected])

    print("STRONGHOLD_MEMMOVE_NEGATIVE_JUMPTABLE=PASS", " ".join(hex(x) for x in targets))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
