#!/usr/bin/env python3
"""Bind the Russian standalone-mission title list to named Stronghold MAP files.

The source list is sh.tex section 219, whose caption is explicitly
'Названия одиночных миссий'. This does not infer campaign MAP routing.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import unicodedata
from pathlib import Path
from typing import Any

TITLE_SECTION = 219
TITLE_SECTION_CAPTION = "Названия одиночных миссий"

ENGLISH_MAP_NAMES = {
    "Убей их! (8 игроков)": "8 Player Mayhem.map",
    "8 игроков в чистом поле.": "8 Player - no walls.map",
    "Нужны союзники?": "Need an Ally.map",
    "Горная крепость": "Mountain Fortress.map",
    "Тактик": "The tactician.map",
    "Четыре замка": "The four castles.map",
    "Стена к стене": "Wall to Wall.map",
    "Остров Бабочек": "Butterfly Island.map",
    "Царь горы": "King of the Hill.map",
    "Островной замок": "The Island Castle.map",
    "Река разветвляется": "Fork in the River.map",
    "Луга": "Grasslands.map",
    "Папоротниковая гавань": "Fernhaven.map",
    "Долина водопада": "Waterfall Valley.map",
    "Месть Крысы": "The Rat's Revenge.map",
    "Гадючье гнездо": "The Vipers Nest.map",
    "Жирный кабан (хрю-хрю)": "The Fat Pig (oink, oink).map",
    "Вам не страшен серый волк?": "Who's afraid of the big bad wolf.map",
    "Хилый, гадкий, толстый и скользкий": "The weak, the bad, the fat and the slippery.map",
    "Защитники родины": "Defending the homeland.map",
    "Просьба короля": "A request from the King.map",
    "Тиран": "The Tyrant.map",
    "Лес": "The Forest.map",
    "Благословение крестьян": "Blessing the Peasants.map",
    "Отсталый город": "The Emerging City.map",
}


def normalize(value: str) -> str:
    value = unicodedata.normalize("NFC", value).strip().casefold()
    value = re.sub(r"\s+", " ", value)
    return value.rstrip(" .")


def normalize_terminal_punctuation(value: str) -> str:
    return normalize(value).rstrip("!?…")


def cp1251_widened_to_text(raw: bytes) -> str:
    value = raw.decode("utf-16le", errors="strict")
    chars = []
    for character in value:
        codepoint = ord(character)
        if codepoint <= 0xFF:
            chars.append(bytes((codepoint,)).decode("cp1251", errors="replace"))
        else:
            chars.append(character)
    return "".join(chars)


def parse_tex_records(data: bytes, section_count: int = 249) -> list[dict[str, Any]]:
    offset_count = section_count + 1
    header_bytes = offset_count * 4
    if len(data) < header_bytes:
        raise ValueError("sh.tex is shorter than its offset table")
    offsets = struct.unpack_from("<" + "I" * offset_count, data, 0)
    max_units = (len(data) - header_bytes) // 2
    if any(value > max_units for value in offsets):
        raise ValueError("sh.tex offset outside resource")
    if any(offsets[i] > offsets[i + 1] for i in range(section_count)):
        raise ValueError("sh.tex offsets are not monotonic")

    records: list[dict[str, Any]] = []
    for section in range(section_count):
        start = header_bytes + offsets[section] * 2
        raw_end = header_bytes + offsets[section + 1] * 2
        section_end = raw_end - 9 if raw_end >= 9 else 0
        cursor = start
        index = 0
        while cursor < section_end:
            terminator = cursor
            found = False
            while terminator <= raw_end and raw_end - terminator >= 2:
                if data[terminator:terminator + 2] == b"\0\0":
                    found = True
                    break
                if raw_end - terminator < 4:
                    break
                terminator += 2
            if not found:
                raise ValueError(f"section {section}, record {index}: missing UTF-16 NUL")
            raw_text = data[cursor:terminator]
            if len(raw_text) & 1:
                raise ValueError(f"section {section}, record {index}: odd UTF-16 byte count")
            text = cp1251_widened_to_text(raw_text)
            after = raw_end - terminator
            if after == 2:
                next_cursor = raw_end
            elif after >= 4:
                next_cursor = terminator + 4
            else:
                raise ValueError(f"section {section}, record {index}: invalid terminator tail")
            if next_cursor <= cursor:
                raise ValueError(f"section {section}, record {index}: parser did not advance")
            records.append({"section": section, "record": index, "text": text})
            cursor = next_cursor
            index += 1
    return records


def parse_map_size(path: Path) -> tuple[int, int]:
    data = path.read_bytes()
    if len(data) < 20 or struct.unpack_from("<I", data, 0)[0] != 0xFFFFFFFF:
        raise ValueError(f"{path}: invalid MAP magic")
    preview_size = struct.unpack_from("<I", data, 4)[0]
    cursor = 8 + preview_size
    if cursor + 24 > len(data):
        raise ValueError(f"{path}: truncated description header")
    description_size = struct.unpack_from("<I", data, cursor)[0]
    description_compressed = struct.unpack_from("<I", data, cursor + 16)[0]
    if description_size != 20 + description_compressed:
        raise ValueError(f"{path}: invalid description block size")
    cursor += 24 + description_compressed

    for block_index, minimum in enumerate((8, 28, 12)):
        if cursor + 4 > len(data):
            raise ValueError(f"{path}: truncated U block {block_index}")
        block_size = struct.unpack_from("<I", data, cursor)[0]
        cursor += 4
        if block_size < minimum or cursor + block_size > len(data):
            raise ValueError(f"{path}: invalid U block {block_index}")
        cursor += block_size

    if cursor + 4 > len(data):
        raise ValueError(f"{path}: truncated U4 block")
    u4_size = struct.unpack_from("<I", data, cursor)[0]
    if u4_size == 0:
        cursor += 4
    elif u4_size in (4, 8, 12):
        cursor += 4
        if cursor + u4_size + 4 > len(data):
            raise ValueError(f"{path}: truncated U4 payload/reserved word")
        cursor += u4_size + 4
    else:
        raise ValueError(f"{path}: unsupported U4 block size {u4_size}")

    directory_size = struct.unpack_from("<I", data, cursor)[0]
    if directory_size not in (2036, 3036):
        cursor += 4
        if cursor + 4 > len(data):
            raise ValueError(f"{path}: missing MAP directory")
        directory_size = struct.unpack_from("<I", data, cursor)[0]
    if directory_size not in (2036, 3036) or cursor + directory_size > len(data):
        raise ValueError(f"{path}: invalid MAP directory size")
    _, data_size, section_count = struct.unpack_from("<III", data, cursor)
    slots = (directory_size - 36) // 20
    if section_count == 0 or section_count > slots:
        raise ValueError(f"{path}: invalid MAP section count")
    data_offset = cursor + directory_size
    if data_offset + data_size > len(data):
        raise ValueError(f"{path}: MAP section data outside file")

    arrays = cursor + 32
    uncompressed = arrays
    stored = uncompressed + slots * 4
    ids = stored + slots * 4
    compression = ids + slots * 4
    offsets = compression + slots * 4
    map_size = None
    for index in range(section_count):
        section_id = struct.unpack_from("<I", data, ids + index * 4)[0]
        if section_id != 1050:
            continue
        unc = struct.unpack_from("<I", data, uncompressed + index * 4)[0]
        stored_size = struct.unpack_from("<I", data, stored + index * 4)[0]
        comp = struct.unpack_from("<I", data, compression + index * 4)[0]
        section_offset = struct.unpack_from("<I", data, offsets + index * 4)[0]
        if unc != 4 or stored_size != 4 or comp != 0:
            raise ValueError(f"{path}: section 1050 is not a raw four-byte value")
        if section_offset + 4 > data_size:
            raise ValueError(f"{path}: section 1050 outside section data")
        map_size = struct.unpack_from("<I", data, data_offset + section_offset)[0]
        break
    if map_size not in (160, 200, 300, 400):
        raise ValueError(f"{path}: unsupported/missing section-1050 map side {map_size}")
    return map_size, section_count


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def build_report(tex_path: Path, maps_root: Path) -> dict[str, Any]:
    tex_data = tex_path.read_bytes()
    records = parse_tex_records(tex_data)
    title_records = [r for r in records if r["section"] == TITLE_SECTION and r["text"].strip()]
    if not title_records or title_records[0]["text"].strip() != TITLE_SECTION_CAPTION:
        raise ValueError(
            f"sh.tex section {TITLE_SECTION} does not begin with expected caption "
            f"{TITLE_SECTION_CAPTION!r}"
        )
    titles = title_records[1:]
    map_files = sorted((p for p in maps_root.rglob("*.map") if p.is_file()),
                       key=lambda p: p.as_posix().casefold())
    if not map_files:
        raise ValueError(f"no MAP files found under {maps_root}")

    exact_index: dict[str, Path] = {}
    loose_index: dict[str, Path] = {}
    parsed_maps: dict[Path, dict[str, Any]] = {}
    failures = []
    for path in map_files:
        try:
            side, section_count = parse_map_size(path)
        except (OSError, ValueError, struct.error) as error:
            failures.append({"file": path.name, "error": str(error)})
            continue
        key = normalize(path.stem)
        loose_key = normalize_terminal_punctuation(path.stem)
        if key in exact_index:
            raise ValueError(f"duplicate normalized MAP filename stem: {path.name}")
        exact_index[key] = path
        loose_index.setdefault(loose_key, path)
        parsed_maps[path] = {
            "map_side": side,
            "section_count": section_count,
            "bytes": path.stat().st_size,
            "sha256": sha256_file(path),
        }

    bindings = []
    for title_record in titles:
        title = title_record["text"].strip()
        exact = exact_index.get(normalize(title))
        punctuation = None if exact else loose_index.get(normalize_terminal_punctuation(title))
        path = exact or punctuation
        binding = {
            "title_index": title_record["record"],
            "title": title,
            "tex_section": TITLE_SECTION,
            "tex_record": title_record["record"],
            "match_kind": "exact" if exact else "punctuation_only" if punctuation else "unmatched",
            "map_file": path.name if path else None,
        }
        if path is not None:
            binding.update(parsed_maps[path])
            binding["relative_path"] = path.relative_to(maps_root).as_posix()

        english_name = ENGLISH_MAP_NAMES.get(title)
        english_path = maps_root / english_name if english_name else None
        english_identical = False
        if english_path is not None and english_path.is_file() and path is not None:
            try:
                english_side, english_sections = parse_map_size(english_path)
                english_sha = sha256_file(english_path)
                english_bytes = english_path.stat().st_size
                english_identical = (
                    english_bytes == path.stat().st_size
                    and english_sha == sha256_file(path)
                )
                binding.update({
                    "english_map_file": english_name,
                    "english_map_bytes": english_bytes,
                    "english_map_sha256": english_sha,
                    "english_map_side": english_side,
                    "english_section_count": english_sections,
                    "english_byte_identical": english_identical,
                })
            except (OSError, ValueError, struct.error):
                binding.update({
                    "english_map_file": english_name,
                    "english_byte_identical": False,
                })
        else:
            binding.update({
                "english_map_file": english_name,
                "english_byte_identical": False,
            })
        bindings.append(binding)

    counts = {kind: sum(1 for item in bindings if item["match_kind"] == kind)
              for kind in ("exact", "punctuation_only", "unmatched")}
    return {
        "schema_version": 2,
        "scope": "sh.tex section 219 standalone mission title list to named MAP filenames; no campaign routing.",
        "sources": {
            "sh_tex": {
                "filename": tex_path.name,
                "bytes": len(tex_data),
                "sha256": hashlib.sha256(tex_data).hexdigest(),
                "title_section": TITLE_SECTION,
                "title_section_caption": TITLE_SECTION_CAPTION,
            },
            "maps_root": str(maps_root),
            "map_file_count": len(map_files),
        },
        "result": {
            "map_files_scanned": len(map_files),
            "map_files_structurally_parsed": len(parsed_maps),
            "structural_failures": len(failures),
            "standalone_title_count": len(titles),
            "exact_filename_matches": counts["exact"],
            "punctuation_only_matches": counts["punctuation_only"],
            "unmatched_titles": counts["unmatched"],
            "english_ascii_counterparts": sum(1 for item in bindings if item["english_map_file"]),
            "english_ascii_counterparts_byte_identical": sum(1 for item in bindings if item["english_byte_identical"]),
            "failures": failures,
        },
        "standalone_missions": bindings,
        "interpretation_limits": [
            "The section caption identifies these entries as standalone missions, not the military or economic campaign.",
            "A punctuation-only match removes only terminal question/exclamation/ellipsis marks after exact matching fails.",
            "No numeric missionN.map campaign routing or gameplay objective/trigger semantics are inferred.",
        ],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sh_tex", type=Path)
    parser.add_argument("maps_root", type=Path)
    parser.add_argument("--json-out", type=Path, required=True)
    args = parser.parse_args()
    try:
        report = build_report(args.sh_tex, args.maps_root)
    except (OSError, ValueError, struct.error) as error:
        parser.exit(2, f"ERROR: {error}\n")
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["result"], ensure_ascii=False))
    return 0 if (
        report["result"]["structural_failures"] == 0
        and report["result"]["unmatched_titles"] == 0
        and report["result"]["english_ascii_counterparts_byte_identical"]
            == report["result"]["standalone_title_count"]
    ) else 1


if __name__ == "__main__":
    raise SystemExit(main())
