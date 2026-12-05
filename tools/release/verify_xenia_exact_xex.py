#!/usr/bin/env python3
"""Bind Xenia guest TITLE_START evidence to the exact GATE-A StrongholdHD.xex hash."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path

TITLE_START = re.compile(r"STRONGHOLD INFO operation=TITLE_START status=0x00000000")
SHA256_LINE = re.compile(
    r"^StrongholdHD[.]xex:\\s+(\\d+) bytes SHA256=([0-9a-f]{64})$",
    re.MULTILINE,
)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def verify(*, log_path: Path, xex_path: Path, build_hash_log: Path,
           source_head: str, xenia_revision: str, exit_status: int) -> dict[str, object]:
    if xex_path.name != "StrongholdHD.xex":
        raise ValueError("Xenia exact-artifact check must run StrongholdHD.xex")
    if not re.fullmatch(r"[0-9a-f]{40}", source_head):
        raise ValueError("source HEAD must be a full 40-character Git commit SHA")
    if not re.fullmatch(r"[0-9a-f]{7,40}", xenia_revision):
        raise ValueError("Xenia revision must be a pinned hexadecimal commit/tag")
    if exit_status not in (0, 124):
        raise ValueError(f"Xenia exited with status {exit_status}; only normal exit or bounded timeout is accepted")
    if not xex_path.is_file() or xex_path.stat().st_size < 4:
        raise ValueError("StrongholdHD.xex is missing or too small")
    xex_size = xex_path.stat().st_size
    with xex_path.open("rb") as stream:
        magic = stream.read(4)
    if magic != b"XEX2":
        raise ValueError("StrongholdHD.xex does not have XEX2 magic")
    xex_sha256 = sha256_file(xex_path)
    if not build_hash_log.is_file():
        raise ValueError("GATE-A build hash log is missing")
    build_match = SHA256_LINE.search(build_hash_log.read_text(encoding="utf-8", errors="replace"))
    if build_match is None:
        raise ValueError("GATE-A build hash log has no StrongholdHD.xex identity row")
    if (int(build_match.group(1)), build_match.group(2)) != (xex_size, xex_sha256):
        raise ValueError("downloaded StrongholdHD.xex does not match the GATE-A build hash log")
    if not log_path.is_file() or log_path.stat().st_size == 0:
        raise ValueError("Xenia guest log is missing or empty")
    guest_text = log_path.read_text(encoding="utf-8", errors="replace")
    if TITLE_START.search(guest_text) is None:
        raise ValueError("Xenia guest log does not contain the successful TITLE_START marker")
    return {
        "schema": "stronghold-xenia-exact-xex-v1",
        "source_head": source_head,
        "xenia_revision": xenia_revision,
        "xenia_exit_status": exit_status,
        "execution_claim": "XEX main entry reached; TITLE_START guest marker observed",
        "gameplay_claim": False,
        "xex_name": xex_path.name,
        "xex_magic": magic.decode("ascii"),
        "xex_bytes": xex_size,
        "xex_sha256": xex_sha256,
        "gate_a_hash_log_match": True,
        "guest_log_name": log_path.name,
        "guest_log_sha256": sha256_file(log_path),
        "title_start_marker": True,
        "accepted": True,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path, required=True)
    parser.add_argument("--xex", type=Path, required=True)
    parser.add_argument("--build-hash-log", type=Path, required=True)
    parser.add_argument("--source-head", required=True)
    parser.add_argument("--xenia-revision", required=True)
    parser.add_argument("--exit-status", type=int, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        report = verify(
            log_path=args.log, xex_path=args.xex, build_hash_log=args.build_hash_log,
            source_head=args.source_head, xenia_revision=args.xenia_revision,
            exit_status=args.exit_status,
        )
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\\n", encoding="utf-8")
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"XENIA_EXACT_XEX_PASS source_head={report['source_head']} bytes={report['xex_bytes']} sha256={report['xex_sha256']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
