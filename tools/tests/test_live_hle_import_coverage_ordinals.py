#!/usr/bin/env python3
"""Regression-test parsing of explicit Win32 HLE ordinal exports."""
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import tempfile

spec = spec_from_file_location(
    "live_hle_import_coverage",
    Path("tools/tests/test_live_hle_import_coverage.py"))
assert spec is not None and spec.loader is not None
module = module_from_spec(spec)
spec.loader.exec_module(module)

fixture = b\'''\
static const StrongholdWin32HleOrdinalExport ordinal_exports[] = {
    { "WSOCK32.dll", 52u, stronghold_win32_hle_gethostbyname },
    { "WSOCK32.dll", 57u, stronghold_win32_hle_gethostname },
    { "WSOCK32.dll", 115u, stronghold_win32_hle_wsa_startup },
    { "WSOCK32.dll", 116u, stronghold_win32_hle_wsa_cleanup },
    { "DPLAYX.dll", 1u, stronghold_win32_hle_direct_play_create },
};
static const StrongholdWin32HleExport named_exports[] = {
    { "KERNEL32.dll", "GetLastError", stronghold_win32_hle_get_last_error },
};
\'''
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "registry.c"
    source.write_bytes(fixture)
    actual = module.parse_ordinal_pairs(
        source, module.ORDINAL_REGISTRY_REGEX)

expected = {
    ("wsock32.dll", 52),
    ("wsock32.dll", 57),
    ("wsock32.dll", 115),
    ("wsock32.dll", 116),
    ("dplayx.dll", 1),
}
assert actual == expected, (actual, expected)
print("LIVE_HLE_ORDINAL_PARSER_PASS: 5 explicit ordinal adapters")
