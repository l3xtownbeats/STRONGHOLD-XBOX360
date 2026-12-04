#!/usr/bin/env python3
"""Patch the pinned XSDK logger to use its Nt*-only file channel.

The optional debugger and UDP channels use POSIX stdio and sockets. Stronghold
keeps only the XSDK native file logger: NtCreateFile/NtWriteFile/NtClose.
"""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

EXPECTED_XSDK_REV = "7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c"
FORBIDDEN_CALL = re.compile(
    r"\b(?:fopen|freopen|fclose|fscanf|fread|fwrite|opendir|readdir|socket|sendto|inet_pton|DbgPrint)\s*\("
)
FORBIDDEN_PATH = re.compile(r"(?:dbgprint\.txt|net_log\.txt)", re.IGNORECASE)


def sub_once(source: str, pattern: str, replacement: str, label: str) -> str:
    updated, count = re.subn(pattern, replacement, source, count=1, flags=re.MULTILINE | re.DOTALL)
    if count != 1:
        raise ValueError(f"expected exactly one {label} region, found {count}")
    return updated


def replace_c_function(source: str, signature: str, replacement: str, label: str) -> str:
    """Replace one simple C function by parsing its balanced body braces.

    Do not couple the patch to the formatting of the following declaration:
    pinned XSDK uses both same-line and next-line opening braces.
    """
    matches = list(re.finditer(r"(?m)^" + re.escape(signature) + r"[ \t]*$", source))
    if len(matches) != 1:
        raise ValueError(f"expected exactly one {label} declaration, found {len(matches)}")

    start = matches[0].start()
    opening = source.find("{", matches[0].end())
    if opening < 0 or source[matches[0].end():opening].strip():
        raise ValueError(f"{label} declaration has no function body")

    depth = 0
    closing = -1
    for offset in range(opening, len(source)):
        char = source[offset]
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                closing = offset
                break
            if depth < 0:
                raise ValueError(f"{label} has unbalanced closing brace")
    if closing < 0:
        raise ValueError(f"{label} has an unterminated function body")

    end = closing + 1
    while source.startswith("\n", end):
        end += 1
    return source[:start] + replacement + source[end:]


def patch_source(source: str) -> str:
    if FORBIDDEN_CALL.search(source) is None and FORBIDDEN_PATH.search(source) is None:
        if all(token in source for token in ("NtCreateFile(", "NtWriteFile(", "NtClose(")):
            return source
        raise ValueError("XSDK logger already lacks optional APIs but its Nt* file logger is incomplete")

    for include in (
        "#include <arpa/inet.h>\n",
        "#include <errno.h>\n",
        "#include <sys/socket.h>\n",
    ):
        if include in source:
            if source.count(include) != 1:
                raise ValueError(f"duplicate POSIX include: {include.strip()}")
            source = source.replace(include, "", 1)

    source = sub_once(source, r"^[ \t]*NET_SEQUENCE_BYTES = 4,\n", "", "UDP sequence constant")
    source = sub_once(source, r"^[ \t]*NET_NOTE_BYTES = 96,\n", "", "UDP note constant")
    source = sub_once(
        source,
        r"^// Each line to DbgPrint[^\n]*\n[ \t]*static bool log_dbgprint;\n",
        "",
        "DbgPrint switch",
    )
    source = sub_once(
        source,
        r"^// The network log, on where net_log\.txt(?: beside the \.xex)? names the PC.*?^// The running \.xex's name,",
        "// The running .xex's name,",
        "UDP logger state",
    )

    nt_writer = """static void write_line(const char *line, size_t length_bytes)
{
    if (!log_file)
        return;
    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS status = NtWriteFile(
        log_file, 0, NULL, NULL, &io_status, line, (uint32_t)length_bytes, NULL);
    if (!NT_SUCCESS(status) || io_status.information != (uint32_t)length_bytes) {
        // Do not recurse through xsdk_log_write while its critical section is held.
        (void)NtClose(log_file);
        log_file = 0;
    }
}

"""
    source = sub_once(
        source,
        r"^static void write_line\(const char \*line, size_t length_bytes\)\n\{.*?^\}\n[ \t]*\n(?=// Opens the network log where net_log\.txt names the PC;)",
        nt_writer,
        "write_line",
    )
    source = sub_once(
        source,
        r"^// Opens the network log where net_log\.txt names the PC;.*?(?=^NTSTATUS xsdk_log_open\((?:void)?\))",
        "",
        "UDP logger implementation",
    )

    source = sub_once(
        source,
        r"^[ \t]*// Both before the file, so they get every line, the file's failures among them\.\n"
        r"[ \t]*FILE \*const dbgprint = fopen\(\"dbgprint\.txt\", \"r\"\);\n"
        r"[ \t]*if \(dbgprint\) \{\n"
        r"[ \t]*fclose\(dbgprint\);\n"
        r"[ \t]*log_dbgprint = true;\n"
        r"[ \t]*\}\n"
        r"[ \t]*char net_note\[NET_NOTE_BYTES\];\n"
        r"[ \t]*open_net_log\(net_note, sizeof net_note\);\n",
        "",
        "optional logger initialization",
    )
    source = sub_once(
        source,
        r"^[ \t]*xsdk_log_write\(\"%s\", net_note\);\n"
        r"[ \t]*if \(log_dbgprint\)\n"
        r"[ \t]*xsdk_log_write\(\"log: to DbgPrint too, as dbgprint\.txt asks\"\);\n",
        "",
        "optional logger success notes",
    )
    source = sub_once(
        source,
        r"^[ \t]*xsdk_log_write\(\"%s\", net_note\);\n(?=[ \t]*return status;)",
        "",
        "optional logger failure note",
    )
    source = replace_c_function(
        source,
        "bool xsdk_log_set_dbgprint(bool on)",
        """bool xsdk_log_set_dbgprint(bool on)
{
    (void)on;
    return false;
}

""",
        "DbgPrint control",
    )
    source = sub_once(
        source,
        r"^[ \t]*// The socket stays open for what's logged after; the title's end closes it\.\n"
        r"[ \t]*if \(net_failures\)\n"
        r"[ \t]*xsdk_log_write\(\"log: %u of %u lines not sent over the network\", "
        r"\(unsigned\)net_failures, \(unsigned\)net_sequence\);\n",
        "",
        "UDP close summary",
    )

    match = FORBIDDEN_CALL.search(source)
    if match:
        raise ValueError(f"POSIX/UDP/DbgPrint call remains: {match.group(0)}")
    path = FORBIDDEN_PATH.search(source)
    if path:
        raise ValueError(f"optional logger path remains: {path.group(0)}")
    if re.search(r"\b(?:log_dbgprint|net_fd|net_sequence|net_failures|net_datagram|net_note)\b", source):
        raise ValueError("optional logger state remains after patch")
    if not all(token in source for token in ("NtCreateFile(", "NtWriteFile(", "NtClose(")):
        raise ValueError("native NT file logger was not preserved")
    if "#include <stdio.h>" not in source:
        raise ValueError("stdio declarations for snprintf/vsnprintf must remain")
    return source


