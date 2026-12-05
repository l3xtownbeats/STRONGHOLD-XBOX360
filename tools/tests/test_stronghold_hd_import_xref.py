#!/usr/bin/env python3
"""Synthetic regression tests for exact PE32 import-table IAT xref parsing."""
from __future__ import annotations

import hashlib
import tempfile
import unittest
from pathlib import Path

from stronghold_hd_import_xref import (
    audit_imports,
    parse_direct_callers,
    parse_import_table,
    parse_iat_references,
    parse_instruction_context,
    verify_locked_input,
)

IMPORTS = """\
ImageBase\t\t00400000
The Import Tables (interpreted .rdata section contents)
 vma:            Hint    Time      Forward  DLL       First
                 Table   Stamp     Chain    Name      Thunk
 00152114\t00164520 00000000 00000000 001646c0 00152190

\tDLL Name: KERNEL32.dll
\tvma:     Ordinal  Hint  Member-Name  Bound-To
\t00152114  <none>  02d7 RtlUnwind
\t0015211c  <none>  02a7 RaiseException
 00152230\t001645c0 00000000 00000000 001646ce 00152230
\tDLL Name: WSOCK32.dll
\tvma:     Ordinal  Hint  Member-Name  Bound-To
\t00152230     52  <none> <none>
"""

DISASSEMBLY = """\
00401000 <.text>:
  00401000:\t64 a1 00 00 00 00 \tmov eax,fs:0x0
  00401002:\tff 15 14 21 55 00 \tcall   DWORD PTR ds:0x552114
  00401006:\tff 25 1c 21 55 00 \tjmp    DWORD PTR ds:0x55211c
  0040100c:\t8b 0d 1c 21 55 00 \tmov    ecx,DWORD PTR ds:0x55211c
  00401012:\tff 15 20 21 55 00 \tcall   DWORD PTR ds:0x552120
  00401018:\te8 d9 00 00 00 \tcall   0x004010f6
  004010f6:\tff 25 14 21 55 00 \tjmp    DWORD PTR ds:0x552114
  0040101d:\te8 d4 00 00 00 \tcall   0x004010f6
"""


class ImportXrefTests(unittest.TestCase):
    def test_import_rows_are_assigned_to_the_current_dll(self) -> None:
        image_base, slots = parse_import_table(IMPORTS)
        self.assertEqual(image_base, 0x00400000)
        self.assertEqual(
            [(slot.module, slot.name, slot.iat_rva, slot.iat_va) for slot in slots],
            [
                ("KERNEL32.dll", "RtlUnwind", 0x00152114, 0x00552114),
                ("KERNEL32.dll", "RaiseException", 0x0015211C, 0x0055211C),
            ],
        )

    def test_xref_parser_distinguishes_calls_tail_jumps_and_loads(self) -> None:
        unwind = parse_iat_references(DISASSEMBLY, 0x00552114)
        self.assertEqual(len(unwind), 2)
        self.assertEqual([item.mnemonic for item in unwind], ["call", "jmp"])
        self.assertEqual(unwind[0].reference_kind, "indirect_call_through_iat")
        self.assertEqual(unwind[1].reference_kind, "tail_jump_through_iat")
        raise_refs = parse_iat_references(DISASSEMBLY, 0x0055211C)
        self.assertEqual(len(raise_refs), 2)
        self.assertEqual([item.mnemonic for item in raise_refs], ["jmp", "mov"])
        self.assertEqual(raise_refs[0].reference_kind, "tail_jump_through_iat")
        self.assertEqual(
            raise_refs[1].reference_kind,
            "function_pointer_or_other_iat_load",
        )

    def test_audit_reports_exact_target_imports_and_sites(self) -> None:
        report = audit_imports(IMPORTS, DISASSEMBLY)
        self.assertEqual(report["image_base"], "0x00400000")
        self.assertIsNone(report["input_sha256"])
        self.assertEqual(report["fs_zero_reference_instruction_count"], 1)
        imported = {entry["name"]: entry for entry in report["imports"]}
        self.assertEqual(imported["RaiseException"]["iat_va"], "0x0055211C")
        self.assertEqual(imported["RaiseException"]["iat_reference_count"], 2)
        self.assertEqual(imported["RtlUnwind"]["iat_va"], "0x00552114")
        self.assertEqual(imported["RtlUnwind"]["iat_reference_count"], 2)
        self.assertEqual(imported["RtlUnwind"]["thunk_direct_call_count"], 2)
        self.assertEqual(
            [site["address"] for site in imported["RtlUnwind"]["thunk_direct_callers"]],
            ["0x00401018", "0x0040101D"],
        )

    def test_instruction_context_is_bounded_and_marks_the_exact_site(self) -> None:
        windows = parse_instruction_context(
            DISASSEMBLY, [0x00401002], radius=1
        )
        self.assertEqual(len(windows), 1)
        self.assertEqual(windows[0]["site_address"], "0x00401002")
        instructions = windows[0]["instructions"]
        self.assertEqual(
            [item["address"] for item in instructions],
            ["0x00401000", "0x00401002", "0x00401006"],
        )
        self.assertEqual(
            [item["is_site"] for item in instructions],
            [False, True, False],
        )

    def test_direct_callers_are_found_only_for_the_exact_thunk(self) -> None:
        callers = parse_direct_callers(DISASSEMBLY, 0x004010F6)
        self.assertEqual([site.address for site in callers], [0x00401018, 0x0040101D])
        self.assertTrue(
            all(
                site.reference_kind == "direct_call_to_import_thunk"
                for site in callers
            )
        )

    def test_locked_input_hash_is_enforced(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "Stronghold.exe"
            path.write_bytes(b"locked test fixture")
            expected = hashlib.sha256(path.read_bytes()).hexdigest()
            self.assertEqual(verify_locked_input(path, expected), expected)
            with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
                verify_locked_input(path)

    def test_missing_import_slot_fails_closed(self) -> None:
        broken = IMPORTS.replace("RaiseException", "<none>")
        with self.assertRaisesRegex(ValueError, "RaiseException"):
            audit_imports(broken, DISASSEMBLY)

    def test_missing_static_xref_is_not_silently_accepted(self) -> None:
        with self.assertRaisesRegex(ValueError, "RtlUnwind"):
            audit_imports(IMPORTS, DISASSEMBLY.replace("0x552114", "0x552118"))


if __name__ == "__main__":
    unittest.main()
