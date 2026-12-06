#!/usr/bin/env python3
"""Read exact PE32 data for indexed indirect-CALL table candidates.

Observed DWORD contents are kept separate from proven table bounds. The source
EXE and CFG catalog are hash-pinned; no guest dispatch registrations are emitted.
"""
from __future__ import annotations
import argparse, bisect, hashlib, json, re, struct
from pathlib import Path
from typing import Any

EXPECTED_SIZE = 2_787_616
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
IMAGE_BASE = 0x00400000
TEXT_VA = 0x00401000
TEXT_SIZE = 0x001507B6

# (owner function VA, indirect CALL VA, indexed DWORD table VA, index reg, target reg)
CALL_SITES = [
    (0x00406B00, 0x00406FC6, 0x00566028, "ecx", "edx"),
    (0x004070D0, 0x004071AF, 0x00566028, "ecx", "edx"),
    (0x004071D0, 0x004072B4, 0x00566028, "edx", "eax"),
    (0x00407B50, 0x00408124, 0x00566028, "ecx", "edx"),
    (0x0041D400, 0x0041D5F8, 0x00567080, "eax", "ecx"),
    (0x0046CB00, 0x0046CB97, 0x0061B4C0, "eax", "ecx"),
    (0x0046CC20, 0x0046CD4C, 0x0061B4C0, "edx", "eax"),
    (0x0046CC20, 0x0046CE1A, 0x0061B4C0, "eax", "ecx"),
    (0x00474550, 0x00474629, 0x0061B4C0, "ecx", "edx"),
    (0x00474550, 0x00474702, 0x0061B4C0, "edx", "eax"),
    (0x00474720, 0x004747B8, 0x0061B4C0, "edx", "eax"),
    (0x0048BDD0, 0x0048BE0F, 0x0061B6FC, "eax", "ecx"),
    (0x004B7280, 0x004B754F, 0x00624F88, "ecx", "edx"),
    (0x004B76B0, 0x004B777C, 0x00624FD8, "eax", "ecx"),
    (0x004B99D0, 0x004B9BEB, 0x00624F88, "edx", "eax"),
    (0x0052F5F0, 0x0053008B, 0x0062AAF8, "edx", "eax"),
]
TABLE_BASES = sorted({row[2] for row in CALL_SITES})


class PEError(ValueError):
    pass


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class PE32:
    def __init__(self, path: Path):
        self.path = path
        self.data = path.read_bytes()
        digest = sha256(self.data)
        if len(self.data) != EXPECTED_SIZE or digest != EXPECTED_SHA256:
            raise PEError("unpinned PE32: %d bytes SHA-256 %s" % (len(self.data), digest))
        b = self.data
        if len(b) < 64 or b[:2] != b"MZ":
            raise PEError("invalid DOS header")
        nt = struct.unpack_from("<I", b, 0x3C)[0]
        if nt + 24 > len(b) or b[nt:nt + 4] != b"PE\0\0":
            raise PEError("invalid PE signature")
        coff = nt + 4
        if struct.unpack_from("<H", b, coff)[0] != 0x14C:
            raise PEError("PE is not i386")
        nsec = struct.unpack_from("<H", b, coff + 2)[0]
        opt_size = struct.unpack_from("<H", b, coff + 16)[0]
        opt = coff + 20
        if opt + opt_size > len(b) or opt_size < 96:
            raise PEError("truncated optional header")
        if struct.unpack_from("<H", b, opt)[0] != 0x10B:
            raise PEError("PE is not PE32")
        self.image_base = struct.unpack_from("<I", b, opt + 28)[0]
        entry_rva = struct.unpack_from("<I", b, opt + 16)[0]
        if self.image_base != IMAGE_BASE or self.image_base + entry_rva != 0x005394D4:
            raise PEError("unexpected image base or entrypoint")
        section_table = opt + opt_size
        self.sections: list[dict[str, Any]] = []
        for i in range(nsec):
            o = section_table + i * 40
            if o + 40 > len(b):
                raise PEError("truncated section table")
            name = b[o:o + 8].split(b"\0", 1)[0].decode("ascii", "replace")
            vs, va, rs, ro = struct.unpack_from("<IIII", b, o + 8)
            ch = struct.unpack_from("<I", b, o + 36)[0]
            self.sections.append({"name": name, "va": self.image_base + va,
                                  "virtual_size": vs, "raw_size": rs,
                                  "raw_offset": ro, "characteristics": ch})
        text = [x for x in self.sections if x["name"] == ".text"]
        if len(text) != 1 or text[0]["va"] != TEXT_VA or text[0]["virtual_size"] != TEXT_SIZE:
            raise PEError("unexpected .text layout")
        self.text_end = TEXT_VA + TEXT_SIZE

    def locate(self, va: int, size: int = 4) -> tuple[dict[str, Any], int]:
        rva = va - self.image_base
        if rva < 0:
            raise PEError("VA below image base: 0x%08X" % va)
        for sec in self.sections:
            sec_rva = sec["va"] - self.image_base
            delta = rva - sec_rva
            if 0 <= delta and delta + size <= sec["raw_size"]:
                off = sec["raw_offset"] + delta
                if off < 0 or off + size > len(self.data):
                    raise PEError("raw file range invalid for 0x%08X" % va)
                return sec, off
        raise PEError("VA 0x%08X is not in file-backed section data" % va)

    def read_u32(self, va: int) -> tuple[int, str]:
        sec, off = self.locate(va, 4)
        return struct.unpack_from("<I", self.data, off)[0], sec["name"]


