#!/usr/bin/env python3
"""Data-free checks for the pinned parallel dispatch table analyzer."""
import unittest
from tools.recon.audit_parallel_dispatch_roots import (
    AuditError, SLOTS, STRIDE, TABLES, parallel_layout, targets_from_table,
)

class ParallelDispatchTests(unittest.TestCase):
    def test_exact_70_slot_adjacent_layout(self):
        rows=parallel_layout()
        self.assertEqual(len(rows),4)
        self.assertEqual(rows[0]["slot_count"],70)
        for left,right in zip(TABLES,TABLES[1:]):
            self.assertEqual(right[0]-left[0],SLOTS*STRIDE)
    def test_rejects_nonadjacent_parallel_array(self):
        import tools.recon.audit_parallel_dispatch_roots as m
        old=m.TABLES
        try:
            m.TABLES=(old[0],(old[1][0]+4,old[1][1]),*old[2:])
            with self.assertRaisesRegex(AuditError,"not exactly adjacent"):
                parallel_layout()
        finally:
            m.TABLES=old
    def test_targets_are_unique_and_text_bounded(self):
        self.assertEqual(targets_from_table([0x401000,0x401000]+[0x401100]*68,0x401000,0x402000),
                         [0x401000,0x401100])
    def test_rejects_short_or_out_of_text_table(self):
        with self.assertRaisesRegex(AuditError,"exactly 70"):
            targets_from_table([0x401000],0x401000,0x402000)
        with self.assertRaisesRegex(AuditError,"outside .text"):
            targets_from_table([0x402000]*70,0x401000,0x402000)

if __name__=="__main__":
    unittest.main(verbosity=2)
