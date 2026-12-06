from __future__ import annotations
import hashlib
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "verify_hd_media_manifest.py"
SPEC = importlib.util.spec_from_file_location("verify_hd_media_manifest", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class VerifyHdMediaManifestTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name) / "data"
        self.root.mkdir()
        self.items = [
            ("fx/music/theme.raw", b"raw"),
            ("fx/speech/voice.wav", b"RIFFwave"),
            ("binks/intro.bik", b"BIKvideo"),
        ]
        assets = []
        for relative, payload in self.items:
            path = self.root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(payload)
            assets.append({"target_path":relative,"size_bytes":len(payload),"sha256":sha(payload)})
        self.manifest_path = self.root / "HD_MEDIA_SHA256.json"
        self.manifest = {
            "schema":"stronghold_hd_owner_media_manifest_v1",
            "source_executable_sha256":MODULE.HD_EXE_SHA256,
            "source_summary":{"missing_music_references":MODULE.MISSING_PE_MUSIC},
            "staged_summary":{"files":len(assets),"bytes":sum(x["size_bytes"] for x in assets)},
            "assets":assets,
        }
        self.write_manifest()

    def tearDown(self):
        self.temp.cleanup()

    def write_manifest(self):
        self.manifest_path.write_text(json.dumps(self.manifest),encoding="utf-8")

    def test_accepts_exact_staged_files(self):
        out=MODULE.verify_manifest(self.root,self.manifest_path,{"wav":1,"raw":1,"bik":1})
        self.assertEqual(out,{"counts":{"wav":1,"raw":1,"bik":1},"files":3,"bytes":19})

    def test_rejects_tampered_payload(self):
        (self.root / "fx/music/theme.raw").write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError,"SHA-256 mismatch"):
            MODULE.verify_manifest(self.root,self.manifest_path,{"wav":1,"raw":1,"bik":1})

    def test_rejects_path_traversal(self):
        self.manifest["assets"][0]["target_path"]="../escape.raw"
        self.write_manifest()
        with self.assertRaisesRegex(ValueError,"unsafe target path"):
            MODULE.verify_manifest(self.root,self.manifest_path,{"wav":1,"raw":1,"bik":1})

    def test_requires_disclosure_of_missing_music_references(self):
        self.manifest["source_summary"]["missing_music_references"]=[]
        self.write_manifest()
        with self.assertRaisesRegex(ValueError,"four missing PE music"):
            MODULE.verify_manifest(self.root,self.manifest_path,{"wav":1,"raw":1,"bik":1})


if __name__ == "__main__":
    unittest.main(verbosity=2)
