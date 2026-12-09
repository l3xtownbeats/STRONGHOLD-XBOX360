#!/usr/bin/env python3
"""Regression tests for direct, IAT, and unresolved indirect CALL handling."""
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from capstone import CS_OP_IMM, CS_OP_MEM, CS_OP_REG

from tools.research import resolve_static_indirect_calls as resolver


class Operand:
    def __init__(self, operand_type, *, imm=0, reg=0, disp=0):
        self.type = operand_type
        self.imm = imm
        self.reg = reg
        self.mem = SimpleNamespace(base=0, index=0, disp=disp, scale=1)


class Instruction:
    def __init__(self, address, mnemonic, operands, op_str):
        self.address = address
        self.mnemonic = mnemonic
        self.operands = operands
        self.op_str = op_str

    @staticmethod
    def reg_name(reg):
        return {1: "eax", 2: "ebx", 3: "ecx", 4: "edx"}.get(reg, "eax")


class FakePE:
    OPTIONAL_HEADER = SimpleNamespace(ImageBase=0x00400000, SizeOfImage=0x00200000)

    @staticmethod
    def get_data(_rva, size):
        return bytes(size)


class StaticIndirectCallTests(unittest.TestCase):
    @patch.object(resolver, "disassemble_function")
    def test_direct_immediate_call_is_not_an_unresolved_indirect_call(self, disassemble):
        disassemble.return_value = [
            Instruction(
                0x00401080, "call",
                [Operand(CS_OP_IMM, imm=0x0045F270)], "0x45f270"
            )
        ]
        row = {"address": 0x00401060, "end": 0x00401090}
        by_va = {0x0045F270: {"entry_kind": "start"}}

        resolved, unresolved, direct, imports = resolver.resolve_function(
            FakePE(), row, by_va, object()
        )

        self.assertEqual(resolved, [])
        self.assertEqual(unresolved, [])
        self.assertEqual(len(direct), 1)
        self.assertEqual(direct[0]["target_va"], "0x0045F270")
        self.assertTrue(direct[0]["target_in_text"])
        self.assertTrue(direct[0]["target_in_catalog"])
        self.assertEqual(imports, [])

    @patch.object(resolver, "disassemble_function")
    def test_unproven_register_call_remains_unresolved(self, disassemble):
        disassemble.return_value = [
            Instruction(0x00401085, "call", [Operand(CS_OP_REG, reg=1)], "eax")
        ]
        row = {"address": 0x00401060, "end": 0x00401090}

        resolved, unresolved, direct, imports = resolver.resolve_function(
            FakePE(), row, {}, object(), {}
        )

        self.assertEqual(resolved, [])
        self.assertEqual(len(unresolved), 1)
        self.assertEqual(unresolved[0]["shape"], "call_reg_constant")
        self.assertIsNone(unresolved[0]["static_target"])
        self.assertEqual(direct, [])
        self.assertEqual(imports, [])

    @patch.object(resolver, "disassemble_function")
    def test_absolute_call_through_verified_iat_slot_is_classified_as_import(self, disassemble):
        slot = 0x00552080
        disassemble.return_value = [
            Instruction(
                0x00401090, "call",
                [Operand(CS_OP_MEM, disp=slot)],
                "dword ptr [0x552080]"
            )
        ]
        row = {"address": 0x00401060, "end": 0x004010A0}
        imports = {slot: {"module": "kernel32.dll", "symbol": "CreateFileA"}}

        resolved, unresolved, direct, import_calls = resolver.resolve_function(
            FakePE(), row, {}, object(), imports
        )

        self.assertEqual(resolved, [])
        self.assertEqual(unresolved, [])
        self.assertEqual(direct, [])
        self.assertEqual(len(import_calls), 1)
        self.assertEqual(import_calls[0]["iat_va"], "0x00552080")
        self.assertEqual(import_calls[0]["module"], "kernel32.dll")
        self.assertEqual(import_calls[0]["symbol"], "CreateFileA")
        self.assertEqual(import_calls[0]["kind"], "VERIFIED_PE32_IAT_IMPORT")

    @patch.object(resolver, "disassemble_function")
    def test_iat_provenance_flows_through_register_copy(self, disassemble):
        slot = 0x00552080
        disassemble.return_value = [
            Instruction(
                0x00401060, "mov",
                [Operand(CS_OP_REG, reg=1), Operand(CS_OP_MEM, disp=slot)],
                "eax, dword ptr [0x552080]"
            ),
            Instruction(
                0x00401066, "mov",
                [Operand(CS_OP_REG, reg=2), Operand(CS_OP_REG, reg=1)],
                "ebx, eax"
            ),
            Instruction(0x00401068, "call", [Operand(CS_OP_REG, reg=2)], "ebx")
        ]
        row = {"address": 0x00401060, "end": 0x00401090}
        imports = {slot: {"module": "kernel32.dll", "symbol": "ReadFile"}}

        resolved, unresolved, direct, import_calls = resolver.resolve_function(
            FakePE(), row, {}, object(), imports
        )

        self.assertEqual(resolved, [])
        self.assertEqual(unresolved, [])
        self.assertEqual(direct, [])
        self.assertEqual(len(import_calls), 1)
        self.assertEqual(import_calls[0]["site_va"], "0x00401068")
        self.assertEqual(import_calls[0]["symbol"], "ReadFile")

    @patch.object(resolver, "disassemble_function")
    def test_caller_saved_call_clobbers_stale_iat_provenance(self, disassemble):
        slot = 0x00552080
        disassemble.return_value = [
            Instruction(
                0x00401060, "mov",
                [Operand(CS_OP_REG, reg=1), Operand(CS_OP_MEM, disp=slot)],
                "eax, dword ptr [0x552080]"
            ),
            Instruction(0x00401066, "call", [Operand(CS_OP_REG, reg=1)], "eax"),
            Instruction(0x00401068, "call", [Operand(CS_OP_REG, reg=1)], "eax")
        ]
        row = {"address": 0x00401060, "end": 0x00401090}
        imports = {slot: {"module": "kernel32.dll", "symbol": "ReadFile"}}

        resolved, unresolved, direct, import_calls = resolver.resolve_function(
            FakePE(), row, {}, object(), imports
        )

        self.assertEqual(resolved, [])
        self.assertEqual(len(import_calls), 1)
        self.assertEqual(import_calls[0]["site_va"], "0x00401066")
        self.assertEqual(len(unresolved), 1)
        self.assertEqual(unresolved[0]["site_va"], "0x00401068")
        self.assertEqual(direct, [])

    def test_import_slot_map_uses_exact_first_thunk_addresses(self):
        class ImportEntry:
            def __init__(self, address, name=None, ordinal=None):
                self.address = address
                self.name = name
                self.ordinal = ordinal

        descriptor = SimpleNamespace(
            dll=b"KERNEL32.dll",
            struct=SimpleNamespace(FirstThunk=0x00152080),
            imports=[
                ImportEntry(0x00552080, b"CreateFileA"),
                ImportEntry(0x00552084, None, 123),
            ],
        )

        class ImportPE(FakePE):
            DIRECTORY_ENTRY_IMPORT = [descriptor]

            def parse_data_directories(self, directories):
                self.parsed_directories = directories

        pe = ImportPE()
        result = resolver.import_slot_map(pe)

        self.assertEqual(result[0x00552080], {
            "module": "kernel32.dll", "symbol": "CreateFileA"
        })
        self.assertEqual(result[0x00552084], {
            "module": "kernel32.dll", "symbol": "#123"
        })


if __name__ == "__main__":
    unittest.main(verbosity=2)
