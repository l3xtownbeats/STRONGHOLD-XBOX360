#!/usr/bin/env python3
"""Regression tests for direct-vs-indirect CALL classification."""
import unittest
from unittest.mock import patch

from capstone import CS_OP_IMM, CS_OP_REG

from tools.research import resolve_static_indirect_calls as resolver


class Operand:
    def __init__(self, operand_type, *, imm=0, reg=0):
        self.type = operand_type
        self.imm = imm
        self.reg = reg


class Instruction:
    mnemonic = "call"

    def __init__(self, address, operand, op_str):
        self.address = address
        self.operands = [operand]
        self.op_str = op_str

    @staticmethod
    def reg_name(_reg):
        return "eax"


class StaticIndirectCallTests(unittest.TestCase):
    @patch.object(resolver, "disassemble_function")
    def test_direct_immediate_call_is_not_an_unresolved_indirect_call(self, disassemble):
        disassemble.return_value = [
            Instruction(0x00401080, Operand(CS_OP_IMM, imm=0x0045F270), "0x45f270")
        ]
        row = {"address": 0x00401060, "end": 0x00401090}
        by_va = {0x0045F270: {"entry_kind": "start"}}

        resolved, unresolved, direct = resolver.resolve_function(
            object(), row, by_va, object()
        )

        self.assertEqual(resolved, [])
        self.assertEqual(unresolved, [])
        self.assertEqual(len(direct), 1)
        self.assertEqual(direct[0]["target_va"], "0x0045F270")
        self.assertTrue(direct[0]["target_in_text"])
        self.assertTrue(direct[0]["target_in_catalog"])

    @patch.object(resolver, "disassemble_function")
    def test_unproven_register_call_remains_unresolved(self, disassemble):
        disassemble.return_value = [
            Instruction(0x00401085, Operand(CS_OP_REG, reg=1), "eax")
        ]
        row = {"address": 0x00401060, "end": 0x00401090}

        resolved, unresolved, direct = resolver.resolve_function(
            object(), row, {}, object()
        )

        self.assertEqual(resolved, [])
        self.assertEqual(len(unresolved), 1)
        self.assertEqual(unresolved[0]["shape"], "call_reg_constant")
        self.assertIsNone(unresolved[0]["static_target"])
        self.assertEqual(direct, [])


if __name__ == "__main__":
    unittest.main(verbosity=2)
