from __future__ import annotations
import hashlib
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "stage_hd_owner_media.py"
SPEC = importlib.util.spec_from_file_location("stage_hd_owner_media", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class StageHdOwnerMediaTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.source = self.root / "source"
        self.data = self.root / "deployment" / "StrongholdHD" / "data"
        (self.source / "Stronghold HD").mkdir(parents=True)
        self.exe = b"test-pinned-pe-fixture"
        (self.source / "Stronghold HD" / "Stronghold.exe").write_bytes(self.exe)
        MODULE.HD_EXE_BYTES = len(self.exe)
        MODULE.HD_EXE_SHA256 = sha(self.exe)

    def tearDown(self):
        self.temp.cleanup()

    def test_target_mapping_keeps_native_paths(self):
        self.assertEqual(
            MODULE.target_relative_path("Stronghold HD/fx/music/theme.raw").as_posix(),
            "fx/music/theme.raw",
        )
        self.assertEqual(
            MODULE.target_relative_path("Stronghold HD/fx/speech/voice.wav").as_posix(),
            "fx/speech/voice.wav",
        )
        self.assertEqual(
            MODULE.target_relative_path("Stronghold HD/binks/intro.bik").as_posix(),
            "binks/intro.bik",
        )
        self.assertIsNone(MODULE.target_relative_path("Stronghold HD/gm/tile.gm1"))

    def test_stage_records_copies_only_byte_identical_files(self):
        files = [
            ("Stronghold HD/fx/music/theme.raw", b"rawdata", "fx/music/theme.raw", "raw"),
            ("Stronghold HD/fx/speech/voice.wav", b"RIFFtest", "fx/speech/voice.wav", "wav"),
            ("Stronghold HD/binks/intro.bik", b"BIKidata", "binks/intro.bik", "bik"),
        ]
        records = []
        for source_rel, payload, target_rel, kind in files:
            path = self.source / source_rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(payload)
            records.append({
                "source_path": source_rel,
                "target_path": target_rel,
                "size_bytes": len(payload),
                "sha256": sha(payload),
                "kind": kind,
            })
        result = MODULE.stage_records(self.source, self.data, records)
        self.assertEqual(result["count"], 3)
        self.assertEqual(result["total_bytes"], sum(x["size_bytes"] for x in records))
        for item in records:
            self.assertEqual(
                (self.data / item["target_path"]).read_bytes(),
                (self.source / item["source_path"]).read_bytes(),
            )

    def test_stage_refuses_modified_source(self):
        path = self.source / "Stronghold HD/fx/music/theme.raw"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"tampered")
        record = {"source_path":"Stronghold HD/fx/music/theme.raw",
                  "target_path":"fx/music/theme.raw","size_bytes":4,
                  "sha256":sha(b"good"),"kind":"raw"}
        with self.assertRaisesRegex(ValueError, "source size mismatch|source SHA-256 mismatch"):
            MODULE.stage_records(self.source, self.data, [record])

    def test_stage_refuses_overwrite_of_different_existing_asset(self):
        source = self.source / "Stronghold HD/fx/music/theme.raw"
        source.parent.mkdir(parents=True, exist_ok=True)
        source.write_bytes(b"good")
        target = self.data / "fx/music/theme.raw"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(b"bad!")
        record = {"source_path":"Stronghold HD/fx/music/theme.raw",
                  "target_path":"fx/music/theme.raw","size_bytes":4,
                  "sha256":sha(b"good"),"kind":"raw"}
        with self.assertRaisesRegex(ValueError, "refusing to overwrite"):
            MODULE.stage_records(self.source, self.data, [record])

    def test_validate_requires_crc_pass_and_pinned_exe(self):
        audit = {
            "schema":"stronghold_hd_source_media_audit_v2",
            "source_set":{"id":"HD","volume_count":23,"rar_crc":"FAIL","extraction":"PASS"},
            "music_raw_stream_audit":{"executable":{"bytes":len(self.exe),"sha256":sha(self.exe)}},
            "extraction":{"files":[]},
        }
        with self.assertRaisesRegex(ValueError, "CRC-tested"):
            MODULE.validate_audit(audit,self.source)


if __name__ == "__main__":
    unittest.main(verbosity=2)
