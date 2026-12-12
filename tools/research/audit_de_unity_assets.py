#!/usr/bin/env python3
"""Inventory and semantically link Stronghold DE Unity Texture2D/Sprite assets."""
from __future__ import annotations
import argparse
import collections
import hashlib
import json
import re
from pathlib import Path

WATCH_EXTENSIONS = {
    ".assets", ".ress", ".resource", ".pak", ".bundle", ".assetbundle",
    ".gm1", ".tgx", ".map", ".png", ".wav", ".ogg", ".mp3", ".bank",
    ".wem", ".bik", ".mp4", ".ttf", ".otf"
}
KNOWN_ATLASES = (
    "alltilesprites", "anims1sprites", "body1sprites", "body2sprites",
    "body4sprites", "body5sprites", "body7sprites", "body8sprites",
    "body13sprites", "treesprites",
)
DECODE_ATLAS_NAMES = {
    "alltilesprites", "anims1sprites", "anims1sprites_m",
    "treeSprites".casefold(), "treesprites_m",
    "body1sprites", "body1sprites_m", "body2sprites", "body2sprites_m",
    "body4sprites", "body4sprites_m", "body5sprites", "body5sprites_m",
    "body7sprites", "body7sprites_m", "body8sprites", "body8sprites_m",
    "body13sprites", "body13sprites_m",
}

def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()

def rect_value(value):
    if value is None:
        return None
    return {
        key: float(safe_get(value, key, 0))
        for key in ("x", "y", "width", "height")
    }

def safe_get(value, key, default=None):
    if value is None:
        return default
    try:
        return getattr(value, key)
    except Exception:
        return default

def declared_fields(value):
    fields = set()
    if value is None:
        return []
    for cls in type(value).__mro__:
        for key, item in vars(cls).items():
            if key.startswith("_") or callable(item):
                continue
            fields.add(key)
    return sorted(fields)



def read_mono_behaviour_head(obj):
    """Read Unity's common MonoBehaviour header even when custom fields lack a type tree."""
    try:
        return obj.read(check_read=False)
    except TypeError:
        return obj.read()


def pointer_identity(pointer):
    if pointer is None:
        return None
    file_id = safe_get(pointer, "m_FileID", safe_get(pointer, "file_id", 0))
    path_id = safe_get(pointer, "m_PathID", safe_get(pointer, "path_id", 0))
    try:
        return {"file_id": int(file_id or 0), "path_id": int(path_id or 0)}
    except (TypeError, ValueError):
        return None

def summarize_mono_script(data, path_id=0):
    """Return stable identity fields for a Unity MonoScript without retaining code bytes."""
    return {
        "path_id": int(path_id),
        "class_name": str(safe_get(data, "m_ClassName", "") or ""),
        "namespace": str(safe_get(data, "m_Namespace", "") or ""),
        "assembly_name": str(safe_get(data, "m_AssemblyName", "") or ""),
    }


def summarize_text_asset(data, path_id=0):
    """Hash a Unity TextAsset payload and retain only a bounded text preview."""
    name = str(safe_get(data, "m_Name", "") or "")
    payload = safe_get(data, "m_Script", b"")
    try:
        raw = bytes(payload) if payload is not None else b""
    except (TypeError, ValueError):
        raw = b""
    preview = raw[:256].decode("utf-8", errors="replace")
    printable = sum(ch.isprintable() or ch in "\\r\\n\\t" for ch in preview)
    return {
        "path_id": int(path_id),
        "name": name,
        "bytes": len(raw),
        "sha256": hashlib.sha256(raw).hexdigest(),
        "utf8_preview": preview if preview and printable / len(preview) >= 0.75 else None,
    }


def summarize_mono_behaviour(data, path_id=0, script_info=None, type_tree=None, game_object=None):
    """Inventory script binding and selected serialized fields for DE gameplay research."""
    tree = type_tree if isinstance(type_tree, dict) else {}
    field_names = sorted(str(key) for key in tree)
    keywords = re.compile(r"(map|mission|campaign|level|tile|building|unit|resource|audio|video|texture|sprite|path|name|script|scene)", re.I)
    semantic_values = {}
    for key, value in tree.items():
        key_text = str(key)
        if not keywords.search(key_text):
            continue
        if value is None or isinstance(value, (bool, int, float)):
            semantic_values[key_text] = value
        elif isinstance(value, str) and len(value) <= 160:
            semantic_values[key_text] = value
        elif isinstance(value, (bytes, bytearray, memoryview)):
            raw = bytes(value)
            semantic_values[key_text] = {
                "bytes": len(raw),
                "sha256": hashlib.sha256(raw).hexdigest(),
            }
        elif isinstance(value, (list, tuple)):
            semantic_values[key_text] = {"item_count": len(value)}
        elif isinstance(value, dict):
            semantic_values[key_text] = {"field_names": sorted(str(item) for item in value)[:64]}
    return {
        "path_id": int(path_id),
        "name": str(safe_get(data, "m_Name", "") or ""),
        "editor_class_identifier": str(safe_get(data, "m_EditorClassIdentifier", "") or ""),
        "game_object": game_object,
        "script": script_info,
        "serialized_field_names": field_names[:128],
        "semantic_values": semantic_values,
    }

