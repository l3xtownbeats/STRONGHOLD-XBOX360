import importlib.util
import json
import tempfile
import unittest
from collections import Counter
from pathlib import Path, PurePosixPath

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "stage_hd_fatx_layout.py"
SPEC = importlib.util.spec_from_file_location("stage_hd_fatx_layout", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC and SPEC.loader
SPEC.loader.exec_module(MODULE)


class HdFatxLayoutTests(unittest.TestCase):
    def test_short_cyrillic_and_long_names_are_aliased_byte_for_byte(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            source = base / "source"
            source.mkdir()
            maps = source / "maps"
            maps.mkdir()
            payloads = {
                "Стена к стене.map": b"map-one-original",
                "User Created Map - Bridge Across The River.map": b"map-two-original",
                "mission1.map": b"map-three-original",
                "m00001.map": b"alias-collision-original",
                "Карта.map": b"map-five-original",
            }
            for name, data in payloads.items():
                (maps / name).write_bytes(data)
            plan = MODULE.build_plan(source)
            by_logical = {row["logical_path"]: row for row in plan}
            self.assertEqual(len(plan), len(payloads))
            self.assertTrue(by_logical["maps/mission1.map"]["physical_path"] == "maps/mission1.map")
            self.assertTrue(by_logical["maps/Стена к стене.map"]["renamed"])
            self.assertTrue(by_logical["maps/Карта.map"]["renamed"])
            self.assertTrue(by_logical["maps/User Created Map - Bridge Across The River.map"]["renamed"])
            self.assertNotEqual(
                by_logical["maps/Стена к стене.map"]["physical_path"].casefold(),
                "maps/m00001.map",
            )
            out = base / "staged"
            report = MODULE.stage_tree(source, out, plan, 37, 200)
            self.assertEqual(report["renamed_maps"], 3)
            self.assertTrue(report["payload_bytes_unchanged"])
            for logical, original in payloads.items():
                row = by_logical[f"maps/{logical}"]
                staged = out / "data" / row["physical_path"]
                self.assertEqual(staged.read_bytes(), original)
            table = (out / "fatx_paths.tsv").read_bytes()
            self.assertIn("Стена к стене.map".encode("cp1251"), table)
            map_rows = [row for row in table.splitlines() if row.startswith(b"maps/")]
            self.assertEqual(len(map_rows), 3)
            self.assertTrue(all(len(row.split(b"\\t")) == 3 for row in map_rows))
            manifest = json.loads((out / "fatx_manifest.json").read_text(encoding="utf-8"))
            self.assertEqual(manifest["files"], 5)
            self.assertEqual(manifest["renamed"], 3)

    def test_overfull_gfx_directory_is_sharded_and_byte_identical(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            source = base / "source"
            gfx = source / "gfx"
            gfx.mkdir(parents=True)
            payloads = {}
            for index in range(513):
                name = f"asset_{index:03d}.tgx"
                content = f"original-payload-{index:03d}".encode("ascii")
                payloads[name] = content
                (gfx / name).write_bytes(content)

            plan = MODULE.build_plan(source)
            physical_parents = Counter(
                PurePosixPath(row["physical_path"]).parent.as_posix()
                for row in plan
            )
            self.assertEqual(len(plan), 513)
            self.assertEqual(sorted(physical_parents.values()), [33, 240, 240])
            self.assertEqual(set(physical_parents), {
                "gfx/g0001", "gfx/g0002", "gfx/g0003"
            })
            self.assertTrue(all(row["directory_shard"] is not None for row in plan))
            self.assertTrue(all(row["renamed"] for row in plan))

            out = base / "staged"
            report = MODULE.stage_tree(source, out, plan, 37, 200)
            self.assertEqual(report["max_entries_per_directory"], 240)
            self.assertLessEqual(report["max_observed_directory_entries"], 240)
            self.assertEqual(
                [item["files"] for item in report["directory_shards"]["gfx"]],
                [240, 240, 33],
            )
            self.assertLess(report["mapping_file_bytes"], 64 * 1024)
            table_rows = [
                row for row in (out / "fatx_paths.tsv").read_bytes().splitlines()
                if row and not row.startswith(b"#")
            ]
            self.assertEqual(len(table_rows), 513)
            self.assertTrue(all(len(row.split(b"\\t")) == 3 for row in table_rows))
            for row in plan:
                staged = out / "data" / row["physical_path"]
                self.assertEqual(staged.read_bytes(), payloads[Path(row["logical_path"]).name])

    def test_overfull_directory_with_subdirectories_fails_closed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "src"
            root.mkdir()
            crowded = root / "crowded"
            crowded.mkdir()
            (crowded / "nested").mkdir()
            for index in range(240):
                (crowded / f"asset_{index:03d}.bin").write_bytes(b"x")
            with self.assertRaisesRegex(ValueError, "unsupported recursive sharding"):
                MODULE.build_plan(root)

    def test_unsupported_directory_aliases_fail_closed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "src"
            nested = root / "Русские игровые ресурсы"
            nested.mkdir(parents=True)
            (nested / "resource.tgx").write_bytes(b"resource")
            with self.assertRaisesRegex(ValueError, "directory aliasing is not enabled"):
                MODULE.build_plan(root)

    def test_unsupported_guest_codepage_fails_closed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "src"
            root.mkdir()
            (root / "maps").mkdir()
            (root / "maps" / "Emoji-😀.map").write_bytes(b"x")
            with self.assertRaises(ValueError):
                MODULE.build_plan(root)

    def test_case_insensitive_target_collision_fails_closed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "src"
            (root / "maps").mkdir(parents=True)
            (root / "maps" / "Mission.map").write_bytes(b"a")
            (root / "maps" / "mission.MAP").write_bytes(b"b")
            with self.assertRaises(ValueError):
                MODULE.build_plan(root)


if __name__ == "__main__":
    unittest.main()
