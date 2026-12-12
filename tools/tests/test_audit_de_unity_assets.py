#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import importlib.util
from pathlib import Path
from types import SimpleNamespace

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_de_unity_assets.py"
spec = importlib.util.spec_from_file_location("audit_de_unity_assets", SCRIPT)
module = importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(module)


def test_mono_script_identity_is_preserved():
    row = module.summarize_mono_script(SimpleNamespace(
        m_ClassName="MissionMapLoader",
        m_Namespace="Stronghold.Data",
        m_AssemblyName="Assembly-CSharp",
    ), 77)
    assert row == {
        "path_id": 77,
        "class_name": "MissionMapLoader",
        "namespace": "Stronghold.Data",
        "assembly_name": "Assembly-CSharp",
    }


def test_mono_behaviour_head_disables_strict_size_check():
    class FakeObject:
        def __init__(self):
            self.check_read = None

        def read(self, check_read=True):
            self.check_read = check_read
            return SimpleNamespace(m_Name="GameMap")

    obj = FakeObject()
    data = module.read_mono_behaviour_head(obj)
    assert obj.check_read is False
    assert data.m_Name == "GameMap"


def test_pointer_identity_accepts_unitypy_field_names():
    identity = module.pointer_identity(SimpleNamespace(
        m_FileID=0,
        m_PathID=12345,
    ))
    assert identity == {"file_id": 0, "path_id": 12345}


def test_text_asset_is_hashed_and_preview_is_bounded():
    payload = b"campaign=1\\nmission=2\\n" + (b"x" * 400)
    row = module.summarize_text_asset(SimpleNamespace(
        m_Name="campaign_index",
        m_Script=payload,
    ), 88)
    assert row["path_id"] == 88
    assert row["name"] == "campaign_index"
    assert row["bytes"] == len(payload)
    assert row["sha256"] == hashlib.sha256(payload).hexdigest()
    assert len(row["utf8_preview"]) <= 256


def test_mono_behaviour_reports_script_and_semantic_fields_only():
    row = module.summarize_mono_behaviour(
        SimpleNamespace(
            m_Name="MissionRoot",
            m_EditorClassIdentifier="Stronghold.Data.MissionRoot",
        ),
        99,
        {"target_type": "MonoScript", "class_name": "MissionRoot"},
        {
            "m_Name": "MissionRoot",
            "missionId": 4,
            "mapPath": "maps/mission04",
            "missionBlob": bytes([1, 2, 3]),
            "unrelated": "not copied",
        },
        {"file_id": 0, "path_id": 7},
    )
    assert row["script"]["class_name"] == "MissionRoot"
    assert row["game_object"] == {"file_id": 0, "path_id": 7}
    assert "missionId" in row["semantic_values"]
    assert row["semantic_values"]["mapPath"] == "maps/mission04"
    assert row["semantic_values"]["missionBlob"] == {
        "bytes": 3,
        "sha256": hashlib.sha256(bytes([1, 2, 3])).hexdigest(),
    }
    assert "unrelated" not in row["semantic_values"]
    assert row["serialized_field_names"] == [
        "m_Name", "mapPath", "missionBlob", "missionId", "unrelated"
    ]


test_mono_script_identity_is_preserved()
test_mono_behaviour_head_disables_strict_size_check()
test_pointer_identity_accepts_unitypy_field_names()
test_text_asset_is_hashed_and_preview_is_bounded()
test_mono_behaviour_reports_script_and_semantic_fields_only()
print("PASS: DE Unity gameplay-object inventory summaries")
