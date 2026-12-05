import importlib.util
import unittest
from pathlib import Path

MODULE_PATH = Path(__file__).resolve().parents[1] / "stronghold_hd_direct_call_inventory.py"
SPEC = importlib.util.spec_from_file_location("stronghold_hd_direct_call_inventory", MODULE_PATH)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class DirectCallInventoryTests(unittest.TestCase):
    def test_counts_only_direct_internal_control_flow_targets(self):
        disassembly = """
00401000: e8 0b 00 00 00        call   0x401010
00401005: ff d0                 call   eax
00401007: e9 04 00 00 00        jmp    0x401010
0040100c: 75 02                 jne    0x401010
0040100e: e8 ed 0f 00 00        call   0x402000
00401013: c3                    ret
"""
        result = MODULE.parse_objdump(disassembly, 0x401000, 0x1000)
        self.assertEqual(result["instruction_count"], 6)
        self.assertEqual(result["direct_internal_calls"]["unique_targets"], 1)
        self.assertEqual(result["direct_internal_calls"]["edges"], 1)
        self.assertEqual(
            result["direct_internal_calls"]["targets"],
            [{"va": "0x00401010", "incoming_direct_edges": 1}],
        )
        self.assertEqual(result["direct_internal_jumps"]["edges"], 1)
        self.assertEqual(result["conditional_branch_targets"]["edges"], 1)

    def test_ignores_out_of_range_targets_and_data_lines(self):
        disassembly = """
00401000: e8 fb ef ff ff        call   0x400000
00401005: 00 00 00 00           .long  0x401000
00401009: ff 15 00 20 55 00     call   DWORD PTR ds:0x552000
"""
        result = MODULE.parse_objdump(disassembly, 0x401000, 0x100)
        self.assertEqual(result["instruction_count"], 3)
        self.assertEqual(result["direct_internal_calls"]["edges"], 0)

    def test_empty_section_produces_empty_inventory(self):
        result = MODULE.parse_objdump("", 0x401000, 0x100)
        self.assertEqual(result["instruction_count"], 0)
        self.assertEqual(result["direct_internal_calls"]["unique_targets"], 0)


if __name__ == "__main__":
    unittest.main()
