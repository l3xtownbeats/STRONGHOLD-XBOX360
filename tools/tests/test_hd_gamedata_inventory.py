import tempfile
import unittest
from pathlib import Path
import importlib.util

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "verify_hd_gamedata_inventory.py"
SPEC = importlib.util.spec_from_file_location("verify_hd_gamedata_inventory", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)
audit_gamedata = MODULE.audit_gamedata
sha256_file = MODULE.sha256_file


class HdGameDataInventoryTests(unittest.TestCase):
    def test_confirms_byte_identical_original_maps_gm1_tgx_and_pe_image(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "Stronghold HD"
            data = root / "GameData"
            (source / "maps").mkdir(parents=True)
            (source / "gm").mkdir()
            (source / "gfx").mkdir()
            (source / "maps" / "mission1.map").write_bytes(b"map")
            (source / "gm" / "terrain.gm1").write_bytes(b"gm1")
            (source / "gfx" / "font.tgx").write_bytes(b"tgx")
            exe = source / "Stronghold.exe"
            exe.write_bytes(b"fixture-pe")
            (source / "PC_ONLY.dll").write_bytes(b"pc")
            data.mkdir()
            for path in (source / "maps" / "mission1.map", source / "gm" / "terrain.gm1", source / "gfx" / "font.tgx"):
                target = data / path.relative_to(source)
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(path.read_bytes())
            (data / "Stronghold.exe.bin").write_bytes(b"fixture-pe")
            report = audit_gamedata(
                source, data,
                exe_bytes=len(b"fixture-pe"),
                exe_sha256=sha256_file(exe),
                expected_map_count=1,
                expected_gm1_count=1,
                expected_tgx_count=1,
            )
            self.assertEqual((report["maps"], report["gm1"], report["tgx"]), (1, 1, 1))
            self.assertEqual(len(report["map_catalog"]), 1)
            self.assertEqual(report["map_catalog"][0]["name"], "mission1")
            self.assertEqual(report["map_catalog"][0]["kind"], "numbered_mission_map")
            self.assertEqual(report["excluded_pc_binary_count"], 2)  # .exe + .dll

    def test_requires_complete_original_hd_resource_counts(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "Stronghold HD"
            data = root / "GameData"
            (source / "maps").mkdir(parents=True)
            (source / "gm").mkdir()
            (source / "gfx").mkdir()
            (source / "maps" / "one.map").write_bytes(b"map")
            (source / "gm" / "one.gm1").write_bytes(b"gm1")
            (source / "gfx" / "one.tgx").write_bytes(b"tgx")
            exe = source / "Stronghold.exe"
            exe.write_bytes(b"fixture-pe")
            data.mkdir()
            for path in (source / "maps" / "one.map", source / "gm" / "one.gm1", source / "gfx" / "one.tgx"):
                target = data / path.relative_to(source)
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(path.read_bytes())
            (data / "Stronghold.exe.bin").write_bytes(b"fixture-pe")
            with self.assertRaisesRegex(ValueError, "resource counts mismatch"):
                audit_gamedata(
                    source, data,
                    exe_bytes=len(b"fixture-pe"),
                    exe_sha256=sha256_file(exe),
                    expected_map_count=2,
                    expected_gm1_count=1,
                    expected_tgx_count=1,
                )

    def test_detects_missing_or_modified_core_asset(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "Stronghold HD"
            data = root / "GameData"
            (source / "maps").mkdir(parents=True)
            (source / "gm").mkdir()
            (source / "gfx").mkdir()
            for name, payload in [
                ("maps/a.map", b"map"),
                ("gm/a.gm1", b"gm1"),
                ("gfx/a.tgx", b"tgx"),
            ]:
                (source / name).write_bytes(payload)
                target = data / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(payload)
            exe = source / "Stronghold.exe"
            exe.write_bytes(b"fixture-pe")
            data.mkdir(exist_ok=True)
            (data / "Stronghold.exe.bin").write_bytes(b"fixture-pe")
            target = data / "maps" / "a.map"
            target.write_bytes(b"corrupt")
            with self.assertRaisesRegex(ValueError, "not a byte-identical"):
                audit_gamedata(
                    source, data,
                    exe_bytes=len(b"fixture-pe"),
                    exe_sha256=sha256_file(exe),
                    expected_map_count=1,
                    expected_gm1_count=1,
                    expected_tgx_count=1,
                )


if __name__ == "__main__":
    unittest.main(verbosity=2)
