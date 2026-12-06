#!/usr/bin/env python3
"""Enforce a code-only public repository and private-only Stronghold assets."""
from __future__ import annotations
import subprocess, sys
from pathlib import Path
FORBIDDEN={".rar",".r00",".r01",".7z",".pak",".gm1",".tgx",".map",".bik",".aud"}
def main() -> int:
    result=subprocess.run(["git","ls-tree","-r","-z","--full-tree","HEAD"],check=True,stdout=subprocess.PIPE)
    payloads=[]
    for raw in result.stdout.split(b"\0"):
        if not raw: continue
        _, raw_path=raw.split(b"\t",1)
        path=raw_path.decode("utf-8","strict")
        if Path(path).suffix.lower() in FORBIDDEN: payloads.append(path)
    if payloads:
        print("FAIL: proprietary game payloads are tracked in the public repository:",file=sys.stderr)
        print("\n".join(sorted(payloads)),file=sys.stderr)
        return 1
    print("PASS: public Git tree contains no tracked game archives or binary game payloads")
    return 0
if __name__=="__main__": raise SystemExit(main())
