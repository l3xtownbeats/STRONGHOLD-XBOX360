#!/usr/bin/env python3
"""Exercise the public code-only policy with synthetic repository trees."""
from __future__ import annotations
import subprocess, sys, tempfile
from pathlib import Path
SCRIPT=Path("tools/research/verify_archive_lock.py").resolve()
WORKFLOW=Path(".github/workflows/fast-track.yml").read_text(encoding="utf-8")
assert "PUBLIC SOURCE POLICY" in WORKFLOW
def git(root:Path,*args:str)->str:
    r=subprocess.run(["git",*args],cwd=root,capture_output=True,text=True,check=False)
    assert r.returncode==0,r.stderr
    return r.stdout.strip()
def run(root:Path)->subprocess.CompletedProcess[str]:
    return subprocess.run([sys.executable,str(SCRIPT),"--ref","HEAD"],cwd=root,capture_output=True,text=True,check=False)
with tempfile.TemporaryDirectory(prefix="stronghold-public-source-policy-") as temp:
    root=Path(temp)
    git(root,"init","-q")
    git(root,"config","user.name","Public Source Policy Test")
    git(root,"config","user.email","public-policy@example.invalid")
    (root/"src").mkdir()
    (root/"src/main.c").write_text("int main(void) { return 0; }\n",encoding="utf-8")
    git(root,"add","src/main.c")
    git(root,"commit","-qm","code-only public tree")
    clean=run(root)
    assert clean.returncode==0,clean.stdout+clean.stderr
    (root/"ARHIVE").mkdir()
    (root/"ARHIVE/Stronghold HD.part01.rar").write_bytes(b"synthetic proprietary archive")
    git(root,"add","ARHIVE/Stronghold HD.part01.rar")
    git(root,"commit","-qm","add forbidden synthetic archive")
    forbidden=run(root)
    assert forbidden.returncode==1 and "proprietary game payloads are tracked" in forbidden.stderr,forbidden.stdout+forbidden.stderr
print("PASS: code-only public tree accepted; synthetic RAR payload rejected")
