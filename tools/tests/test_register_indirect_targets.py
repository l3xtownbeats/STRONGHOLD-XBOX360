#!/usr/bin/env python3
"""Host tests for conservative same-basic-block register-indirect CALL analysis."""
from __future__ import annotations
import unittest
from tools.recon.audit_register_indirect_targets import classify_definition, dest_reg, find_same_block_definition

def ins(address: int, mnemonic: str, op_str: str) -> dict:
    return {"address": address, "mnemonic": mnemonic, "op_str": op_str}

class RegisterIndirectTargetTests(unittest.TestCase):
    def test_register_aliases_and_call_return_definition(self) -> None:
        self.assertEqual(dest_reg(ins(1, "mov", "al, 1")), "eax")
        self.assertEqual(dest_reg(ins(2, "movzx", "ecx, al")), "ecx")
        self.assertEqual(dest_reg(ins(3, "call", "0x00401000")), "eax")
        self.assertIsNone(dest_reg(ins(4, "cmp", "eax, 3")))
        self.assertIsNone(dest_reg(ins(5, "mov", "dword ptr [eax], ecx")))

    def test_latest_same_block_definition_wins(self) -> None:
        block = {"instructions": [
            ins(0x10, "mov", "eax, dword ptr [0x00552010]"),
            ins(0x15, "test", "ebx, ebx"),
            ins(0x20, "mov", "eax, dword ptr [0x00552014]"),
            ins(0x25, "call", "eax")]}
        definition = find_same_block_definition(block, 3, "eax")
        self.assertEqual(definition["definition_va"], 0x20)
        self.assertEqual(definition["op_str"], "eax, dword ptr [0x00552014]")

    def test_no_same_block_definition_is_not_fabricated(self) -> None:
        block = {"instructions": [ins(0x10, "cmp", "eax, 3"), ins(0x15, "call", "eax")]}
        self.assertIsNone(find_same_block_definition(block, 1, "eax"))

    def test_xchg_second_operand_invalidates_prior_definition(self) -> None:
        block = {"instructions": [
            ins(0x10, "mov", "ebx, dword ptr [0x00552228]"),
            ins(0x15, "xchg", "eax, ebx"),
            ins(0x20, "call", "ebx")]}
        self.assertEqual(find_same_block_definition(block, 2, "ebx")["mnemonic"], "xchg")

    def test_implicit_multiply_result_invalidates_eax(self) -> None:
        block = {"instructions": [
            ins(0x10, "mov", "eax, dword ptr [0x00552228]"),
            ins(0x15, "mul", "ecx"),
            ins(0x20, "call", "eax")]}
        self.assertEqual(find_same_block_definition(block, 2, "eax")["mnemonic"], "mul")

    def test_string_instruction_invalidates_esi_and_edi(self) -> None:
        for register in ("esi", "edi"):
            block = {"instructions": [
                ins(0x10, "mov", f"{register}, dword ptr [0x00552228]"),
                ins(0x15, "movsd", "dword ptr [edi], dword ptr [esi]"),
                ins(0x20, "call", register)]}
            self.assertEqual(find_same_block_definition(block, 2, register)["mnemonic"], "movsd")

    def test_cmpxchg_implicit_accumulator_write_invalidates_eax(self) -> None:
        block = {"instructions": [
            ins(0x10, "mov", "eax, dword ptr [0x00552228]"),
            ins(0x15, "cmpxchg", "dword ptr [edi], ecx"),
            ins(0x20, "call", "eax")]}
        self.assertEqual(find_same_block_definition(block, 2, "eax")["mnemonic"], "cmpxchg")

    def test_absolute_iat_slot_maps_to_exact_import_identity(self) -> None:
        definition = {"definition_va": 0x100, "mnemonic": "mov", "op_str": "esi, dword ptr [0x00552228]"}
        imports = {0x00552228: {
            "module": "winmm.dll", "symbol": "timeGetTime", "status": "BOUND",
            "handler": "stronghold_clock_hle_time_get_time", "binding_source": "clock_hle.c"}}
        result = classify_definition(definition, imports)
        self.assertEqual(result["kind"], "IAT_IMPORT")
        self.assertEqual(result["module"], "winmm.dll")
        self.assertEqual(result["symbol"], "timeGetTime")
        self.assertEqual(result["binding_status"], "BOUND")

    def test_non_iat_absolute_load_is_not_resolved(self) -> None:
        definition = {"definition_va": 0x100, "mnemonic": "mov", "op_str": "eax, dword ptr [0x00601000]"}
        result = classify_definition(definition, {})
        self.assertEqual(result["kind"], "ABSOLUTE_NON_IAT_LOAD_CANDIDATE")
        self.assertNotIn("symbol", result)

    def test_conditional_or_arithmetic_memory_use_is_not_misclassified_as_iat(self) -> None:
        imports = {0x00552228: {"module":"winmm.dll","symbol":"timeGetTime","status":"BOUND"}}
        for mnemonic in ("cmovne", "add", "xor", "movzx"):
            definition = {"definition_va":0x100,"mnemonic":mnemonic,"op_str":"eax, dword ptr [0x00552228]"}
            result = classify_definition(definition, imports)
            self.assertNotEqual(result["kind"], "IAT_IMPORT", mnemonic)
            self.assertEqual(result["kind"], "MEMORY_BASED_COMPUTATION_CANDIDATE", mnemonic)

    def test_indexed_table_and_object_field_remain_candidates(self) -> None:
        indexed = {"definition_va": 0x100, "mnemonic": "mov", "op_str": "edx, dword ptr [ecx*4 + 0x566028]"}
        object_field = {"definition_va": 0x110, "mnemonic": "mov", "op_str": "edx, dword ptr [ecx + 0x64]"}
        self.assertEqual(classify_definition(indexed, {})["kind"], "INDEXED_TABLE_LOAD_CANDIDATE")
        self.assertEqual(classify_definition(object_field, {})["kind"], "OBJECT_OR_VTABLE_LOAD_CANDIDATE")

if __name__ == "__main__":
    unittest.main(verbosity=2)
