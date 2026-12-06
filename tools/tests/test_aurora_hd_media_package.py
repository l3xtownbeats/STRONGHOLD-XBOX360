from __future__ import annotations
import hashlib
import json
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
PACKAGE = REPO_ROOT / "tools" / "release" / "package_aurora.sh"
PINNED_EXE_SHA = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
MISSING = [
    "demopiece 22k.raw",
    "german_easter1.raw",
    "stainedglass3.raw",
    "strhld2_22k.raw",
]


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def build_full_manifest(data: Path) -> dict:
    payloads = [
        ("fx/music/theme.raw", b"raw"),
        ("fx/speech/voice.wav", b"RIFFwave"),
        ("binks/intro.bik", b"BIKvideo"),
    ]
    payloads.extend(
        (f"fx/speech/voice_{index:04d}.wav", b"wav-fixture")
        for index in range(1932)
    )
    payloads.extend(
        (f"fx/music/theme_{index:02d}.raw", b"raw-fixture")
        for index in range(40)
    )
    payloads.extend(
        (f"binks/clip_{index:03d}.bik", b"bik-fixture")
        for index in range(94)
    )
    assets = []
    for relative, payload in payloads:
        path = data / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(payload)
        assets.append({
            "target_path": relative,
            "size_bytes": len(payload),
            "sha256": sha(payload),
        })
    total = sum(item["size_bytes"] for item in assets)
    manifest = {
        "schema": "stronghold_hd_owner_media_manifest_v1",
        "source_executable_sha256": PINNED_EXE_SHA,
        "source_summary": {"missing_music_references": MISSING},
        "staged_summary": {"files": len(assets), "bytes": total},
        "assets": assets,
    }
    (data / "HD_MEDIA_SHA256.json").write_text(
        json.dumps(manifest), encoding="utf-8"
    )
    return manifest


class AuroraHdMediaPackageTests(unittest.TestCase):
    def test_aurora_zip_validates_and_contains_staged_media(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            install = root / "StrongholdHD"
            install.mkdir(parents=True)
            data = install / "GameData"
            (install / "StrongholdHD.xex").write_bytes(b"XEX2" + bytes(32))
            build_full_manifest(data)
            output=root / "StrongholdHD_Aurora.zip"
            result=subprocess.run(
                ["bash",str(PACKAGE),str(install),str(output)],
                cwd=REPO_ROOT,text=True,capture_output=True,check=False
            )
            self.assertEqual(result.returncode,0,msg=result.stdout+"\n"+result.stderr)
            self.assertIn("HD_MEDIA_MANIFEST_PASS",result.stdout)
            self.assertTrue(output.is_file())
            with zipfile.ZipFile(output) as archive:
                names=set(archive.namelist())
                self.assertIn("StrongholdHD/GameData/fx/music/theme.raw",names)
                self.assertIn("StrongholdHD/GameData/fx/speech/voice.wav",names)
                self.assertIn("StrongholdHD/GameData/binks/intro.bik",names)
                self.assertEqual(sum(name.lower().endswith(".xex") for name in names),1)

    def test_aurora_packaging_rejects_staged_media_tampering(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            install = root / "StrongholdHD"
            install.mkdir(parents=True)
            data = install / "GameData"
            (install / "StrongholdHD.xex").write_bytes(b"XEX2" + bytes(32))
            build_full_manifest(data)
            (data / "fx/music/theme.raw").write_bytes(b"bad")
            output=root / "StrongholdHD_Aurora.zip"
            result=subprocess.run(
                ["bash",str(PACKAGE),str(install),str(output)],
                cwd=REPO_ROOT,text=True,capture_output=True,check=False
            )
            self.assertNotEqual(result.returncode,0)
            self.assertIn("SHA-256 mismatch",result.stderr)
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main(verbosity=2)