def vector_value(value, keys):
    if value is None:
        return None
    return [float(safe_get(value, key, 0)) for key in keys]

def pptr_info(ptr, cache):
    if ptr is None:
        return None
    try:
        file_id = int(getattr(ptr, "file_id", 0))
        path_id = int(getattr(ptr, "path_id", 0))
        external = getattr(ptr, "external_name", None)
        key = (file_id, path_id, str(external or ""))
    except Exception:
        return {"status": "INVALID_PPTR", "error": type(ptr).__name__}
    if key in cache:
        return dict(cache[key])
    result = {
        "file_id": file_id,
        "path_id": path_id,
        "external_name": str(external) if external else None,
    }
    if file_id == 0 and path_id == 0:
        result["status"] = "NULL_REFERENCE"
        cache[key] = dict(result)
        return result
    try:
        # UnityPy 1.25.x PPtr.deref resolves an ObjectReader. Local file_id=0
        # references are checked against the owning SerializedFile first.
        assets_file = safe_get(ptr, "assets_file")
        objects = safe_get(assets_file, "objects") if assets_file is not None else None
        result["assets_file_class"] = type(assets_file).__name__ if assets_file is not None else None
        result["assets_file_name"] = safe_get(assets_file, "name") if assets_file is not None else None
        if file_id == 0 and objects is not None and hasattr(objects, "get"):
            target = objects.get(path_id)
            result["direct_local_lookup"] = "HIT" if target is not None else "MISS"
            if target is None:
                target = ptr.deref() if hasattr(ptr, "deref") else ptr.get_obj()
        else:
            target = ptr.deref() if hasattr(ptr, "deref") else ptr.get_obj()
        if target is None:
            result["status"] = "UNRESOLVED"
        else:
            kind = getattr(getattr(target, "type", None), "name", "UNKNOWN")
            result["target_type"] = kind
            result["status"] = "RESOLVED"
            if kind == "MonoScript":
                result.update(summarize_mono_script(target.read(), path_id))
            if kind in {"Texture2D", "SpriteAtlas"}:
                data = target.read()
                result["name"] = str(safe_get(data, "m_Name", ""))
                if kind == "Texture2D":
                    result["width"] = int(safe_get(data, "m_Width", 0))
                    result["height"] = int(safe_get(data, "m_Height", 0))
                    fmt = safe_get(data, "m_TextureFormat", "")
                    result["texture_format"] = getattr(fmt, "name", str(fmt))
    except Exception as exc:
        result["status"] = "RESOLVE_ERROR"
        result["error_type"] = type(exc).__name__
        result["error"] = str(exc)[:300]
        assets_file = safe_get(ptr, "assets_file")
        objects = safe_get(assets_file, "objects") if assets_file is not None else None
        result["target_id_present"] = bool(objects is not None and hasattr(objects, "__contains__") and path_id in objects)

    cache[key] = dict(result)
    return result

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--rar-tested", action="store_true")
    ap.add_argument("--export-sprite-groups", default="", help="Comma-separated tile_* Sprite groups to export as PNG")
    ap.add_argument("--sprite-output-dir", type=Path, default=None)
    args = ap.parse_args()
    sprite_export_groups = {x.strip() for x in args.export_sprite_groups.split(",") if x.strip()}
    if sprite_export_groups and args.sprite_output_dir is None:
        ap.error("--sprite-output-dir is required when --export-sprite-groups is used")
    if args.sprite_output_dir is not None:
        args.sprite_output_dir.mkdir(parents=True, exist_ok=True)
    sprite_export_manifest = []
    root = args.root.resolve()
    files = [p for p in root.rglob("*") if p.is_file()]
    ext_counts = collections.Counter(p.suffix.lower() for p in files)
    total_bytes = sum(p.stat().st_size for p in files)
    file_by_name = {p.name.casefold(): p for p in files}
    container_probes = []
    for p in sorted(files, key=lambda x: x.name.casefold()):
        if p.suffix.lower() not in {".pak", ".resource", ".ress", ".assets"} and p.name.casefold() not in {"level0", "level1", "globalgamemanagers", "resources"}:
            continue
        try:
            with p.open("rb") as stream:
                head_bytes = stream.read(96)
            printable = "".join(chr(b) if 32 <= b < 127 else "." for b in head_bytes)
            signature = "UNKNOWN"
            for magic, label in ((b"UnityFS", "UNITYFS"), (b"UnityRaw", "UNITYRAW"),
                                 (b"UnityWeb", "UNITYWEB"), (b"PK\\x03\\x04", "ZIP"),
                                 (b"Rar!\\x1a\\x07", "RAR"), (b"\\x1f\\x8b", "GZIP")):
                if head_bytes.startswith(magic):
                    signature = label
                    break
            container_probes.append({
                "path": p.relative_to(root).as_posix(),
                "bytes": p.stat().st_size,
                "sha256": sha256(p),
                "first_96_hex": head_bytes.hex(),
                "first_96_ascii": printable,
                "signature": signature,
            })
        except OSError as exc:
            container_probes.append({"path": p.relative_to(root).as_posix(), "error": str(exc)[:200]})
    watched = []
    for p in files:
        ext = p.suffix.lower()
        low = p.name.casefold()
        if ext in WATCH_EXTENSIONS or any(k in low for k in ("alltilesprites", "anims1sprites", "treesprites", "body")):
            watched.append({
                "path": p.relative_to(root).as_posix(),
                "bytes": p.stat().st_size,
                "extension": ext,
                "sha256": sha256(p) if ext in WATCH_EXTENSIONS else None,
            })
    assets = [p for p in files if p.suffix.lower() == ".assets"]
    ress = [p for p in files if p.suffix.lower() == ".ress"]
    gm1 = [p for p in files if p.suffix.lower() == ".gm1"]
    unity_summary = {
        "assets_files": len(assets),
        "ress_files": len(ress),
        "resource_files": ext_counts[".resource"],
        "pak_files": ext_counts[".pak"],
        "bundle_files": sum(ext_counts[e] for e in (".bundle", ".assetbundle")),
        "gm1_files": len(gm1),
        "unitypy": {"status": "NOT_RUN"},
        "object_types": {},
        "mono_scripts": [],
        "mono_behaviours": [],
        "game_objects": [],
        "text_assets": [],
        "texture2d": [],
        "sprite": [],
        "audio_clips": [],
        "audio_summary": {},
        "audio_output_manifest": [],
        "known_atlas_name_hits": [],
        "sprite_ref_summary": {},
        "sprite_atlas_tag_counts": {},
        "tile_sprite_group_coverage": {},
        "sprite_schema": {},
        "atlas_pixel_decode": [],
        "supplemental_texture_pixel_decode": [],
    }
    try:
        import UnityPy
        unity_summary["unitypy"]["version"] = getattr(UnityPy, "__version__", "unknown")
        if assets or ress or ext_counts[".bundle"] or ext_counts[".assetbundle"]:
            env = UnityPy.load(str(root))
            type_counts = collections.Counter()
            audio_compression_counts = collections.Counter()
            audio_channel_counts = collections.Counter()
            audio_frequency_counts = collections.Counter()
            audio_resource_status = collections.Counter()
            audio_ranges = []
            audio_output_manifest = []
            audio_extract_errors = []
            audio_total_duration = 0.0
            audio_embedded_bytes = 0
            audio_stream_bytes = 0
            texture_cache = {}
            texture_ref_counts = collections.Counter()
            texture_ref_samples = collections.defaultdict(list)
            atlas_tag_counts = collections.Counter()
            tile_group_ids = collections.defaultdict(list)
            texture_dims = {}
            texture_objects = []
            sprite_decode_schema = None

            for obj in env.objects:
                kind = getattr(getattr(obj, "type", None), "name", "UNKNOWN")
                type_counts[kind] += 1
                if kind == "MonoScript":
                    try:
                        data = obj.read()
                        unity_summary["mono_scripts"].append(
                            summarize_mono_script(data, getattr(obj, "path_id", 0))
                        )
                    except Exception as exc:
                        unity_summary["mono_scripts"].append({
                            "path_id": int(getattr(obj, "path_id", 0)),
                            "error_type": type(exc).__name__,
                            "error": str(exc)[:200],
                        })
                    continue

                if kind == "TextAsset":
                    try:
                        unity_summary["text_assets"].append(
                            summarize_text_asset(obj.read(), getattr(obj, "path_id", 0))
                        )
                    except Exception as exc:
                        unity_summary["text_assets"].append({
                            "path_id": int(getattr(obj, "path_id", 0)),
                            "error_type": type(exc).__name__,
                            "error": str(exc)[:200],
                        })
                    continue

                if kind == "MonoBehaviour":
                    try:
                        data = read_mono_behaviour_head(obj)
                        try:
                            script_info = pptr_info(
                                safe_get(data, "m_Script"), texture_cache
                            )
                        except Exception as exc:
                            script_info = {
                                "status": "RESOLVE_ERROR",
                                "error_type": type(exc).__name__,
                                "error": str(exc)[:200],
                            }
                        try:
                            type_tree = obj.read_typetree(check_read=False)
                        except TypeError:
                            try:
                                type_tree = obj.read_typetree()
                            except Exception:
                                type_tree = None
                        except Exception:
                            type_tree = None
                        unity_summary["mono_behaviours"].append(
                            summarize_mono_behaviour(
                                data, getattr(obj, "path_id", 0),
                                script_info, type_tree,
                                pointer_identity(safe_get(data, "m_GameObject"))
                            )
                        )
                    except Exception as exc:
                        unity_summary["mono_behaviours"].append({
                            "path_id": int(getattr(obj, "path_id", 0)),
                            "error_type": type(exc).__name__,
                            "error": str(exc)[:200],
                        })
                    continue

                if kind == "GameObject":
                    try:
                        data = obj.read()
                        components = []
                        for component in safe_get(data, "m_Component", []) or []:
                            pointer = safe_get(component, "component")
                            identity = pointer_identity(pointer)
                            if identity is not None:
                                components.append(identity)
                        unity_summary["game_objects"].append({
                            "path_id": int(getattr(obj, "path_id", 0)),
                            "name": str(safe_get(data, "m_Name", "") or ""),
                            "components": components,
                        })
                    except Exception as exc:
                        unity_summary["game_objects"].append({
                            "path_id": int(getattr(obj, "path_id", 0)),
                            "error_type": type(exc).__name__,
                            "error": str(exc)[:200],
                        })
                    continue

                if kind == "Texture2D":
                    try:
                        data = obj.read()
                        name = str(getattr(data, "m_Name", ""))
                        fmt = getattr(data, "m_TextureFormat", "")
                        stream = getattr(data, "m_StreamData", None)
                        stream_row = None
                        if stream is not None:
                            stream_path = str(getattr(stream, "path", ""))
                            stream_row = {
                                "path": stream_path,
                                "offset": int(getattr(stream, "offset", 0)),
                                "size": int(getattr(stream, "size", 0)),
                            }
                            disk_target = file_by_name.get(Path(stream_path).name.casefold()) if stream_path else None
                            stream_row["disk_file_found"] = bool(disk_target)
                            if disk_target:
                                stream_row["disk_file_bytes"] = disk_target.stat().st_size
                                stream_row["bounds_pass"] = (
                                    stream_row["offset"] >= 0
                                    and stream_row["size"] >= 0
                                    and stream_row["offset"] + stream_row["size"] <= disk_target.stat().st_size
                                )
                            else:
                                stream_row["bounds_pass"] = None
                        row = {
                            "name": name,
                            "path_id": int(getattr(obj, "path_id", 0)),
                            "width": int(getattr(data, "m_Width", 0)),
                            "height": int(getattr(data, "m_Height", 0)),
                            "texture_format": getattr(fmt, "name", str(fmt)),
                            "mip_count": int(getattr(data, "m_MipCount", 1)),
                            "complete_image_size": int(getattr(data, "m_CompleteImageSize", 0)),
                            "stream": stream_row,
                        }
                        unity_summary["texture2d"].append(row)
                        texture_dims[(0, int(getattr(obj, "path_id", 0)))] = {
                            "name": name, "width": row["width"], "height": row["height"],
                            "format": row["texture_format"]
                        }
                        texture_objects.append((obj, data, row))
                    except Exception as exc:
                        unity_summary["texture2d"].append({
                            "name": str(getattr(obj, "path_id", "unknown")),
                            "error": type(exc).__name__
                        })
                    continue

                if kind == "AudioClip":
                    try:
                        data = obj.read()
                        name = str(getattr(data, "m_Name", ""))
                        resource = getattr(data, "m_Resource", None)
                        source = str(getattr(resource, "m_Source", "") or "") if resource is not None else ""
                        offset = int(getattr(resource, "m_Offset", 0) or 0) if resource is not None else 0
                        size = int(getattr(resource, "m_Size", 0) or 0) if resource is not None else 0
                        audio_data = getattr(data, "m_AudioData", None)
                        try:
                            embedded_size = len(audio_data) if audio_data is not None else 0
                            embedded_magic = bytes(audio_data[:8]).hex() if embedded_size else ""
                        except Exception:
                            embedded_size, embedded_magic = 0, ""
                        disk_source = file_by_name.get(Path(source.replace("\\", "/")).name.casefold()) if source else None
                        if embedded_size:
                            source_status = "INLINE"
                        elif not source:
                            source_status = "MISSING_SOURCE"
                        elif disk_source is None:
                            source_status = "MISSING_FILE"
                        elif offset < 0 or size < 0:
                            source_status = "INVALID_RANGE"
                        elif offset > disk_source.stat().st_size or size > disk_source.stat().st_size - offset:
                            source_status = "OUT_OF_BOUNDS"
                        else:
                            source_status = "RANGE_VALID"
                        audio_resource_status[source_status] += 1
                        if source_status == "RANGE_VALID":
                            audio_ranges.append((offset, offset + size, name, int(getattr(obj, "path_id", 0))))
                        compression = getattr(data, "m_CompressionFormat", None)
                        try:
                            compression_key = str(int(compression))
                        except (TypeError, ValueError):
                            compression_key = str(compression)
                        channels = getattr(data, "m_Channels", None)
                        frequency = getattr(data, "m_Frequency", None)
                        if channels is not None:
                            audio_channel_counts[str(channels)] += 1
                        if frequency is not None:
                            audio_frequency_counts[str(frequency)] += 1
                        audio_compression_counts[compression_key] += 1
                        duration = float(getattr(data, "m_Length", 0.0) or 0.0)
                        audio_total_duration += duration
                        audio_embedded_bytes += embedded_size
                        audio_stream_bytes += size
                        clip_row = {
                            "name": name,
                            "path_id": int(getattr(obj, "path_id", 0)),
                            "length_seconds": duration,
                            "channels": int(channels) if channels is not None else None,
                            "frequency_hz": int(frequency) if frequency is not None else None,
                            "bits_per_sample": int(getattr(data, "m_BitsPerSample", 0) or 0),
                            "load_type": str(getattr(data, "m_LoadType", "")),
                            "compression_format": compression_key,
                            "embedded_audio_bytes": embedded_size,
                            "embedded_magic_hex": embedded_magic,
                            "resource": {
                                "source": source,
                                "offset": offset,
                                "size": size,
                                "validation": source_status,
                                "source_file_bytes": disk_source.stat().st_size if disk_source else None,
                            },
                        }
                        try:
                            from UnityPy.export.AudioClipConverter import extract_audioclip_samples
                            samples = extract_audioclip_samples(data)
                            for output_name, sample in samples.items():
                                sample_bytes = bytes(sample)
                                audio_output_manifest.append({
                                    "clip_name": name,
                                    "path_id": int(getattr(obj, "path_id", 0)),
                                    "output_name": output_name,
                                    "extension": Path(output_name).suffix.lower(),
                                    "bytes": len(sample_bytes),
                                    "sha256": hashlib.sha256(sample_bytes).hexdigest(),
                                    "magic_hex": sample_bytes[:8].hex(),
                                })
                        except Exception as exc:
                            audio_extract_errors.append({
                                "clip_name": name,
                                "path_id": int(getattr(obj, "path_id", 0)),
                                "error_type": type(exc).__name__,
                                "error": str(exc)[:250],
                            })
                        unity_summary["audio_clips"].append(clip_row)
                    except Exception as exc:
                        unity_summary["audio_clips"].append({
                            "name": str(getattr(obj, "path_id", "unknown")),
                            "error": f"{type(exc).__name__}: {exc}",
                        })
                    continue

                if kind != "Sprite":
                    continue
                stage = "Sprite obj.read"
                try:
                    data = obj.read()
                    stage = "Sprite m_Name"
                    name = str(safe_get(data, "m_Name", ""))
                    stage = "Sprite m_RD"
                    rd = safe_get(data, "m_RD")
                    stage = "Sprite texture pointer"
                    texture_ptr = safe_get(rd, "texture") if rd is not None else None
                    main_texture = pptr_info(texture_ptr, texture_cache)
                    stage = "Sprite alpha texture pointer"
                    alpha_ptr = safe_get(rd, "alphaTexture") if rd is not None else None
                    alpha_texture = pptr_info(alpha_ptr, texture_cache)
                    stage = "Sprite atlas pointer"
                    atlas_ptr = pptr_info(safe_get(data, "m_SpriteAtlas"), texture_cache)
                    stage = "Sprite atlas tags"
                    atlas_tags = [str(x) for x in (safe_get(data, "m_AtlasTags", []) or [])]
                    for tag in atlas_tags:
                        atlas_tag_counts[tag] += 1
                    texture_name = (main_texture or {}).get("name", "<unresolved>")
                    texture_ref_counts[texture_name] += 1
                    if len(texture_ref_samples[texture_name]) < 8:
                        texture_ref_samples[texture_name].append(name)
                    stage = "Sprite tile-name grouping"
                    gm = re.fullmatch(r"(tile_[A-Za-z0-9_]+)\s+(\d+)", name)
                    if gm:
                        tile_group_ids[gm.group(1)].append(int(gm.group(2)))
                    stage = "Sprite render-data key"
                    render_key = safe_get(data, "m_RenderDataKey")
                    render_key_value = None
                    if render_key:
                        try:
                            render_key_value = [render_key[0].hex(), int(render_key[1])]
                        except Exception:
                            render_key_value = ["UNPARSED"]
                    stage = "Sprite settings"
                    settings_object = safe_get(rd, "settingsRaw") if rd is not None else None
                    settings_value = safe_get(settings_object, "settingsRaw", settings_object)
                    try:
                        settings_value = int(settings_value) if settings_value is not None else None
                    except (TypeError, ValueError):
                        settings_value = None
                    stage = "Sprite metadata row"
                    row = {
                        "name": name,
                        "path_id": int(safe_get(obj, "path_id", 0)),
                        "data_class": type(data).__name__,
                        "serialized_version": list(safe_get(data, "version", ())) if isinstance(safe_get(data, "version", ()), tuple) else str(safe_get(data, "version", "")),
                        "rect": rect_value(safe_get(data, "m_Rect")),
                        "pivot": vector_value(safe_get(data, "m_Pivot"), ("x", "y")),
                        "offset": vector_value(safe_get(data, "m_Offset"), ("x", "y")),
                        "atlas_tags": atlas_tags,
                        "render_data_key": render_key_value,
                        "sprite_atlas": atlas_ptr,
                        "texture": main_texture,
                        "alpha_texture": alpha_texture,
                        "texture_rect": rect_value(safe_get(rd, "textureRect")) if rd is not None else None,
                        "texture_rect_offset": vector_value(safe_get(rd, "textureRectOffset"), ("x", "y")) if rd is not None else None,
                        "atlas_rect_offset": vector_value(safe_get(rd, "atlasRectOffset"), ("x", "y")) if rd is not None else None,
                        "uv_transform": vector_value(safe_get(rd, "uvTransform"), ("x", "y", "z", "w")) if rd is not None else None,
                        "settings_raw": settings_value,
                    }
                    if sprite_decode_schema is None:
                        sprite_decode_schema = {
                            "sprite_class": type(data).__name__,
                            "render_data_class": type(rd).__name__ if rd is not None else None,
                            "sprite_fields": declared_fields(data),
                            "render_data_fields": declared_fields(rd),
                        }
                    unity_summary["sprite"].append(row)
                    if gm and gm.group(1) in sprite_export_groups:
                        export_row = {
                            "sprite_name": name,
                            "group": gm.group(1),
                            "suffix": int(gm.group(2)),
                            "path_id": int(safe_get(obj, "path_id", 0)),
                            "rect": row["rect"],
                            "pivot": row["pivot"],
                            "offset": row["offset"],
                            "texture_rect": row["texture_rect"],
                            "texture_rect_offset": row["texture_rect_offset"],
                            "atlas_rect_offset": row["atlas_rect_offset"],
                            "uv_transform": row["uv_transform"],
                            "settings_raw": row["settings_raw"],
                            "texture_name": (main_texture or {}).get("name"),
                        }
                        try:
                            sprite_image = data.image
                            rgba = sprite_image.convert("RGBA")
                            pixel_bytes = rgba.tobytes()
                            group_dir = args.sprite_output_dir / gm.group(1)
                            group_dir.mkdir(parents=True, exist_ok=True)
                            png_path = group_dir / f"{int(gm.group(2)):04d}.png"
                            rgba.save(png_path, format="PNG", compress_level=1)
                            png_bytes = png_path.read_bytes()
                            export_row.update({
                                "status": "EXPORTED",
                                "width": rgba.width,
                                "height": rgba.height,
                                "rgba_bytes": len(pixel_bytes),
                                "rgba_sha256": hashlib.sha256(pixel_bytes).hexdigest(),
                                "png_bytes": len(png_bytes),
                                "png_sha256": hashlib.sha256(png_bytes).hexdigest(),
                                "relative_path": png_path.relative_to(args.sprite_output_dir).as_posix(),
                            })
                            rgba.close()
                            sprite_image.close()
                        except Exception as export_exc:
                            export_row.update({
                                "status": "EXPORT_FAIL",
                                "error_type": type(export_exc).__name__,
                                "error": str(export_exc)[:300],
                            })
                        sprite_export_manifest.append(export_row)
                except Exception as exc:
                    unity_summary["sprite"].append({
                        "name": str(safe_get(obj, "path_id", "unknown")),
                        "error_type": type(exc).__name__,
                        "error_stage": stage,
                        "error": str(exc)[:300],
                    })

            audio_ranges.sort()
            audio_cursor = 0
            audio_gap_bytes = 0
            audio_overlap_bytes = 0
            for range_start, range_end, _, _ in audio_ranges:
                if range_start > audio_cursor:
                    audio_gap_bytes += range_start - audio_cursor
                elif range_start < audio_cursor:
                    audio_overlap_bytes += max(0, min(audio_cursor, range_end) - range_start)
                audio_cursor = max(audio_cursor, range_end)
            audio_resource_file = file_by_name.get("resources.resource")
            unity_summary["audio_output_manifest"] = audio_output_manifest
            unity_summary["audio_summary"] = {
                "clip_count": len(unity_summary["audio_clips"]),
                "total_duration_seconds": round(audio_total_duration, 6),
                "embedded_bytes": audio_embedded_bytes,
                "streamed_bytes_sum": audio_stream_bytes,
                "compression_formats": dict(sorted(audio_compression_counts.items())),
                "channel_counts": dict(sorted(audio_channel_counts.items())),
                "frequency_hz_counts": dict(sorted(audio_frequency_counts.items())),
                "source_range_validation": dict(sorted(audio_resource_status.items())),
                "resource_file_bytes": audio_resource_file.stat().st_size if audio_resource_file else None,
                "source_range_coverage_end": audio_cursor,
                "source_range_gap_bytes": audio_gap_bytes,
                "source_range_overlap_bytes": audio_overlap_bytes,
                "sample_extraction_success": len(audio_output_manifest),
                "sample_extraction_errors": len(audio_extract_errors),
                "sample_extraction_error_examples": audio_extract_errors[:20],
                "sample_output_formats": dict(sorted(collections.Counter(
                    item["extension"] for item in audio_output_manifest
                ).items())),
                "sample_output_bytes": sum(item["bytes"] for item in audio_output_manifest),
            }
            unity_summary["audio_summary"]["audio_read_errors"] = sum(
                "error" in item for item in unity_summary["audio_clips"]
            )

            unity_summary["object_types"] = dict(sorted(type_counts.items()))
            game_object_names = {
                row["path_id"]: row.get("name", "")
                for row in unity_summary["game_objects"]
                if "error" not in row
            }
            for row in unity_summary["mono_behaviours"]:
                game_object = row.get("game_object") or {}
                if game_object.get("path_id") in game_object_names:
                    row["game_object_name"] = game_object_names[game_object["path_id"]]
            if args.sprite_output_dir is not None:
                manifest_path = args.sprite_output_dir / "sprite-export-manifest.json"
                manifest_path.write_text(
                    json.dumps(sprite_export_manifest, indent=2, ensure_ascii=False) + "\n",
                    encoding="utf-8",
                )
                unity_summary["sprite_export"] = {
                    "groups_requested": sorted(sprite_export_groups),
                    "records": len(sprite_export_manifest),
                    "exported": sum(x.get("status") == "EXPORTED" for x in sprite_export_manifest),
                    "errors": sum(x.get("status") != "EXPORTED" for x in sprite_export_manifest),
                    "png_bytes": sum(x.get("png_bytes", 0) for x in sprite_export_manifest),
                    "manifest": "sprite-export-manifest.json",
                }
            unity_summary["unitypy"]["status"] = "PASS_METADATA_SCAN"
            unity_summary["sprite_schema"] = sprite_decode_schema or {}
            unity_summary["sprite_ref_summary"] = {
                name: {"count": count, "samples": texture_ref_samples[name]}
                for name, count in sorted(texture_ref_counts.items(), key=lambda x: (-x[1], x[0]))
            }
            unity_summary["sprite_atlas_tag_counts"] = dict(sorted(atlas_tag_counts.items()))
            for group, raw_ids in sorted(tile_group_ids.items()):
                ids = sorted(set(raw_ids))
                unity_summary["tile_sprite_group_coverage"][group] = {
                    "sprites": len(raw_ids),
                    "unique_suffix_ids": len(ids),
                    "min_suffix": min(ids) if ids else None,
                    "max_suffix": max(ids) if ids else None,
                    "missing_suffixes_inside_range": (
                        len([n for n in range(min(ids), max(ids) + 1) if n not in set(ids)])
                        if ids else 0
                    ),
                    "contiguous_1_based": bool(ids) and ids == list(range(1, len(ids) + 1)),
                }
            names = {x.get("name", "").casefold() for x in unity_summary["texture2d"] + unity_summary["sprite"]}
            unity_summary["known_atlas_name_hits"] = sorted(
                n for n in KNOWN_ATLASES if any(n in found for found in names)
            )

            # Test whether UnityPy can resolve the external BC7 atlas payloads without exporting them.
            for obj, data, row in texture_objects:
                key = row["name"].casefold()
                if key not in DECODE_ATLAS_NAMES:
                    continue
                outcome = {
                    "name": row["name"], "width": row["width"], "height": row["height"],
                    "texture_format": row["texture_format"],
                    "stream": row["stream"],
                }
                try:
                    image = data.image
                    rgba = image.convert("RGBA")
                    raw = rgba.tobytes()
                    outcome.update({
                        "status": "DECODE_PASS",
                        "decoded_width": rgba.width,
                        "decoded_height": rgba.height,
                        "rgba_bytes": len(raw),
                        "rgba_sha256": hashlib.sha256(raw).hexdigest(),
                        "alpha_extrema": list(rgba.getchannel("A").getextrema()),
                    })
                    rgba.close()
                    image.close()
                except Exception as exc:
                    outcome.update({"status": "DECODE_FAIL", "error_type": type(exc).__name__, "error": str(exc)[:350]})
                unity_summary["atlas_pixel_decode"].append(outcome)

            # Decode only Texture2D payloads whose external sidecars are present,
            # plus modest inline images. Never attempt the absent 1.06 GiB
            # resources.assets.resS payload and never upload pixel data.
            decoded_main_names = DECODE_ATLAS_NAMES
            for obj, data, row in texture_objects:
                name_key = row["name"].casefold()
                if name_key in decoded_main_names:
                    continue
                width = int(row["width"])
                height = int(row["height"])
                rgba_estimate = width * height * 4
                # Single-object exception: the embedded UI-MasterAtlas is 128 MiB RGBA.
                # All other Texture2D objects retain the conservative 64 MiB cap.
                pixel_limit = 160 * 1024 * 1024 if name_key == "ui-masteratlas" else 64 * 1024 * 1024
                stream = row.get("stream")
                outcome = {
                    "name": row["name"],
                    "path_id": row["path_id"],
                    "width": width,
                    "height": height,
                    "texture_format": row["texture_format"],
                    "complete_image_size": row["complete_image_size"],
                    "stream": stream,
                }
                if width <= 0 or height <= 0:
                    outcome.update({"status": "SKIP_INVALID_DIMENSIONS"})
                elif rgba_estimate > pixel_limit:
                    outcome.update({
                        "status": "SKIP_RGBA_LIMIT",
                        "estimated_rgba_bytes": rgba_estimate,
                        "pixel_limit_bytes": pixel_limit,
                    })
                elif stream and stream.get("path"):
                    if not stream.get("disk_file_found"):
                        outcome.update({"status": "SKIP_MISSING_EXTERNAL_STREAM"})
                    elif not stream.get("bounds_pass"):
                        outcome.update({"status": "SKIP_STREAM_BOUNDS_FAIL"})
                    else:
                        try:
                            image = data.image
                            rgba = image.convert("RGBA")
                            raw = rgba.tobytes()
                            outcome.update({
                                "status": "DECODE_PASS",
                                "decoded_width": rgba.width,
                                "decoded_height": rgba.height,
                                "rgba_bytes": len(raw),
                                "rgba_sha256": hashlib.sha256(raw).hexdigest(),
                                "alpha_extrema": list(rgba.getchannel("A").getextrema()),
                            })
                            rgba.close()
                            image.close()
                        except Exception as exc:
                            outcome.update({"status": "DECODE_FAIL", "error_type": type(exc).__name__, "error": str(exc)[:250]})
                else:
                    try:
                        image = data.image
                        rgba = image.convert("RGBA")
                        raw = rgba.tobytes()
                        outcome.update({
                            "status": "DECODE_PASS_INLINE",
                            "decoded_width": rgba.width,
                            "decoded_height": rgba.height,
                            "rgba_bytes": len(raw),
                            "rgba_sha256": hashlib.sha256(raw).hexdigest(),
                            "alpha_extrema": list(rgba.getchannel("A").getextrema()),
                        })
                        rgba.close()
                        image.close()
                    except Exception as exc:
                        outcome.update({"status": "DECODE_FAIL_INLINE", "error_type": type(exc).__name__, "error": str(exc)[:250]})
                unity_summary["supplemental_texture_pixel_decode"].append(outcome)
        else:
            unity_summary["unitypy"]["status"] = "NO_UNITY_CONTAINERS_FOUND"
    except Exception as exc:
        unity_summary["unitypy"]["status"] = "SCAN_ERROR"
        unity_summary["unitypy"]["error"] = f"{type(exc).__name__}: {exc}"

    report = {
        "schema": 2,
        "purpose": "DE source extraction, Unity gameplay-object identity, audio, Texture2D/Sprite linkage and pixel-decode audit; no runtime promotion",
        "rar_test": "PASS" if args.rar_tested else "NOT_CLAIMED",
        "extracted_files": len(files),
        "extracted_bytes": total_bytes,
        "extension_counts": dict(sorted(ext_counts.items())),
        "unity": unity_summary,
        "gm1_tgx_map_counts": {"gm1": len(gm1), "tgx": ext_counts[".tgx"], "map": ext_counts[".map"]},
        "container_probes": container_probes,
        "watched_files": sorted(watched, key=lambda x: x["path"].casefold())[:500],
        "limitations": [
            "RAR test proves container/entry integrity only",
            "Unity object metadata and pixel decode do not prove Xenos rendering or gameplay compatibility",
            "Sprite names and suffix ranges are candidate identity evidence, not an approved GM1 index crosswalk",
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
            "mono_scripts": len(unity_summary["mono_scripts"]),
            "mono_behaviours": len(unity_summary["mono_behaviours"]),
            "game_objects": len(unity_summary["game_objects"]),
            "mono_behaviour_script_classes": sorted({
                row.get("script", {}).get("class_name", "")
                for row in unity_summary["mono_behaviours"]
                if row.get("script", {}).get("class_name")
            })[:160],
            "text_assets": len(unity_summary["text_assets"]),
            "gameplay_script_classes": sorted({
                row.get("script", {}).get("class_name", "")
                for row in unity_summary["mono_behaviours"]
                if row.get("script", {}).get("class_name")
            })[:100],
            "texture2d": len(unity_summary["texture2d"]),
            "sprite": len(unity_summary["sprite"]),
            "audio": unity_summary["audio_summary"],
            "texture_refs": unity_summary["sprite_ref_summary"],
            "atlas_tags": unity_summary["sprite_atlas_tag_counts"],
            "atlas_pixel_decode": [
                {"name": x["name"], "status": x["status"], "error": x.get("error")}
                for x in unity_summary["atlas_pixel_decode"]
            ],
            "supplemental_texture_pixel_decode": {
                "total": len(unity_summary["supplemental_texture_pixel_decode"]),
                "status_counts": dict(sorted(collections.Counter(
                    x["status"] for x in unity_summary["supplemental_texture_pixel_decode"]
                ).items())),
                "decoded_examples": [
                    {"name": x["name"], "width": x.get("width"), "height": x.get("height"),
                     "status": x["status"], "rgba_sha256": x.get("rgba_sha256")}
                    for x in unity_summary["supplemental_texture_pixel_decode"] if "DECODE_PASS" in x["status"]
                ][:30],
            },
            "tile_sprite_groups": {
                k: {"sprites": v["sprites"], "unique": v["unique_suffix_ids"],
                    "min": v["min_suffix"], "max": v["max_suffix"],
                    "gaps": v["missing_suffixes_inside_range"], "contiguous_1_based": v["contiguous_1_based"]}
                for k, v in unity_summary["tile_sprite_group_coverage"].items()
            },
            "known_atlas_hits": unity_summary["known_atlas_name_hits"],
            "scan_status": unity_summary["unitypy"]["status"],
            "sprite_export": unity_summary.get("sprite_export", {}),
        },
        "gm1": len(gm1), "tgx": ext_counts[".tgx"], "maps": ext_counts[".map"],
    }, ensure_ascii=False))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
