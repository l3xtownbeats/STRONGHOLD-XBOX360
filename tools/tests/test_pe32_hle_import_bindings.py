#!/usr/bin/env python3
"""Regression tests for the exact PE32 HLE import coverage audit."""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "recon"))
from audit_pe32_hle_import_bindings import (  # noqa: E402
    AuditError,
    audit_import_records,
    normalize_module,
    parse_hle_registry,
    pe_import_record,
)


REGISTRY = """
static const StrongholdWin32HleExport exports[] = {
    { "KERNEL32.dll", "RaiseException", stronghold_win32_hle_raise_exception },
    { "KERNEL32.dll", "RtlUnwind", stronghold_win32_hle_rtl_unwind },
};
static const StrongholdWin32HleOrdinalExport ordinal_exports[] = {
    { "WSOCK32.dll", 52u, stronghold_win32_hle_gethostbyname },
};
"""
HEADER = """
enum {
    STRONGHOLD_WIN32_HLE_NAMED_EXPORTS = 2,
    STRONGHOLD_WIN32_HLE_ORDINAL_EXPORTS = 1
};
"""
CLOCK = """
void bind_clock(void)
{
    const StrongholdClockImportSpec specs[] = {
        { "WINMM.dll", "timeGetTime", stub, stronghold_clock_hle_time_get_time },
    };
}
"""


class ImportCoverageTests(unittest.TestCase):
    def test_pe_ordinal_wins_over_resolved_export_name(self):
        record = pe_import_record(
            "WSOCK32.dll", b"gethostbyname", 52, 0x00552230
        )
        self.assertEqual(record["kind"], "ordinal")
        self.assertEqual(record["ordinal"], 52)
        self.assertNotIn("symbol", record)

    def test_pe_named_import_requires_name_when_not_ordinal(self):
        record = pe_import_record("KERNEL32.dll", b"RaiseException", None, 0x00552000)
        self.assertEqual(record["kind"], "name")
        self.assertEqual(record["symbol"], "RaiseException")
        with self.assertRaises(AuditError):
            pe_import_record("KERNEL32.dll", None, None, 0x00552000)

    def test_module_normalization(self):
        self.assertEqual(normalize_module(r"C:\Windows\System32\KERNEL32.DLL"), "kernel32.dll")

    def test_registry_parses_name_ordinal_and_clock(self):
        mappings = parse_hle_registry(REGISTRY, HEADER, CLOCK, expected_clock_count=1)
        self.assertEqual(len(mappings), 4)
        self.assertEqual(
            {(m["kind"], m["module"].lower(), m.get("symbol", m.get("ordinal"))) for m in mappings},
            {
                ("name", "kernel32.dll", "RaiseException"),
                ("name", "kernel32.dll", "RtlUnwind"),
                ("ordinal", "wsock32.dll", 52),
                ("name", "winmm.dll", "timeGetTime"),
            },
        )

    def test_exact_records_bind_across_module_case(self):
        mappings = parse_hle_registry(REGISTRY, HEADER, CLOCK, expected_clock_count=1)
        actual = [
            {"kind": "name", "module": "KERNEL32.DLL", "symbol": "RaiseException", "iat_va": "0x00552000"},
            {"kind": "name", "module": "kernel32.dll", "symbol": "RtlUnwind", "iat_va": "0x00552004"},
            {"kind": "ordinal", "module": "WSOCK32.dll", "ordinal": 52, "iat_va": "0x00552008"},
            {"kind": "name", "module": "WINMM.dll", "symbol": "timeGetTime", "iat_va": "0x0055200C"},
        ]
        result = audit_import_records(actual, mappings)
        self.assertEqual(result["resolved_import_count"], 4)
        self.assertEqual(result["unresolved_import_count"], 0)
        self.assertEqual(result["status"], "PASS")

    def test_unbound_import_is_not_reported_as_pass(self):
        mappings = parse_hle_registry(REGISTRY, HEADER, CLOCK, expected_clock_count=1)
        actual = [
            {"kind": "name", "module": "KERNEL32.dll", "symbol": "CreateProcessA"},
        ]
        result = audit_import_records(actual, mappings)
        self.assertEqual(result["status"], "FAIL")
        self.assertEqual(result["unresolved_import_count"], 1)

    def test_duplicate_hle_declarations_fail_closed(self):
        duplicate = REGISTRY.replace(
            '    { "KERNEL32.dll", "RtlUnwind", stronghold_win32_hle_rtl_unwind },',
            '    { "KERNEL32.dll", "RtlUnwind", stronghold_win32_hle_rtl_unwind },\n'
            '    { "kernel32.DLL", "RtlUnwind", stronghold_win32_hle_rtl_unwind },',
        ).replace("STRONGHOLD_WIN32_HLE_NAMED_EXPORTS = 2", "STRONGHOLD_WIN32_HLE_NAMED_EXPORTS = 3")
        with self.assertRaises(AuditError):
            parse_hle_registry(duplicate, HEADER, CLOCK, expected_clock_count=1)

    def test_header_count_must_match_parsed_registry(self):
        with self.assertRaises(AuditError):
            parse_hle_registry(REGISTRY, HEADER.replace("= 2", "= 3", 1), CLOCK, expected_clock_count=1)

    def test_ordinal_is_not_confused_with_named_symbol(self):
        mappings = parse_hle_registry(REGISTRY, HEADER, CLOCK, expected_clock_count=1)
        actual = [{"kind": "name", "module": "WSOCK32.dll", "symbol": "52"}]
        result = audit_import_records(actual, mappings)
        self.assertEqual(result["unresolved_import_count"], 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
