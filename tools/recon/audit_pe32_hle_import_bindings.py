#!/usr/bin/env python3
"""Audit exact Stronghold HD PE32 import-name coverage against the compiled HLE registries.

This is a static symbol-coverage check only. It does not prove Win32 ABI semantics,
DLL initialization, exception correctness, or successful original-game execution.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
from collections import Counter
from pathlib import Path
from typing import Any

EXPECTED_EXE_BYTES = 2_787_616
EXPECTED_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_IMPORTS = 185


class AuditError(ValueError):
    pass


def normalize_module(value: str) -> str:
    if not isinstance(value, str) or not value.strip():
        raise AuditError("empty import module")
    return value.replace("\\", "/").rsplit("/", 1)[-1].strip().lower()


def initializer_body(source: str, declaration: str) -> str:
    """Extract a C initializer using balanced braces, ignoring comments and literals."""
    start = source.find(declaration)
    if start < 0:
        raise AuditError(f"initializer declaration not found: {declaration}")
    open_brace = source.find("{", start + len(declaration))
    if open_brace < 0:
        raise AuditError(f"initializer has no opening brace: {declaration}")

    depth = 0
    state = "code"
    index = open_brace
    while index < len(source):
        char = source[index]
        next_char = source[index + 1] if index + 1 < len(source) else ""

        if state == "code":
            if char == "/" and next_char == "/":
                state = "line_comment"
                index += 2
                continue
            if char == "/" and next_char == "*":
                state = "block_comment"
                index += 2
                continue
            if char == '"':
                state = "string"
            elif char == "'":
                state = "character"
            elif char == "{":
                depth += 1
            elif char == "}":
                depth -= 1
                if depth == 0:
                    return source[open_brace + 1:index]
                if depth < 0:
                    break
        elif state == "string":
            if char == "\\\\":
                index += 2
                continue
            if char == '"':
                state = "code"
        elif state == "character":
            if char == "\\\\":
                index += 2
                continue
            if char == "'":
                state = "code"
        elif state == "line_comment":
            if char in "\\r\\n":
                state = "code"
        elif state == "block_comment":
            if char == "*" and next_char == "/":
                state = "code"
                index += 2
                continue

        index += 1

    raise AuditError(f"initializer has no balanced closing brace: {declaration}")


def parse_declared_count(header: str, symbol: str) -> int:
    match = re.search(r"\b" + re.escape(symbol) + r"\s*=\s*(\d+)u?\b", header)
    if not match:
        raise AuditError(f"header count not found: {symbol}")
    return int(match.group(1))


def parse_hle_registry(
    registry_source: str,
    registry_header: str,
    clock_source: str,
    expected_clock_count: int = 9,
) -> list[dict[str, Any]]:
    named_body = initializer_body(
        registry_source,
        "static const StrongholdWin32HleExport exports[] =",
    )
    ordinal_body = initializer_body(
        registry_source,
        "static const StrongholdWin32HleOrdinalExport ordinal_exports[] =",
    )
    clock_body = initializer_body(
        clock_source,
        "const StrongholdClockImportSpec specs[] =",
    )

    named = [
        {"kind": "name", "module": module, "symbol": symbol, "handler": handler,
         "source": "win32_hle_registry.c"}
        for module, symbol, handler in re.findall(
            r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*(stronghold_[A-Za-z0-9_]+)\s*\}',
            named_body,
        )
    ]
    ordinal = [
        {"kind": "ordinal", "module": module, "ordinal": int(number),
         "handler": handler, "source": "win32_hle_registry.c"}
        for module, number, handler in re.findall(
            r'\{\s*"([^"]+)"\s*,\s*(\d+)u?\s*,\s*(stronghold_[A-Za-z0-9_]+)\s*\}',
            ordinal_body,
        )
    ]
    clock = [
        {"kind": "name", "module": module, "symbol": symbol, "handler": handler,
         "source": "clock_hle.c"}
        for module, symbol, handler in re.findall(
            r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,[^{}]*?,\s*(stronghold_clock_hle_[A-Za-z0-9_]+)\s*\}',
            clock_body,
        )
    ]

    expected_named = parse_declared_count(
        registry_header, "STRONGHOLD_WIN32_HLE_NAMED_EXPORTS"
    )
    expected_ordinal = parse_declared_count(
        registry_header, "STRONGHOLD_WIN32_HLE_ORDINAL_EXPORTS"
    )
    if len(named) != expected_named:
        raise AuditError(
            f"named HLE registry count mismatch: parsed={len(named)} header={expected_named}"
        )
    if len(ordinal) != expected_ordinal:
        raise AuditError(
            f"ordinal HLE registry count mismatch: parsed={len(ordinal)} header={expected_ordinal}"
        )
    if len(clock) != expected_clock_count:
        raise AuditError(
            f"clock HLE mapping count mismatch: parsed={len(clock)} expected={expected_clock_count}"
        )

    mappings = named + ordinal + clock
    seen: dict[tuple[Any, ...], dict[str, Any]] = {}
    duplicates: list[str] = []
    for item in mappings:
        key = (item["kind"], normalize_module(item["module"]),
               item.get("symbol") if item["kind"] == "name" else item.get("ordinal"))
        if key in seen:
            duplicates.append(f"{key}: {seen[key]['handler']} / {item['handler']}")
        else:
            seen[key] = item
    if duplicates:
        raise AuditError("duplicate HLE import mappings: " + "; ".join(duplicates))
    return mappings


def audit_import_records(
    actual_imports: list[dict[str, Any]],
    mappings: list[dict[str, Any]],
) -> dict[str, Any]:
    mapping_index: dict[tuple[Any, ...], dict[str, Any]] = {}
    for item in mappings:
        key = (item["kind"], normalize_module(item["module"]),
               item.get("symbol") if item["kind"] == "name" else item.get("ordinal"))
        if key in mapping_index:
            raise AuditError(f"duplicate mapping while auditing: {key}")
        mapping_index[key] = item

    counts = Counter()
    output = []
    missing = []
    seen_actual: set[tuple[Any, ...]] = set()
    for item in actual_imports:
        module = normalize_module(item["module"])
        kind = item["kind"]
        identity = item["symbol"] if kind == "name" else int(item["ordinal"])
        key = (kind, module, identity)
        counts[module] += 1
        if key in seen_actual:
            raise AuditError(f"duplicate symbol in exact PE import table: {key}")
        seen_actual.add(key)
        mapping = mapping_index.get(key)
        record = {
            "module": module,
            "kind": kind,
            "symbol": identity,
            "iat_va": item.get("iat_va"),
            "status": "BOUND" if mapping else "UNBOUND",
            "handler": mapping["handler"] if mapping else None,
            "binding_source": mapping["source"] if mapping else None,
        }
        output.append(record)
        if mapping is None:
            missing.append(record)

    resolved = len(output) - len(missing)
    return {
        "actual_import_count": len(actual_imports),
        "resolved_import_count": resolved,
        "unresolved_import_count": len(missing),
        "module_count": len(counts),
        "module_counts": dict(sorted(counts.items())),
        "unresolved": missing,
        "imports": output,
        "status": "PASS" if not missing else "FAIL",
    }


def pe_import_record(
    module: str,
    name: bytes | None,
    ordinal: int | None,
    address: int,
) -> dict[str, Any]:
    """Preserve ordinal-import identity even when a parser resolves its export name."""
    record = {"module": module, "iat_va": f"0x{int(address):08X}"}
    if ordinal is not None:
        record.update({"kind": "ordinal", "ordinal": int(ordinal)})
        return record
    if name is None:
        raise AuditError(f"PE import has neither name nor ordinal at IAT 0x{int(address):08X}")
    record.update({"kind": "name", "symbol": name.decode("ascii")})
    return record


def read_pe_imports(path: Path) -> tuple[list[dict[str, Any]], dict[str, Any]]:
    try:
        import pefile
    except ImportError as exc:
        raise AuditError("pefile is required (install pinned PCRecomp requirements)") from exc

    data = path.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != EXPECTED_EXE_BYTES or digest != EXPECTED_EXE_SHA256:
        raise AuditError(
            f"wrong source PE32: bytes={len(data)} sha256={digest}"
        )
    pe = pefile.PE(str(path), fast_load=True)
    pe.parse_data_directories(
        directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]]
    )
    imports: list[dict[str, Any]] = []
    for descriptor in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        module = descriptor.dll.decode("ascii")
        for entry in descriptor.imports:
            imports.append(
                pe_import_record(
                    module,
                    entry.name,
                    getattr(entry, "ordinal", None),
                    entry.address,
                )
            )
    metadata = {
        "exe": path.name,
        "bytes": len(data),
        "sha256": digest,
        "image_base": f"0x{int(pe.OPTIONAL_HEADER.ImageBase):08X}",
        "entry_point_va": f"0x{int(pe.OPTIONAL_HEADER.ImageBase + pe.OPTIONAL_HEADER.AddressOfEntryPoint):08X}",
    }
    pe.close()
    return imports, metadata


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--registry", type=Path, required=True)
    parser.add_argument("--registry-header", type=Path, required=True)
    parser.add_argument("--clock", type=Path, required=True)
    parser.add_argument("--json-out", type=Path, required=True)
    parser.add_argument("--md-out", type=Path, required=True)
    args = parser.parse_args()

    actual, pe_metadata = read_pe_imports(args.exe)
    mappings = parse_hle_registry(
        args.registry.read_text(encoding="utf-8"),
        args.registry_header.read_text(encoding="utf-8"),
        args.clock.read_text(encoding="utf-8"),
    )
    audit = audit_import_records(actual, mappings)
    report = {
        "schema": "stronghold-hd-pe32-hle-import-coverage-v1",
        "source": pe_metadata,
        "registry": {
            "named_exports": sum(item["source"] == "win32_hle_registry.c" and item["kind"] == "name" for item in mappings),
            "ordinal_exports": sum(item["source"] == "win32_hle_registry.c" and item["kind"] == "ordinal" for item in mappings),
            "clock_exports": sum(item["source"] == "clock_hle.c" for item in mappings),
            "unique_mappings": len(mappings),
        },
        "audit": audit,
        "interpretation": (
            "Exact static PE import-name/ordinal coverage only. This does not prove API ABI semantics, "
            "correct side effects, guest DLL loading, forwarded exports, DllMain, exception behavior, "
            "original entrypoint execution, or gameplay."
        ),
    }

    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    lines = [
        "# Stronghold HD 1.11 — exact PE32 HLE import coverage audit",
        "",
        f"- PE32 bytes: {pe_metadata['bytes']}",
        f"- PE32 SHA-256: `{pe_metadata['sha256']}`",
        f"- ImageBase / AddressOfEntryPoint: {pe_metadata['image_base']} / {pe_metadata['entry_point_va']}",
        f"- Exact imports: {audit['actual_import_count']} across {audit['module_count']} modules",
        f"- Static HLE symbol coverage: {audit['resolved_import_count']}/{audit['actual_import_count']}",
        f"- HLE declarations: {report['registry']['named_exports']} named + {report['registry']['ordinal_exports']} ordinal + {report['registry']['clock_exports']} clock",
        f"- Result: **{audit['status']}**",
        "",
        "## Per-module import counts",
        "",
        "| Module | Imports |",
        "|---|---:|",
    ]
    lines.extend(f"| {module} | {count} |" for module, count in audit["module_counts"].items())
    if audit["unresolved"]:
        lines.extend(["", "## Unbound imports", ""])
        lines.extend(
            f"- {item['module']}!{item['symbol']} (IAT {item['iat_va']})"
            for item in audit["unresolved"]
        )
    lines.extend([
        "",
        "## Acceptance boundary",
        "",
        "This is exact static PE import-name/ordinal coverage only. It does not establish ABI semantics, "
        "correct side effects, module loading/forwarding/DllMain, or runtime entrypoint execution. "
        "A full 185/185 symbol match is not a gameplay gate closure.",
        "",
    ])
    args.md_out.write_text("\n".join(lines), encoding="utf-8")

    print(
        "PE32_HLE_IMPORT_AUDIT",
        f"imports={audit['actual_import_count']}",
        f"resolved={audit['resolved_import_count']}",
        f"unresolved={audit['unresolved_import_count']}",
        f"modules={audit['module_count']}",
        f"status={audit['status']}",
    )
    for item in audit["unresolved"]:
        symbol = item["symbol"]
        print(
            "PE32_HLE_IMPORT_UNBOUND",
            f"{item['module']}!{symbol}",
            f"IAT={item['iat_va']}",
            f"kind={item['kind']}",
        )
    if audit["actual_import_count"] != EXPECTED_IMPORTS or audit["status"] != "PASS":
        return 1
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, UnicodeError, AuditError, ValueError, KeyError, TypeError) as exc:
        raise SystemExit(f"PE32_HLE_IMPORT_AUDIT_FAIL: {exc}")
