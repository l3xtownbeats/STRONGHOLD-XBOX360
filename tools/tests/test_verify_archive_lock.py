#!/usr/bin/env python3
"""Exercise archive lock success, edit/deletion detection, and lock immutability."""
from __future__ import annotations

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path("tools/research/verify_archive_lock.py").resolve()


def run(root: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run([sys.executable, str(SCRIPT), *args], cwd=root,
                          capture_output=True, text=True, check=False)


def git(root: Path, *args: str) -> str:
    result = subprocess.run(["git", *args], cwd=root, capture_output=True,
                            text=True, check=False)
    assert result.returncode == 0, result.stderr
    return result.stdout.strip()


def write_archive_fixture(root: Path) -> None:
    files = []
    for prefix, count, width in (
        ("MAP + GM1 + TGX ED", 32, 2),
        ("Stronghold", 28, 2),
        ("binks", 3, 1),
    ):
        for number in range(1, count + 1):
            suffix = f"{number:0{width}d}"
            relative = f"ARHIVE/{prefix}.part{suffix}.rar"
            path = root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            payload = f"fixture archive volume: {relative}\n".encode()
            path.write_bytes(payload)
            blob_sha = hashlib.sha1(
                b"blob " + str(len(payload)).encode() + b"\0" + payload
            ).hexdigest()
            files.append({"path":relative,"git_blob_sha1":blob_sha,"size_bytes":len(payload),"mode":"100644"})
    meta = root / "ARHIVE/README.md"
    meta.write_text("protected archive metadata\n",encoding="utf-8")
    payload=meta.read_bytes()
    files.append({"path":"ARHIVE/README.md","git_blob_sha1":hashlib.sha1(
        b"blob "+str(len(payload)).encode()+b"\0"+payload).hexdigest(),"size_bytes":len(payload),"mode":"100644"})
    lock = {
        "schema":1,"policy":"IMMUTABLE_SOURCE_ARCHIVE_TREE","created_from_commit":"test",
        "archive_volume_count":63,
        "total_archive_bytes":sum(item["size_bytes"] for item in files if item["path"].endswith(".rar")),
        "sets":[
            {"name":"MAP + GM1 + TGX ED","prefix":"ARHIVE/MAP + GM1 + TGX ED.part","suffix":".rar","expected_volumes":32},
            {"name":"Stronghold","prefix":"ARHIVE/Stronghold.part","suffix":".rar","expected_volumes":28},
            {"name":"binks","prefix":"ARHIVE/binks.part","suffix":".rar","expected_volumes":3},
        ],
        "protected_tree":files,
    }
    (root/"ARHIVE_LOCK.json").write_text(json.dumps(lock,indent=2)+"\n",encoding="utf-8")


with tempfile.TemporaryDirectory(prefix="stronghold-archive-lock-") as temporary:
    root=Path(temporary)
    git(root,"init","-q")
    git(root,"config","user.name","Archive Lock Test")
    git(root,"config","user.email","archive-lock@example.invalid")
    write_archive_fixture(root)
    git(root,"add","ARHIVE","ARHIVE_LOCK.json")
    git(root,"commit","-qm","archive baseline")
    baseline=git(root,"rev-parse","HEAD")

    passed=run(root,"--base-ref",baseline)
    assert passed.returncode==0,passed.stdout+passed.stderr

    # Removing a volume must fail at both immutable tree and lock checks.
    (root/"ARHIVE/Stronghold.part01.rar").unlink()
    git(root,"add","-A","ARHIVE")
    git(root,"commit","-qm","delete protected source")
    deleted=run(root)
    assert deleted.returncode==1 and "deleted/missing" in deleted.stderr

    # A pristine archive with a modified lock is also rejected after baseline.
    root2=Path(temporary)/"lock-change"
    root2.mkdir()
    git(root2,"init","-q")
    git(root2,"config","user.name","Archive Lock Test")
    git(root2,"config","user.email","archive-lock@example.invalid")
    write_archive_fixture(root2)
    git(root2,"add","ARHIVE","ARHIVE_LOCK.json")
    git(root2,"commit","-qm","archive baseline")
    baseline2=git(root2,"rev-parse","HEAD")
    lock_path=root2/"ARHIVE_LOCK.json"
    data=json.loads(lock_path.read_text())
    data["created_from_commit"]="weakened-lock-marker"
    lock_path.write_text(json.dumps(data)+"\n")
    git(root2,"add","ARHIVE_LOCK.json")
    git(root2,"commit","-qm","weaken archive lock")
    changed=run(root2,"--base-ref",baseline2)
    assert changed.returncode==1 and "ARHIVE_LOCK.json must never be weakened" in changed.stderr

print("PASS: deletion and weakened archive lock are rejected")
