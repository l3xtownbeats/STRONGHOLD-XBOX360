#!/usr/bin/env python3
"""Data-free unit tests for the static initializer root audit."""
import unittest
from tools.recon.audit_static_initializer_roots import (
    AuditError, parse_targets, instruction_starts, validate_catalog,
)

class StaticInitializerTests(unittest.TestCase):
    def test_extracts_unique_non_null_targets(self):
        self.assertEqual(parse_targets([0,0x401000,0x401010],0x401000,0x402000),[0x401000,0x401010])
    def test_rejects_non_null_hole(self):
        with self.assertRaisesRegex(AuditError,"NULL hole"):
            parse_targets([0,0x401000,0,0x401010],0x401000,0x402000)
    def test_rejects_non_null_first_slot(self):
        with self.assertRaisesRegex(AuditError,"first initializer"):
            parse_targets([0x401000],0x401000,0x402000)
    def test_rejects_pointer_outside_text(self):
        with self.assertRaisesRegex(AuditError,"outside .text"):
            parse_targets([0,0x402000],0x401000,0x402000)
    def test_rejects_duplicate_target(self):
        with self.assertRaisesRegex(AuditError,"duplicate"):
            parse_targets([0,0x401000,0x401000],0x401000,0x402000)
    def test_objdump_instruction_start_parser(self):
        sample="""\n  00401000: 55                    push   ebp\n  00401001: 89 e5                 mov    ebp,esp\n  00401003: e8 10 00 00 00        call   0x401018\n"""
        self.assertEqual(instruction_starts(sample),{0x401000,0x401001,0x401003})
    def test_catalog_accepts_proven_starts(self):
        import json, tempfile
        from pathlib import Path
        targets=[0x401000]
        doc={"functions":[{"address":"0x00401000","entry_kind":"start",
             "blocks":[{"instructions":[{"address":"0x00401000"}]}]}]}
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"functions.json"; p.write_text(json.dumps(doc))
            self.assertTrue(validate_catalog(p,targets)["pass"])
    def test_catalog_rejects_alias(self):
        import json, tempfile
        from pathlib import Path
        doc={"functions":[{"address":"0x00401000","entry_kind":"alias",
             "blocks":[{"instructions":[{"address":"0x00401000"}]}]}]}
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"functions.json"; p.write_text(json.dumps(doc))
            with self.assertRaisesRegex(AuditError,"absent from PCRecomp catalog"):
                validate_catalog(p,[0x401000])

if __name__=="__main__":
    unittest.main(verbosity=2)
