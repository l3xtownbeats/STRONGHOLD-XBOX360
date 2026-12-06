#!/usr/bin/env python3
"""Inventory a fully CRC-tested Stronghold DE multipart RAR extraction."""
from __future__ import annotations
import argparse
import collections
import hashlib
import json
from pathlib import Path

WATCH_EXTENSIONS = {
    ".assets", ".ress", ".bundle", ".assetbundle", ".gm1", ".tgx",
    ".map", ".png", ".wav", ".ogg", ".mp3", ".bank", ".wem", ".bik",
    ".mp4", ".ttf", ".otf"
}

def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--rar-tested", action="store_true")
    args = ap.parse_args()
    root = args.root.resolve()
    files = [p for p in root.rglob("*") if p.is_file()]
    ext_counts = collections.Counter(p.suffix.lower() for p in files)
    total_bytes = sum(p.stat().st_size for p in files)
    watched = []
    for p in files:
        ext = p.suffix.lower()
        low = p.name.casefold()
        if ext in WATCH_EXTENSIONS or any(k in low for k in ("alltilesprites", "anims1sprites", "treesprites", "body")):
            watched.append({
                "path": p.relative_to(root).as_posix(),
                "bytes": p.stat().st_size,
                "extension": ext,
                "sha256": sha256(p) if ext in {".assets", ".ress", ".bundle", ".assetbundle", ".gm1", ".tgx", ".bik", ".bank", ".wem"} else None,
            })
    assets = [p for p in files if p.suffix.lower() == ".assets"]
    ress = [p for p in files if p.suffix.lower() == ".ress"]
    gm1 = [p for p in files if p.suffix.lower() == ".gm1"]
    unity_summary = {
        "assets_files": len(assets),
        "ress_files": len(ress),
        "bundle_files": sum(ext_counts[e] for e in (".bundle", ".assetbundle")),
        "gm1_files": len(gm1),
        "unitypy": {"status": "NOT_RUN"},
        "object_types": {},
        "texture2d": [],
        "sprite": [],
        "known_atlas_name_hits": [],
    }
    try:
        import UnityPy
        unity_summary["unitypy"]["version"] = getattr(UnityPy, "__version__", "unknown")
        if assets or ress or ext_counts[".bundle"] or ext_counts[".assetbundle"]:
            env = UnityPy.load(str(root))
            type_counts = collections.Counter()
            for obj in env.objects:
                kind = getattr(getattr(obj, "type", None), "name", "UNKNOWN")
                type_counts[kind] += 1
                if kind not in {"Texture2D", "Sprite"}:
                    continue
                try:
                    data = obj.read()
                    name = str(getattr(data, "m_Name", ""))
                    row = {"name": name, "path_id": int(getattr(obj, "path_id", 0))}
                    if kind == "Texture2D":
                        row.update({
                            "width": int(getattr(data, "m_Width", 0)),
                            "height": int(getattr(data, "m_Height", 0)),
                            "texture_format": str(getattr(data, "m_TextureFormat", "")),
                        })
                        stream = getattr(data, "m_StreamData", None)
                        if stream is not None:
                            row["stream"] = {
                                "path": str(getattr(stream, "path", "")),
                                "offset": int(getattr(stream, "offset", 0)),
                                "size": int(getattr(stream, "size", 0)),
                            }
                        unity_summary["texture2d"].append(row)
                    else:
                        rect = getattr(data, "m_Rect", None)
                        pivot = getattr(data, "m_Pivot", None)
                        row["rect"] = {
                            "x": float(getattr(rect, "x", 0)),
                            "y": float(getattr(rect, "y", 0)),
                            "width": float(getattr(rect, "width", 0)),
                            "height": float(getattr(rect, "height", 0)),
                        } if rect is not None else None
                        row["pivot"] = {
                            "x": float(getattr(pivot, "x", 0)),
                            "y": float(getattr(pivot, "y", 0)),
                        } if pivot is not None else None
                        unity_summary["sprite"].append(row)
                except Exception as exc:
                    row = {"name": str(getattr(obj, "path_id", "unknown")), "error": type(exc).__name__}
                    (unity_summary["texture2d"] if kind == "Texture2D" else unity_summary["sprite"]).append(row)
            unity_summary["object_types"] = dict(sorted(type_counts.items()))
            unity_summary["unitypy"]["status"] = "PASS_METADATA_SCAN"
            known = ("alltilesprites", "anims1sprites", "body1sprites", "body2sprites",
                     "body4sprites", "body5sprites", "body7sprites", "body8sprites",
                     "body13sprites", "treesprites")
            names = {x.get("name", "").casefold() for x in unity_summary["texture2d"] + unity_summary["sprite"]}
            unity_summary["known_atlas_name_hits"] = sorted(
                n for n in known if any(n in found for found in names)
            )
        else:
            unity_summary["unitypy"]["status"] = "NO_UNITY_CONTAINERS_FOUND"
    except Exception as exc:
        unity_summary["unitypy"]["status"] = "SCAN_ERROR"
        unity_summary["unitypy"]["error"] = f"{type(exc).__name__}: {exc}"

    report = {
        "schema": 1,
        "purpose": "DE source extraction inventory; no runtime promotion",
        "rar_test": "PASS" if args.rar_tested else "NOT_CLAIMED",
        "extracted_files": len(files),
        "extracted_bytes": total_bytes,
        "extension_counts": dict(sorted(ext_counts.items())),
        "unity": unity_summary,
        "gm1_tgx_map_counts": {"gm1": len(gm1), "tgx": ext_counts[".tgx"], "map": ext_counts[".map"]},
        "watched_files": sorted(watched, key=lambda x: x["path"].casefold())[:500],
        "limitations": [
            "RAR test proves container/entry integrity only",
            "Unity object metadata does not prove visual compatibility or Xbox 360 runtime fitness",
            "No assets are promoted into the runtime by this audit"
        ],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps({
        "rar_test": report["rar_test"],
        "files": len(files),
        "bytes": total_bytes,
        "extensions": report["extension_counts"],
        "unity": {
            "assets": unity_summary["assets_files"],
            "ress": unity_summary["ress_files"],
            "texture2d": len(unity_summary["texture2d"]),
            "sprite": len(unity_summary["sprite"]),
            "known_atlas_hits": unity_summary["known_atlas_name_hits"],
            "scan_status": unity_summary["unitypy"]["status"],
        },
        "gm1": len(gm1),
        "tgx": ext_counts[".tgx"],
        "maps": ext_counts[".map"],
    }, ensure_ascii=False))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
