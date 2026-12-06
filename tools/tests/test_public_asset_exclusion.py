#!/usr/bin/env python3
"""Reject all game payloads from the public Git tree."""
from __future__ import annotations
import json, subprocess, sys
from pathlib import Path
FORBIDDEN_SUFFIXES={".rar",".r00",".r01",".7z",".pak",".gm1",".tgx",".map",".bik",".aud"}
result=subprocess.run(["git","ls-tree","-r","-z","--full-tree","HEAD"],check=True,stdout=subprocess.PIPE)
tracked=[]
for raw in result.stdout.split(b"\0"):
    if raw:
        _,raw_path=raw.split(b"\t",1)
        tracked.append(Path(raw_path.decode("utf-8","strict")))
payloads=sorted(str(p) for p in tracked if p.suffix.lower() in FORBIDDEN_SUFFIXES)
if payloads:
    print("FAIL: proprietary game payloads are tracked in public Git:",file=sys.stderr)
    print("\n".join(payloads),file=sys.stderr)
    sys.exit(1)
for name in ["tools/release/package_distribution.sh","tools/release/package_prerelease.sh","tools/release/package_aurora.sh"]:
    script=Path(name).read_text(encoding="utf-8")
    if "StrongholdHD.xex" not in script:
        print(f"FAIL: release packager does not stage StrongholdHD.xex: {name}",file=sys.stderr)
        sys.exit(1)
print("PASS: public Git tree contains no game payloads; all release packagers stage StrongholdHD.xex")
