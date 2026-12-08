#!/usr/bin/env python3
"""Tests for the CFG reaching-definitions resolver."""
import unittest
from tools.recon.audit_register_indirect_targets import classify_definition, full_width_copy, resolve_cfg_calls, written_registers
A=0x00552228
B=0x00552078
IMPORTS={A:{"module":"winmm.dll","symbol":"timeGetTime","status":"BOUND"},B:{"module":"kernel32.dll","symbol":"GetTickCount","status":"BOUND"}}
def ins(a,m,o=""): return {"address":a,"mnemonic":m,"op_str":o}
def block(a,ii,s=()): return {"start":a,"successors":list(s),"instructions":ii}
def row(a,e,b): return {"address":a,"end":e,"entry_kind":"start","blocks":b}
class CFGTests(unittest.TestCase):
 def test_full_width_mov_copy(self):
  self.assertEqual(full_width_copy(ins(1,"mov","ebx, eax")),("ebx","eax"))
  self.assertIsNone(full_width_copy(ins(1,"mov","bx, ax")))
 def test_implicit_register_writes(self):
  self.assertEqual(written_registers(ins(1,"call","eax")),{"eax","ecx","edx","esp"})
  self.assertIn("edx",written_registers(ins(1,"mul","ecx")))
 def test_call_clobbers_stale_indirect_target_register(self):
  f=row(0x406000,0x406020,[block(0x406000,[ins(0x406000,"mov","ecx, dword ptr [0x00552228]"),ins(0x406005,"call","eax"),ins(0x406010,"call","ecx")])])
  calls=resolve_cfg_calls(f,IMPORTS)
  self.assertEqual(calls[1]["status"],"UNKNOWN_OR_PARTIAL_PATH")
  self.assertEqual(calls[1]["resolution"]["kind"],"UNRESOLVED")
  # The first CALL's return value is not a proven code pointer either.
  self.assertEqual(calls[0]["status"],"UNKNOWN_OR_PARTIAL_PATH")
 def test_exact_iat_only_unconditional_mov(self):
  self.assertEqual(classify_definition({"mnemonic":"mov","op_str":"eax, dword ptr [0x00552228]"},IMPORTS)["kind"],"IAT_IMPORT")
  self.assertEqual(classify_definition({"mnemonic":"add","op_str":"eax, dword ptr [0x00552228]"},IMPORTS)["kind"],"MEMORY_BASED_COMPUTATION_CANDIDATE")
 def test_cross_block_copy(self):
  f=row(0x401000,0x401020,[block(0x401000,[ins(0x401000,"mov","eax, dword ptr [0x00552228]")],[0x401010]),block(0x401010,[ins(0x401010,"mov","ebx, eax"),ins(0x401015,"call","ebx")])])
  self.assertEqual(resolve_cfg_calls(f,IMPORTS)[0]["status"],"IAT_IMPORT_SINGLE_REACHING_DEF")
 def test_same_iat_every_path(self):
  f=row(0x402000,0x402040,[block(0x402000,[ins(0x402000,"cmp","ecx, 0")],[0x402010,0x402020]),block(0x402010,[ins(0x402010,"mov","eax, dword ptr [0x00552228]")],[0x402030]),block(0x402020,[ins(0x402020,"mov","eax, dword ptr [0x00552228]")],[0x402030]),block(0x402030,[ins(0x402030,"call","eax")])])
  self.assertEqual(resolve_cfg_calls(f,IMPORTS)[0]["status"],"IAT_IMPORT_ALL_PATHS_SAME_TARGET")
 def test_conflicting_iat_paths_fail_closed(self):
  f=row(0x403000,0x403040,[block(0x403000,[ins(0x403000,"cmp","ecx, 0")],[0x403010,0x403020]),block(0x403010,[ins(0x403010,"mov","eax, dword ptr [0x00552228]")],[0x403030]),block(0x403020,[ins(0x403020,"mov","eax, dword ptr [0x00552078]")],[0x403030]),block(0x403030,[ins(0x403030,"call","eax")])])
  self.assertEqual(resolve_cfg_calls(f,IMPORTS)[0]["status"],"MULTI_PATH_DIFFERENT_TARGETS")
 def test_unknown_path_not_promoted(self):
  f=row(0x404000,0x404020,[block(0x404000,[ins(0x404000,"call","eax")])])
  self.assertEqual(resolve_cfg_calls(f,IMPORTS)[0]["status"],"UNKNOWN_OR_PARTIAL_PATH")
 def test_indirect_jmp_disables_cross_block(self):
  f=row(0x405000,0x405030,[block(0x405000,[ins(0x405000,"mov","eax, dword ptr [0x00552228]"),ins(0x405005,"jmp","ecx")],[0x405010]),block(0x405010,[ins(0x405010,"call","eax")]),block(0x405020,[ins(0x405020,"mov","ebx, dword ptr [0x00552228]"),ins(0x405025,"call","ebx")])])
  o={x["call_va"]:x for x in resolve_cfg_calls(f,IMPORTS)}
  self.assertEqual(o["0x00405010"]["status"],"UNKNOWN_OR_PARTIAL_PATH")
  self.assertEqual(o["0x00405025"]["status"],"IAT_IMPORT_SINGLE_REACHING_DEF")
 def test_table_and_object_are_candidates(self):
  self.assertEqual(classify_definition({"mnemonic":"mov","op_str":"eax, dword ptr [ecx*4 + 0x566028]"},IMPORTS)["kind"],"INDEXED_TABLE_LOAD_CANDIDATE")
  self.assertEqual(classify_definition({"mnemonic":"mov","op_str":"eax, dword ptr [ecx + 0x64]"},IMPORTS)["kind"],"OBJECT_OR_VTABLE_LOAD_CANDIDATE")
if __name__=="__main__": unittest.main(verbosity=2)