def load_catalog(path: Path):
    data = json.loads(path.read_text(encoding="utf-8"))
    rows = data.get("functions")
    if not isinstance(rows, list) or not rows:
        raise ValueError("empty or malformed PCRecomp catalog")
    starts, aliases, extents = set(), set(), []
    for row in rows:
        va = int(row["address"])
        if row.get("entry_kind") == "start":
            starts.add(va)
            end = int(row.get("end", va))
            if end > va:
                extents.append((va, end, va))
        elif row.get("entry_kind") == "alias":
            aliases.add(va)
    extents.sort()
    return starts, aliases, extents


def classify(value, starts, aliases, extent_starts, extents, text_end):
    if value == 0:
        return "zero"
    if value in starts:
        return "catalog_start"
    if value in aliases:
        return "catalog_alias"
    if TEXT_VA <= value < text_end:
        ix = bisect.bisect_right(extent_starts, value) - 1
        if ix >= 0 and extents[ix][0] <= value < extents[ix][1]:
            return "inside_catalog_function_extent"
        return "inside_text_unmapped"
    return "outside_text"


def get_callsite_evidence(catalog_path):
    data = json.loads(catalog_path.read_text(encoding="utf-8"))
    rows = {int(row["address"]): row for row in data["functions"]}
    out = []
    for owner, call, base, index_reg, dest_reg in CALL_SITES:
        row = rows.get(owner)
        item = {
            "owner_va": "0x%08X" % owner,
            "call_va": "0x%08X" % call,
            "table_base_va": "0x%08X" % base,
            "index_register": index_reg,
            "target_register": dest_reg,
            "owner_catalog_row_present": row is not None,
            "indexed_loads": [],
        }
        if row is None:
            out.append(item)
            continue
        for block in row.get("blocks", []):
            insns = block.get("instructions", [])
            for idx, ins in enumerate(insns):
                op = str(ins.get("op_str", "")).lower().replace(" ", "")
                mnem = str(ins.get("mnemonic", "")).lower()
                base_expr = "[%s*4+0x%x]" % (index_reg, base)
                dst = op.split(",", 1)[0]
                if mnem != "mov" or dst != dest_reg or base_expr not in op:
                    continue
                prev = insns[max(0, idx - 12):idx]
                compares = []
                for p in prev:
                    pm = str(p.get("mnemonic", "")).lower()
                    po = str(p.get("op_str", "")).lower().replace(" ", "")
                    if pm in {"cmp", "test"} and re.search(r"(^|,)%s(,|$)" % re.escape(index_reg), po):
                        compares.append({"va": "0x%08X" % int(p["address"]),
                                         "mnemonic": pm, "op_str": p.get("op_str", "")})
                item["indexed_loads"].append({
                    "load_va": "0x%08X" % int(ins["address"]),
                    "mnemonic": mnem,
                    "op_str": ins.get("op_str", ""),
                    "same_block_preceding_index_compares": compares[-2:],
                    "block_start": "0x%08X" % int(block["start"]),
                })
        out.append(item)
    return out


