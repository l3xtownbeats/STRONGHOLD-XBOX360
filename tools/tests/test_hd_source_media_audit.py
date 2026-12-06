#!/usr/bin/env python3
from __future__ import annotations
import importlib.util
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_hd_source_media.py"
SPEC = importlib.util.spec_from_file_location("audit_hd_source_media", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class HdSourceMediaAuditTests(unittest.TestCase):
    def test_extract_music_paths_deduplicates_case_insensitively(self):
        blob = (
            b"prefix fx\\music\\appytimes.raw\0"
            b"fx\\music\\Journeys.raw\0"
            b"FX\\MUSIC\\APPYTImes.RAW\0suffix"
        )
        self.assertEqual(
            MODULE._music_paths_from_exe(blob),
            ["appytimes.raw", "Journeys.raw"],
        )

    def test_raw_prefix_probe_records_metadata_without_payload(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "track.raw"
            path.write_bytes(bytes(range(64)))
            info = MODULE.raw_prefix_probe(path)
            self.assertEqual(info["bytes"], 64)
            self.assertEqual(info["size_mod_4"], 0)
            self.assertEqual(info["first_4_bytes_hex"], "00010203")
            self.assertIn("first_64_sha256", info)
            self.assertIn("pcm_s16le_stereo_22050", info["pcm_hypotheses_nonbinding"])
            self.assertEqual(info["common_magic_classification"], "no-common-container-magic")

    def test_riff_magic_is_only_classified_not_decoded(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "track.raw"
            path.write_bytes(b"RIFF" + bytes(60))
            info = MODULE.raw_prefix_probe(path)
            self.assertEqual(info["common_magic_classification"], "RIFF-family")

    def test_exact_miles_import_slots_and_callsite_bytes_are_pinned(self):
        self.assertEqual(len(MODULE.MILES_STREAM_IATS), 4)
        self.assertEqual(len(MODULE.MILES_STREAM_CALLS), 4)
        self.assertEqual(MODULE.MILES_STREAM_IATS[0x005522AC], "_AIL_open_stream@12")
        self.assertEqual(
            MODULE.MILES_STREAM_SETUP,
            bytes.fromhex("8b 4c 24 14 8b 53 04 6a 00 51 52 ff 15 ac 22 55 00"),
        )


if __name__ == "__main__":
    unittest.main(verbosity=2)
