#!/usr/bin/env python3
"""Exercise the source archive blob lock against synthetic RAR changes."""
from __future__ import annotations
import json, subprocess, sys, tempfile
from pathlib import Path
SCRIPT=Path("tools/research/verify_archive_lock.py").resolve()
WORKFLOW=Path(".github/workflows/archive-lock.yml").read_text(encoding="utf-8")
assert "SOURCE ARCHIVE LOCK" in WORKFLOW
def git(root:Path,*args:str)->str:
 r=subprocess.run(["git",*args],cwd=root,capture_output=True,text=True,check=False)
 assert r.returncode==0,r.stderr
 return r.stdout.strip()
def entry(root:Path,path:str,set_name:str|None=None)->dict:
 f=root/path
 return {"path":path,"mode":"100644","git_blob_sha1":git(root,"hash-object",str(f)),"size_bytes":f.stat().st_size,**({"set":set_name} if set_name else {})}
def run(root:Path)->subprocess.CompletedProcess[str]:
 return subprocess.run([sys.executable,str(SCRIPT),"--lock",str(root/"ARHIVE_LOCK.json"),"--ref","HEAD"],cwd=root,capture_output=True,text=True,check=False)
with tempfile.TemporaryDirectory(prefix="stronghold-source-archive-lock-") as temp:
 root=Path(temp);git(root,"init","-q");git(root,"config","user.name","Source Archive Lock Test");git(root,"config","user.email","source-lock@example.invalid")
 (root/"ARHIVE").mkdir();(root/"ARHIVE/README.md").write_text("owner-authorized inputs; excluded from release\\n",encoding="utf-8")
 (root/"ARHIVE/Stronghold HD.part01.rar").write_bytes(b"synthetic hd volume")
 (root/"ARHIVE/Stronghold HD VIDEO.part01.rar").write_bytes(b"synthetic video volume")
 git(root,"add","ARHIVE")
 lock={"schema":3,"policy":"OWNER_AUTHORIZED_SOURCE_ARCHIVES_EXCLUDED_FROM_RELEASE","source_root":"ARHIVE/",
 "archive_sets":[{"id":"HD","filename_pattern":"^ARHIVE/Stronghold HD\\.part[0-9]{2}\\.rar$","volume_count":1},{"id":"HD_VIDEO","filename_pattern":"^ARHIVE/Stronghold HD VIDEO\\.part[0-9]{2}\\.rar$","volume_count":1}],
 "tracked_files":[entry(root,"ARHIVE/README.md"),entry(root,"ARHIVE/Stronghold HD.part01.rar","HD"),entry(root,"ARHIVE/Stronghold HD VIDEO.part01.rar","HD_VIDEO")],
 "release_exclusion":{"include_source_archives":False,"primary_executable":"StrongholdHD.xex","forbidden_source_suffixes":[".rar",".r00",".r01"]}}
 (root/"ARHIVE_LOCK.json").write_text(json.dumps(lock,indent=2)+"\\n",encoding="utf-8");git(root,"add","ARHIVE_LOCK.json");git(root,"commit","-qm","locked source volumes")
 passed=run(root);assert passed.returncode==0,passed.stdout+passed.stderr
 (root/"ARHIVE/Stronghold HD.part01.rar").write_bytes(b"tampered volume");git(root,"add","ARHIVE/Stronghold HD.part01.rar");git(root,"commit","-qm","tamper source volume")
 tampered=run(root);assert tampered.returncode==1 and "source archive tree mismatch" in tampered.stderr
print("PASS: source archive lock detects a modified RAR blob")
