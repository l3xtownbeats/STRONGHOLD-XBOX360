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
    ".mp4", ".ttf", ".otf", ".resource", ".pak"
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
    resource_containers = [
        p for p in files
        if p.suffix.lower() in {".assets", ".ress", ".resource", ".pak"}
        or p.name.casefold() in {"level0", "level1", "globalgamemanagers"}
    ]
    file_index = {p.name.casefold(): p for p in files}
    unity_summary = {
        "assets_files": len(assets),
        "ress_files": len(ress),
        "resource_files": sum(p.suffix.lower() == ".resource" for p in files),
        "pak_files": sum(p.suffix.lower() == ".pak" for p in files),
        "bundle_files": sum(ext_counts[e] for e in (".bundle", ".assetbundle")),
        "gm1_files": len(gm1),
        "unitypy": {"status": "NOT_RUN"},
        "object_types": {},
        "texture2d": [],
        "sprite": [],
        "audio_clips": [],
        "audio_summary": {},
        "texture_stream_validation": {},
        "known_atlas_name_hits": [],
    }
    try:
        import UnityPy
        unity_summary["unitypy"]["version"] = getattr(UnityPy, "__version__", "unknown")
        if assets or ress or ext_counts[".bundle"] or ext_counts[".assetbundle"]:
            env = UnityPy.load(str(root))
            type_counts = collections.Counter()
            stream_status = collections.Counter()
            audio_compression = collections.Counter()
            audio_channels = collections.Counter()
            audio_frequency = collections.Counter()
            audio_embedded_bytes = 0
            audio_streamed_bytes = 0
            for obj in env.objects:
                kind = getattr(getattr(obj, "type", None), "name", "UNKNOWN")
                type_counts[kind] += 1
                if kind not in {"Texture2D", "Sprite", "AudioClip"}:
                    continue
                try:
                    data = obj.read()
                    name = str(getattr(data, "m_Name", ""))
                    row = {"name": name, "path_id": int(getattr(obj, "path_id", 0))}
                    if kind == "Texture2D":
                        width = int(getattr(data, "m_Width", 0))
                        height = int(getattr(data, "m_Height", 0))
                        try:
                            texture_format = int(getattr(data, "m_TextureFormat", -1))
                        except (TypeError, ValueError):
                            texture_format = -1
                        row.update({
                            "width": width,
                            "height": height,
                            "texture_format": str(texture_format),
                            "texture_format_name": {
                                4: "RGBA32", 10: "DXT1", 25: "BC7"
                            }.get(texture_format, "UNKNOWN"),
                        })
                        stream = getattr(data, "m_StreamData", None)
                        if stream is not None:
                            stream_path = str(getattr(stream, "path", "") or "")
                            stream_offset = int(getattr(stream, "offset", 0) or 0)
                            stream_size = int(getattr(stream, "size", 0) or 0)
                            stream_row = {
                                "path": stream_path,
                                "offset": stream_offset,
                                "size": stream_size,
                            }
                            if not stream_path:
                                status = "INLINE_OR_EMPTY_PATH"
                            else:
                                candidate = file_index.get(Path(stream_path.replace("\\", "/")).name.casefold())
                                if candidate is None:
                                    status = "MISSING_FILE"
                                elif stream_offset < 0 or stream_size < 0:
                                    status = "INVALID_RANGE"
                                elif stream_offset > candidate.stat().st_size or stream_size > candidate.stat().st_size - stream_offset:
                                    status = "OUT_OF_BOUNDS"
                                else:
                                    status = "RANGE_VALID"
                            stream_row["validation"] = status
                            stream_status[status] += 1
                            row["stream"] = stream_row
                        unity_summary["texture2d"].append(row)
                    elif kind == "Sprite":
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
                        render_data = getattr(data, "m_RD", None)
                        texture_ptr = getattr(render_data, "texture", None) if render_data is not None else None
                        alpha_ptr = getattr(render_data, "alphaTexture", None) if render_data is not None else None
                        row["texture_path_id"] = int(getattr(texture_ptr, "path_id", 0)) if texture_ptr is not None else 0
                        row["alpha_texture_path_id"] = int(getattr(alpha_ptr, "path_id", 0)) if alpha_ptr is not None else 0
                        unity_summary["sprite"].append(row)
                    else:
                        resource = getattr(data, "m_Resource", None)
                        source = str(getattr(resource, "m_Source", "") or "") if resource is not None else ""
                        offset = int(getattr(resource, "m_Offset", 0) or 0) if resource is not None else 0
                        size = int(getattr(resource, "m_Size", 0) or 0) if resource is not None else 0
                        audio_data = getattr(data, "m_AudioData", None)
                        try:
                            embedded_size = len(audio_data) if audio_data is not None else 0
                            magic = bytes(audio_data[:12]).hex() if embedded_size else ""
                        except Exception:
                            embedded_size, magic = 0, ""
                        compression = getattr(data, "m_CompressionFormat", None)
                        channels = getattr(data, "m_Channels", None)
                        frequency = getattr(data, "m_Frequency", None)
                        try:
                            compression_key = str(int(compression))
                        except (TypeError, ValueError):
                            compression_key = str(compression)
                        audio_compression[compression_key] += 1
                        if channels is not None:
                            audio_channels[str(channels)] += 1
                        if frequency is not None:
                            audio_frequency[str(frequency)] += 1
                        audio_embedded_bytes += embedded_size
                        audio_streamed_bytes += size
                        row.update({
                            "length_seconds": float(getattr(data, "m_Length", 0.0) or 0.0),
                            "channels": int(channels) if channels is not None else None,
                            "frequency_hz": int(frequency) if frequency is not None else None,
                            "bits_per_sample": int(getattr(data, "m_BitsPerSample", 0) or 0),
                            "load_type": str(getattr(data, "m_LoadType", "")),
                            "compression_format": compression_key,
                            "embedded_audio_bytes": embedded_size,
                            "embedded_magic_hex": magic,
                            "resource": {
                                "source": source,
                                "offset": offset,
                                "size": size,
                            },
                        })
                        unity_summary["audio_clips"].append(row)
                except Exception as exc:
                    row = {"name": str(getattr(obj, "path_id", "unknown")), "error": f"{type(exc).__name__}: {exc}"}
                    target = {
                        "Texture2D": unity_summary["texture2d"],
                        "Sprite": unity_summary["sprite"],
                        "AudioClip": unity_summary["audio_clips"],
                    }[kind]
                    target.append(row)
            unity_summary["texture_stream_validation"] = dict(sorted(stream_status.items()))
            unity_summary["audio_summary"] = {
                "clip_count": len(unity_summary["audio_clips"]),
                "embedded_bytes": audio_embedded_bytes,
                "streamed_bytes": audio_streamed_bytes,
                "compression_formats": dict(sorted(audio_compression.items())),
                "channel_counts": dict(sorted(audio_channels.items())),
                "frequency_hz_counts": dict(sorted(audio_frequency.items())),
                "read_errors": sum("error" in row for row in unity_summary["audio_clips"]),
            }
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
        "resource_container_files": [
            {
                "path": p.relative_to(root).as_posix(),
                "bytes": p.stat().st_size,
                "sha256": sha256(p),
            }
            for p in sorted(resource_containers, key=lambda x: x.as_posix().casefold())
        ],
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
