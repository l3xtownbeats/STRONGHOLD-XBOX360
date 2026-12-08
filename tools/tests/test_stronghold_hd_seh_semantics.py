#!/usr/bin/env python3
"""Synthetic regression tests for the locked Stronghold HD SEH audit."""
from __future__ import annotations
import struct
import unittest
from stronghold_hd_seh_semantics import (
    EXPECTED, IMAGE_BASE, SCOPE_DWORDS, SCOPE_TEMPLATE_VA,
    audit_disassembly, parse_disassembly, parse_pe, read_rva,
)

def fixture_disassembly():
    return "\n".join(
        f"  {address:08x}:\t90\t{instruction}"
        for address, instruction in sorted(EXPECTED.items())
    )

class SehAuditTests(unittest.TestCase):
    def test_exact_exception_handler_and_unwind_evidence(self):
        report = audit_disassembly(
            fixture_disassembly(), struct.pack("<8I", *SCOPE_DWORDS)
        )
        self.assertEqual(len(report["raise_exception"]), 2)
        self.assertEqual(len(report["handlers"]), 2)
        self.assertEqual([x["scope_entry_stride"] for x in report["handlers"]], [12, 12])
        self.assertEqual([x["scope_entry_bias"] for x in report["handlers"]], [16, 0])
        self.assertEqual(len(report["rtl_unwind"]), 3)
        self.assertEqual(report["template_va"], "0x0055C314")
        self.assertIn("4th standard handler parameter", report["handlers"][0]["dispatcher_context_parameter"])
        self.assertIn("candidate pointer to the helper's registered stack record", report["handlers"][1]["additional_stack_slot"])
        self.assertIn("producer at the system dispatcher boundary remains unverified", report["handlers"][1]["additional_stack_slot"])
        self.assertEqual(report["handlers"][0]["scope_info_source"], "[record+0x14]")
        self.assertEqual(report["handlers"][1]["scope_info_source"], "[context+0x24]")
        self.assertEqual(
            report["handlers"][0]["entry_fields"]["+4"],
            "FilterFunc; nonzero skips termination callback",
        )
        self.assertEqual(
            report["handlers"][0]["entry_fields"]["+8"],
            "union HandlerAddress / FinallyFunc; invoked when FilterFunc is null",
        )
        self.assertIn("EH4-style", report["handlers"][0]["scope_table_candidate"])
        self.assertIn("direct pointer", report["handlers"][1]["scope_table_candidate"])
        self.assertEqual(
            report["handlers"][0]["observed_return_dispositions"]["3"],
            "ExceptionCollidedUnwind",
        )
        self.assertEqual(
            report["handlers"][1]["exception_flags_test"],
            "0x6 (UNWINDING | EXIT_UNWIND)",
        )


    def test_template_bytes_are_locked(self):
        template = bytearray(struct.pack("<8I", *SCOPE_DWORDS))
        template[0] ^= 1
        with self.assertRaisesRegex(ValueError, "template"):
            audit_disassembly(fixture_disassembly(), bytes(template))

    def test_changed_handler_or_unwind_instruction_fails(self):
        text = fixture_disassembly().replace(
            "call 0x54e296", "call 0x54e297", 1
        )
        with self.assertRaisesRegex(ValueError, "instruction mismatch"):
            audit_disassembly(text, struct.pack("<8I", *SCOPE_DWORDS))

    def test_pe32_rva_mapping_is_bounded(self):
        data = bytearray(0x800)
        data[:2] = b"MZ"
        struct.pack_into("<I", data, 0x3C, 0x80)
        data[0x80:0x84] = b"PE\0\0"
        struct.pack_into("<H", data, 0x84, 0x014C)
        struct.pack_into("<H", data, 0x86, 1)
        struct.pack_into("<H", data, 0x94, 224)
        opt = 0x98
        struct.pack_into("<H", data, opt, 0x10B)
        struct.pack_into("<I", data, opt + 28, IMAGE_BASE)
        section = opt + 224
        data[section:section+8] = b".rdata\0\0"
        struct.pack_into("<IIII", data, section+8, 0x300, 0x1000, 0x200, 0x200)
        data[0x200:0x204] = b"TEST"
        base, sections = parse_pe(bytes(data))
        self.assertEqual(base, IMAGE_BASE)
        self.assertEqual(read_rva(bytes(data), sections, 0x1000, 4), b"TEST")
        with self.assertRaisesRegex(ValueError, "raw-backed"):
            read_rva(bytes(data), sections, 0x11FF, 2)

    def test_address_parser_rejects_an_empty_disassembly(self):
        self.assertEqual(parse_disassembly("not a disassembly row"), {})

if __name__ == "__main__":
    unittest.main()
