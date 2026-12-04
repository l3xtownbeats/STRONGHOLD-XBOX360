#!/usr/bin/env python3
"""Verify the pinned xVerter packaging dependency without game assets."""
from __future__ import annotations

import inspect

import xverter
from xverter import api
from xverter.formats import god

EXPECTED_VERSION = "1.5.0"
EXPECTED_COMMIT = "41e4bc75977a2e864c2faca0fa1e7943de7daf28"

assert xverter.__version__ == EXPECTED_VERSION, (
    f"xVerter version mismatch: expected {EXPECTED_VERSION}, got {xverter.__version__}"
)
assert callable(api.convert), "xVerter API convert entry point is missing"
convert_parameters = inspect.signature(api.convert).parameters
assert {"src", "out_dir", "out_kind", "verify"} <= set(convert_parameters)
god_parameters = inspect.signature(god.convert).parameters
assert "verify_only" in god_parameters, "full GOD hash-tree verification API is missing"
assert callable(god.parse_header), "GOD header parser is missing"

print(
    "XVERTER_API_PASS "
    f"version={xverter.__version__} commit={EXPECTED_COMMIT} "
    "gamedir_to_god=available full_god_verify=available"
)
