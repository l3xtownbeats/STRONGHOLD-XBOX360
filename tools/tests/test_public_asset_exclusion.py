#!/usr/bin/env python3
"""Allow only locked source archives under ARHIVE; prohibit them in release packaging."""
from __future__ import annotations
import json, subprocess, sys
from pathlib import Path
FORBIDDEN_SUFFIXES={".rar",".r00",".r01",".7z",".pak",".gm1",".tgx",".map",".bik",".aud"}
result=subprocess.run(["git","ls-tree","-r","-z","--full-tree","HEAD"],check=True,stdout=subprocess.PIPE)
tracked=[]
for raw in result.stdout.split(b"\0"):
 if raw:
  _,raw_path=raw.split(b"\t",1)
  tracked.append(Path(raw_path.decode("utf-8",errors="strict")))
payloads=sorted(str(p) for p in tracked if p.suffix.lower() in FORBIDDEN_SUFFIXES)
outside=[p for p in payloads if not p.startswith("ARHIVE/")]
if outside:
 print("FAIL: source payloads are only permitted in the locked ARHIVE source folder:",file=sys.stderr);print("\n".join(outside),file=sys.stderr);sys.exit(1)
lock=json.loads(Path("ARHIVE_LOCK.json").read_text(encoding="utf-8"))
expected=sorted(item["path"] for item in lock["tracked_files"] if item["path"].endswith(".rar"))
if payloads!=expected or len(payloads)!=len(expected):
 print(f"FAIL: tracked source payloads differ from lock expected={len(expected)} actual={len(payloads)}",file=sys.stderr);sys.exit(1)
for name in lock["release_exclusion"]["package_scripts"]:
 script=Path(name).read_text(encoding="utf-8")
 if "ARHIVE/" in script or ".rar" in script.lower() or ".r00" in script.lower():
  print(f"FAIL: release packager references source archives: {name}",file=sys.stderr);sys.exit(1)
 if "StrongholdHD.xex" not in script:
  print(f"FAIL: release packager does not stage StrongholdHD.xex: {name}",file=sys.stderr);sys.exit(1)
print(f"PASS: {len(payloads)} owner-authorized source RAR volumes match ARHIVE_LOCK and remain excluded from release packagers")
