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


def function_bounds(source: str, signature: str, label: str) -> tuple[int, int]:
    declaration_pattern = (
        r"(?m)^" + re.escape(signature) +
        r"[ \t]*(?:\r?\n[ \t]*)?(?=\{)"
    )
    matches = list(re.finditer(declaration_pattern, source))
    if len(matches) != 1:
        raise ValueError(f"expected exactly one {label} declaration, found {len(matches)}")
    start = matches[0].start()
    opening = source.find("{", matches[0].end())
    if opening < 0 or source[matches[0].end():opening].strip():
        raise ValueError(f"{label} declaration has no function body")
    depth = 0
    for offset in range(opening, len(source)):
        if source[offset] == "{":
            depth += 1
        elif source[offset] == "}":
            depth -= 1
            if depth == 0:
                return start, offset + 1
            if depth < 0:
                raise ValueError(f"{label} has an unbalanced body")
    raise ValueError(f"{label} has an unterminated function body")


def replace_c_function(source: str, signature: str, replacement: str, label: str) -> str:
    start, end = function_bounds(source, signature, label)
    return source[:start] + replacement + source[end:]


def remove_network_logger(source: str) -> str:
    marker = "// Opens the network log where net_log.txt"
    index = source.find(marker)
    if index < 0:
        raise ValueError("pinned XSDK network logger marker not found")
    start = source.rfind("\n", 0, index) + 1
    signature = "static void open_net_log(char *note, size_t note_bytes)"
    _, end = function_bounds(source, signature, "UDP logger")
    return source[:start] + source[end:]


def patch_source(source: str) -> str:
    if "STRONGHOLD_NT_ONLY_LOGGER_V1" in source:
        match = FORBIDDEN_CALL.search(source)
        if match:
            raise ValueError(f"patched XSDK logger contains forbidden call: {match.group(0)}")
        path = FORBIDDEN_PATH.search(source)
        if path:
            raise ValueError(f"patched XSDK logger contains forbidden path: {path.group(0)}")
        if re.search(r"\b(?:log_dbgprint|net_fd|net_sequence|net_failures|net_datagram|net_note|net_to)\b", source):
            raise ValueError("patched XSDK logger still contains optional logger state")
        if not all(token in source for token in ("NtCreateFile(", "NtWriteFile(", "NtClose(")):
            raise ValueError("patched XSDK logger is missing an Nt* file operation")
        return source

    required_source_markers = (
        '#include <arpa/inet.h>',
        '#include <sys/socket.h>',
        'static bool log_dbgprint;',
        'static int net_fd = -1;',
        'static void log_name(char *name, size_t name_bytes)',
        'static void write_line(const char *line, size_t length_bytes)',
        'static void open_net_log(char *note, size_t note_bytes)',
        'NTSTATUS xsdk_log_open(void)',
        'bool xsdk_log_set_dbgprint(bool on)',
        'const char *xsdk_log_path(void)',
        'void xsdk_log_write_bytes(const char *bytes, size_t length_bytes)',
        'void xsdk_log_close(void)',
        'static const LogFolder log_folders[]',
    )
    missing = [marker for marker in required_source_markers if marker not in source]
    if missing:
        raise ValueError("pinned XSDK logger source markers missing: " + ", ".join(missing))

    for include in ('#include <arpa/inet.h>\n', '#include <errno.h>\n', '#include <sys/socket.h>\n'):
        if include not in source or source.count(include) != 1:
            raise ValueError(f"expected exactly one optional POSIX include: {include.strip()}")
        source = source.replace(include, "", 1)

    # Keep the XEX-derived log name and destination order; remove only DbgPrint/UDP state.
    state_start = source.find("// Each line to DbgPrint as well")
    state_end = source.find("// The running .xex's name,", state_start)
    if state_start < 0 or state_end < 0:
        raise ValueError("pinned XSDK optional logger state block not found")
    source = source[:state_start] + source[state_end:]

    for token in ("NET_SEQUENCE_BYTES", "NET_NOTE_BYTES"):
        matches = list(re.finditer(r"(?m)^[ \t]*" + token + r" = [^,\n]*,\n", source))
        if len(matches) != 1:
            raise ValueError(f"expected exactly one optional constant {token}, found {len(matches)}")
        source = source[:matches[0].start()] + source[matches[0].end():]

    source = remove_network_logger(source)
    source = replace_c_function(
        source,
        "static void write_line(const char *line, size_t length_bytes)",
        """/* STRONGHOLD_NT_ONLY_LOGGER_V1 */
static void write_line(const char *line, size_t length_bytes)
{
    if (log_file == 0u || line == NULL || length_bytes == 0u ||
        length_bytes > UINT32_MAX)
        return;

    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS status = NtWriteFile(
        log_file, 0u, NULL, NULL, &io_status,
        line, (uint32_t)length_bytes, NULL);
    if (!NT_SUCCESS(status) || io_status.information != (uint32_t)length_bytes) {
        const HANDLE failed_handle = log_file;
        const NTSTATUS close_status = NtClose(failed_handle);
        if (NT_SUCCESS(close_status)) {
            log_file = 0u;
            log_path[0] = '\\0';
        }
    }
}
""",
        "NT-only write_line",
    )
    source = replace_c_function(
        source,
        "NTSTATUS xsdk_log_open(void)",
        """NTSTATUS xsdk_log_open(void)
{
    RtlInitializeCriticalSection(&log_lock);
    char name[LOG_NAME_BYTES];
    log_name(name, sizeof(name));

    NTSTATUS status = STATUS_NOT_IMPLEMENTED;
    for (size_t i = 0u; i < sizeof(log_folders) / sizeof(log_folders[0]); ++i) {
        char path[LOG_PATH_BYTES];
        const int length = snprintf(path, sizeof(path), "%s%s",
                                    log_folders[i].folder, name);
        if (length <= 0 || (size_t)length >= sizeof(path)) {
            status = STATUS_INVALID_PARAMETER;
            continue;
        }

        HANDLE handle = 0u;
        status = create_file(&handle, log_folders[i].root_directory, path);
        if (NT_SUCCESS(status)) {
            log_file = handle;
            memcpy(log_path, path, (size_t)length + 1u);
            xsdk_log_write("log: %s", path);
            xsdk_log_write("log: named after %s",
                           ExLoadedImageName ? ExLoadedImageName : "nothing");
            return status;
        }
    }
    log_file = 0u;
    log_path[0] = '\\0';
    return status;
}
""",
        "NT-only xsdk_log_open",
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
        "disabled DbgPrint switch",
    )
    source = replace_c_function(
        source,
        "void xsdk_log_close(void)",
        """void xsdk_log_close(void)
{
    RtlEnterCriticalSection(&log_lock);
    if (log_file != 0u) {
        const HANDLE handle = log_file;
        const NTSTATUS status = NtClose(handle);
        if (NT_SUCCESS(status)) {
            log_file = 0u;
            log_path[0] = '\\0';
        }
    }
    RtlLeaveCriticalSection(&log_lock);
}
""",
        "NT-only xsdk_log_close",
    )

    match = FORBIDDEN_CALL.search(source)
    if match:
        raise ValueError(f"POSIX/UDP/DbgPrint call remains: {match.group(0)}")
    path = FORBIDDEN_PATH.search(source)
    if path:
        raise ValueError(f"optional logger path remains: {path.group(0)}")
    if re.search(r"\b(?:log_dbgprint|net_fd|net_sequence|net_failures|net_datagram|net_note|net_to)\b", source):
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
