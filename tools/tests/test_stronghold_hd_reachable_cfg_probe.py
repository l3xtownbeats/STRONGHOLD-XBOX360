import importlib.util
import sys
import unittest
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS_DIR))
MODULE_PATH = TOOLS_DIR / "stronghold_hd_reachable_cfg_probe.py"
SPEC = importlib.util.spec_from_file_location("stronghold_hd_reachable_cfg_probe", MODULE_PATH)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class ReachableCfgProbeTests(unittest.TestCase):
    def test_follows_entry_call_conditional_and_direct_jump(self):
        disassembly = """
00401000: e8 1b 00 00 00        call   0x401020
00401005: 75 09                 jne    0x401010
00401007: c3                    ret
00401010: eb 1e                 jmp    0x401030
00401020: 55                    push   ebp
00401021: c3                    ret
00401030: c3                    ret
00401040: c3                    ret
"""
        instructions = MODULE.parse_instruction_map(disassembly, 0x401000, 0x100)
        result = MODULE.probe_reachable(instructions, 0x401000, 0x401000, 0x100)
        self.assertEqual(result["reachable_instruction_count"], 7)
        self.assertEqual(result["reachable_direct_call_targets"]["unique_targets"], 1)
        self.assertEqual(result["reachable_direct_call_targets"]["edges"], 1)
        self.assertEqual(result["reachable_direct_jump_targets"]["edges"], 1)
        self.assertEqual(result["reachable_conditional_targets"]["edges"], 1)

    def test_indirect_jump_stops_the_current_path(self):
        disassembly = """
00401000: ff e0                 jmp    eax
00401002: c3                    ret
"""
        instructions = MODULE.parse_instruction_map(disassembly, 0x401000, 0x100)
        result = MODULE.probe_reachable(instructions, 0x401000, 0x401000, 0x100)
        self.assertEqual(result["reachable_instruction_count"], 1)
        self.assertEqual(result["indirect_jump_terminators"], 1)

    def test_unreachable_linear_bytes_are_not_visited(self):
        disassembly = """
00401000: c3                    ret
00401001: e8 0a 00 00 00        call   0x401010
00401010: c3                    ret
"""
        instructions = MODULE.parse_instruction_map(disassembly, 0x401000, 0x100)
        result = MODULE.probe_reachable(instructions, 0x401000, 0x401000, 0x100)
        self.assertEqual(result["reachable_instruction_count"], 1)
        self.assertEqual(result["reachable_direct_call_targets"]["edges"], 0)


if __name__ == "__main__":
    unittest.main()
