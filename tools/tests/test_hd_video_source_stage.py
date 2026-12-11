import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "stage_hd_video_source.py"
SPEC = importlib.util.spec_from_file_location("stage_hd_video_source", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


def make_fixture(root: Path):
    source = root / "source"
    source.mkdir()
    data = {
        "intro.webm": b"\x1a\x45\xdf\xa3vp8-audio",
        "video-only" + ".webm": b"\x1a\x45\xdf\xa3vp8-no-audio",
    }
    rows = []
    for name, payload in data.items():
        path = source / name
        path.write_bytes(payload)
        streams = [{"codec_type": "video", "codec_name": "vp8"}]
        if name == "intro.webm":
            streams.append({"codec_type": "audio", "codec_name": "vorbis"})
        rows.append({
            "path": name,
            "bytes": len(payload),
            "sha256": MODULE.sha256_file(path),
            "header": {"container": "WebM/EBML"},
            "ffprobe": {"status": "PASS", "streams": streams},
        })
    audit = {
        "schema": "stronghold_hd_video_media_audit_v1",
        "repository_revision": "fixture",
        "source_set": {
            "id": "HD_VIDEO", "volume_count": 21,
            "rar_crc_test": "PASS", "extraction": "PASS",
            "stored_bytes": 123,
        },
        "extraction": {"files": rows},
    }
    return source, audit


class HdVideoSourceStageTests(unittest.TestCase):
    def test_stages_source_only_webm_and_verifies_manifest(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source, audit = make_fixture(root)
            audit_path = root / "audit.json"
            audit_path.write_text(json.dumps(audit), encoding="utf-8")
            records, summary = MODULE.validate_audit(audit, source, expected_count=2)
            self.assertEqual(summary["files"], 2)
            data = root / "GameData"
            staged = MODULE.stage_records(source, data, records)
            MODULE.write_manifest(data, summary, staged, audit_path, "fixture")
            verified = MODULE.verify_video_manifest(data, expected_count=2)
            self.assertEqual(verified["files"], 2)
            self.assertFalse(verified["runtime_promoted"])
            self.assertTrue((data / "video-source" / "intro.webm").is_file())
            manifest = json.loads((data / MODULE.MANIFEST_NAME).read_text(encoding="utf-8"))
            self.assertFalse(manifest["runtime"]["playback_supported"])

    def test_refuses_non_vp8_video_stream(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source, audit = make_fixture(root)
            audit["extraction"]["files"][0]["ffprobe"]["streams"][0]["codec_name"] = "vp9"
            with self.assertRaisesRegex(ValueError, "VP8"):
                MODULE.validate_audit(audit, source, expected_count=2)

    def test_refuses_unsafe_path_and_hash_mismatch(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source, audit = make_fixture(root)
            audit["extraction"]["files"][0]["path"] = "../escape.webm"
            with self.assertRaisesRegex(ValueError, "unsafe"):
                MODULE.validate_audit(audit, source, expected_count=2)
            (root / "second").mkdir()
            source, audit = make_fixture(root / "second")
            audit["extraction"]["files"][0]["sha256"] = "0" * 64
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                MODULE.validate_audit(audit, source, expected_count=2)

    def test_refuses_to_overwrite_different_existing_video(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source, audit = make_fixture(root)
            records, _ = MODULE.validate_audit(audit, source, expected_count=2)
            data = root / "GameData"
            target = data / "video-source" / "intro.webm"
            target.parent.mkdir(parents=True)
            target.write_bytes(b"different")
            with self.assertRaisesRegex(ValueError, "overwrite"):
                MODULE.stage_records(source, data, records)


if __name__ == "__main__":
    unittest.main(verbosity=2)