XAM_EXCEPTION_IMPORT = "xam.xex 0x7D4 SetUnhandledExceptionFilter"


def patch_import_catalogue(source: str) -> str:
    found = False
    for line_number, raw in enumerate(source.splitlines(), 1):
        fields = raw.split("#", 1)[0].split()
        if len(fields) < 3:
            continue
        library, ordinal_text, name = fields[:3]
        try:
            ordinal = int(ordinal_text, 0)
        except ValueError as error:
            raise ValueError(
                f"invalid SDK import ordinal on line {line_number}: {ordinal_text}"
            ) from error
        if name == "SetUnhandledExceptionFilter":
            if library != "xam.xex" or ordinal != 0x7D4:
                raise ValueError("SetUnhandledExceptionFilter conflicts with XAM xam.xex ordinal 0x7D4")
            if found:
                raise ValueError("duplicate SetUnhandledExceptionFilter import")
            found = True
        if library == "xam.xex" and ordinal == 0x7D4 and name != "SetUnhandledExceptionFilter":
            raise ValueError("XAM ordinal 0x7D4 is already assigned to another import")
    if found:
        return source
    if source and not source.endswith("\n"):
        source += "\n"
    return source + XAM_EXCEPTION_IMPORT + "\n"


def main() -> int:
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} XSDK_CHECKOUT", file=sys.stderr)
        return 2
    root = Path(sys.argv[1]).resolve()
    source = root / "src/log.c"
    imports_file = root / "imports/imports.txt"
    if not source.is_file() or not imports_file.is_file():
        print(f"XSDK_NT_LOG_PATCH_FAIL: source not found: {source}", file=sys.stderr)
        return 1
    revision = subprocess.run(
        ["git", "-C", str(root), "rev-parse", "HEAD"],
        check=False, capture_output=True, text=True,
    )
    if revision.returncode != 0 or revision.stdout.strip() != EXPECTED_XSDK_REV:
        print("XSDK_NT_LOG_PATCH_FAIL: refusing to patch an unpinned XSDK checkout", file=sys.stderr)
        return 1
    try:
        original = source.read_text(encoding="utf-8")
        patched = patch_source(original)
        imports_original = imports_file.read_text(encoding="utf-8")
        imports_patched = patch_import_catalogue(imports_original)
    except (OSError, UnicodeDecodeError, ValueError) as error:
        print(f"XSDK_NT_LOG_PATCH_FAIL: {error}", file=sys.stderr)
        return 1
    if patched != original:
        source.write_text(patched, encoding="utf-8")
    if imports_patched != imports_original:
        imports_file.write_text(imports_patched, encoding="utf-8")
    print("XSDK_NT_LOG_PATCH_PASS: Nt* file logger; POSIX/UDP/DbgPrint removed; XAM SetUnhandledExceptionFilter 0x7D4 pinned")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