def scan_table(pe, base, starts, aliases, extent_starts, extents, max_entries):
    section, base_offset = pe.locate(base, 4)
    remaining = section["raw_size"] - (base_offset - section["raw_offset"])
    count = min(max_entries, remaining // 4)
    entries, pointer_targets, stop = [], 0, None
    non_code_run = 0
    for i in range(count):
        slot = base + i * 4
        value, _ = pe.read_u32(slot)
        kind = classify(value, starts, aliases, extent_starts, extents, pe.text_end)
        if kind in {"catalog_start", "catalog_alias", "inside_catalog_function_extent"}:
            pointer_targets += 1
            non_code_run = 0
        else:
            non_code_run += 1
            if stop is None and non_code_run >= 3:
                stop = i - 2
        entries.append({"index": i, "slot_va": "0x%08X" % slot,
                        "value_va": "0x%08X" % value, "classification": kind})
    return {
        "base_va": "0x%08X" % base, "section": section["name"],
        "raw_offset": base_offset, "max_entries_requested": max_entries,
        "entries_read": count, "contiguous_pointer_entries_before_first_3_non_code": stop,
        "catalog_or_function_extent_targets_in_scan": pointer_targets,
        "entries": entries,
        "extent_status": "OBSERVATION_WINDOW_ONLY_NOT_PROVEN_TABLE_BOUND",
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--exe", type=Path, required=True)
    ap.add_argument("--catalog", type=Path, required=True)
    ap.add_argument("--json-out", type=Path, required=True)
    ap.add_argument("--md-out", type=Path, required=True)
    ap.add_argument("--max-entries", type=int, default=64)
    args = ap.parse_args()
    if not 1 <= args.max_entries <= 512:
        ap.error("--max-entries must be within 1..512")
    pe = PE32(args.exe)
    starts, aliases, extents = load_catalog(args.catalog)
    extent_starts = [x[0] for x in extents]
    sites = get_callsite_evidence(args.catalog)
    tables = [scan_table(pe, base, starts, aliases, extent_starts, extents, args.max_entries)
              for base in TABLE_BASES]
    report = {
        "schema_version": 1,
        "source": {"exe": args.exe.name, "bytes": len(pe.data),
                   "sha256": sha256(pe.data), "catalog": args.catalog.name,
                   "catalog_sha256": sha256(args.catalog.read_bytes()),
                   "image_base": "0x%08X" % pe.image_base,
                   "text_range": ["0x%08X" % TEXT_VA, "0x%08X" % pe.text_end]},
        "catalog": {"start_entries": len(starts), "alias_entries": len(aliases),
                    "start_extents": len(extents)},
        "method": {"candidate_bases": len(TABLE_BASES), "indexed_target_load_sites": len(CALL_SITES),
                   "entry_window": args.max_entries,
                   "limits": ["Code-looking pointers are not proven callable targets.",
                              "The first non-code run is a scan heuristic, not a table bound.",
                              "No index domain is certified unless separately proven from all paths.",
                              "Aliases and shared epilogues remain separate catalog semantics."]},
        "call_sites": sites, "tables": tables,
    }
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    lines = [
        "# Stronghold HD 1.11 indexed indirect-CALL table byte audit", "",
        "- PE32 SHA-256: %s" % report["source"]["sha256"],
        "- CFG catalog SHA-256: %s" % report["source"]["catalog_sha256"],
        "- Catalog starts / aliases: %d / %d" % (len(starts), len(aliases)),
        "- Candidate bases / indexed callsites: %d / %d" % (len(TABLE_BASES), len(CALL_SITES)),
        "", "## Candidate table observations", "",
        "| Candidate base | Section | Entries read | Code-target entries | First 3-non-code stop |",
        "|---:|---|---:|---:|---:|",
    ]
    for table in tables:
        stop = table["contiguous_pointer_entries_before_first_3_non_code"]
        lines.append("| %s | %s | %d | %d | %s |" %
                     (table["base_va"], table["section"], table["entries_read"],
                      table["catalog_or_function_extent_targets_in_scan"],
                      str(stop) if stop is not None else "not observed"))
    lines.extend(["", "## Indexed load provenance", ""])
    for site in sites:
        lines.append("- Owner %s, CALL %s, base %s, index %s, target %s" %
                     (site["owner_va"], site["call_va"], site["table_base_va"],
                      site["index_register"], site["target_register"]))
        for load in site["indexed_loads"]:
            lines.append("  - Load %s: %s; same-block preceding index compares: %s" %
                         (load["load_va"], load["op_str"],
                          json.dumps(load["same_block_preceding_index_compares"])))
        if not site["indexed_loads"]:
            lines.append("  - No matching load recovered in the owner's catalog blocks.")
    lines.extend([
        "", "## Interpretation", "",
        "This report reads actual DWORD contents from the exact hash-pinned PE32 and classifies each value against the exact PCRecomp catalog. It is an evidence-producing scan, not automatic certification of table bounds or target callability. Only exact catalog starts/aliases or in-extent addresses receive those classifications; other values remain unclassified. Index-domain comparisons are reported only when they precede the matched load in the same catalog block.",
        "", "G1 remains open until each table's complete index domain, extent, target semantics, and all unresolved indirect-call sources are proven. No dispatch registration is generated by this tool.", "",
    ])
    args.md_out.write_text("\n".join(lines), encoding="utf-8")
    print("TABLE_BYTE_AUDIT_PASS: tables=%d sites=%d starts=%d aliases=%d" %
          (len(tables), len(sites), len(starts), len(aliases)))
    for table in tables:
        print("%s %s code_targets=%d/%d" %
              (table["base_va"], table["section"],
               table["catalog_or_function_extent_targets_in_scan"], table["entries_read"]))


if __name__ == "__main__":
    try:
        main()
    except (OSError, PEError, ValueError, KeyError, json.JSONDecodeError, struct.error) as exc:
        raise SystemExit("TABLE_BYTE_AUDIT_FAIL: %s" % exc)
