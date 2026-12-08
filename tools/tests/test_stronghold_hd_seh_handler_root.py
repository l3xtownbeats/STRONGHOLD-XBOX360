#!/usr/bin/env python3
"""Verify the exact HD 1.11 SEH handler registered by the CRT frame at 0x0053F384."""
from __future__ import annotations
import argparse
import hashlib
import json
import struct
from pathlib import Path

EXPECTED_SIZE = 2_787_616
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
IMAGE_BASE = 0x00400000
REGISTRATION_VA = 0x0053F384
HANDLER_VA = 0x0053F3E0
INSTALL_FS_HEAD_VA = 0x0053F3C2
REGISTRATION_BYTES = bytes.fromhex("68e0f3530064ff3500000000")
INSTALL_FS_HEAD_BYTES = bytes.fromhex("64a300000000")
HANDLER_PROLOGUE_BYTES = bytes.fromhex("83ec14538b5c242055568b7308")

def parse_pe(data: bytes):
    if len(data) < 0x100 or data[:2] != b"MZ":
        raise ValueError("not a PE image")
    peoff = struct.unpack_from("<I", data, 0x3C)[0]
    if data[peoff:peoff+4] != b"PE\0\0":
        raise ValueError("invalid PE signature")
    machine, nsects, _, _, _, opt_size, _ = struct.unpack_from("<HHIIIHH", data, peoff+4)
    opt = peoff + 24
    if machine != 0x14C or struct.unpack_from("<H", data, opt)[0] != 0x10B:
        raise ValueError("expected PE32/i386")
    image_base = struct.unpack_from("<I", data, opt+28)[0]
    size_headers = struct.unpack_from("<I", data, opt+60)[0]
    sec_off = opt + opt_size
    sections = []
    for i in range(nsects):
        off = sec_off + i*40
        name = data[off:off+8].split(b"\0",1)[0].decode("ascii","replace")
        vsize, rva, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off+8)
        sections.append((name, rva, max(vsize,raw_size), raw_size, raw_ptr))
    return image_base, size_headers, sections

def va_to_offset(va: int, size: int, data_len: int, image_base: int, size_headers: int, sections):
    rva = va - image_base
    if rva < 0:
        return None
    if rva < size_headers and rva + size <= size_headers and rva + size <= data_len:
        return rva
    for name, sec_rva, extent, raw_size, raw_ptr in sections:
        if sec_rva <= rva and rva + size <= sec_rva + extent:
            off = raw_ptr + rva - sec_rva
            if rva - sec_rva + size <= raw_size and off + size <= data_len:
                return off
    return None

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", type=Path, required=True)
    args = ap.parse_args()
    data = args.exe.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != EXPECTED_SIZE or digest != EXPECTED_SHA256:
        raise SystemExit(f"SEH_ROOT_FAIL: wrong PE identity bytes={len(data)} sha256={digest}")
    image_base, size_headers, sections = parse_pe(data)
    checks = [
        ("handler_registration", REGISTRATION_VA, REGISTRATION_BYTES),
        ("install_fs_head", INSTALL_FS_HEAD_VA, INSTALL_FS_HEAD_BYTES),
        ("handler_prologue", HANDLER_VA, HANDLER_PROLOGUE_BYTES),
    ]
    for label, va, expected in checks:
        off = va_to_offset(va, len(expected), len(data), image_base, size_headers, sections)
        if off is None or data[off:off+len(expected)] != expected:
            got = "" if off is None else data[off:off+len(expected)].hex()
            raise SystemExit(f"SEH_ROOT_FAIL: {label} mismatch at 0x{va:08X}; got={got}")
    handler_section = next((name for name,rva,extent,raw_size,raw_ptr in sections
                            if rva <= HANDLER_VA-image_base < rva+extent), None)
    if handler_section != ".text":
        raise SystemExit(f"SEH_ROOT_FAIL: handler not in .text (section={handler_section})")
    print(json.dumps({
        "status":"PASS",
        "source_sha256":digest,
        "registration_va":f"0x{REGISTRATION_VA:08X}",
        "registered_handler_va":f"0x{HANDLER_VA:08X}",
        "handler_section":handler_section,
        "evidence":[
            "PUSH 0x0053F3E0",
            "PUSH DWORD PTR FS:[0]",
            "MOV DWORD PTR FS:[0],EAX",
            "handler entry prologue matches locked PE bytes"
        ]
    }, sort_keys=True))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
