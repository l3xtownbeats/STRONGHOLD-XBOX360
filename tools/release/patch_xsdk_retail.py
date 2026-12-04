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


NT_ONLY_LOGGER_SOURCE = r'''/* STRONGHOLD_NT_ONLY_LOGGER_V1 */
#include "xsdk/log.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "xsdk/kernel.h"

enum {
    LOG_LINE_BYTES = 512,
    LOG_PATH_BYTES = 128
};

static RTL_CRITICAL_SECTION log_lock;
static bool log_lock_ready;
static HANDLE log_file;
static char log_line[LOG_LINE_BYTES];
static char log_path[LOG_PATH_BYTES];
static NTSTATUS log_last_status = STATUS_SUCCESS;

static NTSTATUS open_log_file(HANDLE *handle, const char *path)
{
    if (handle == NULL || path == NULL)
        return STATUS_INVALID_PARAMETER;

    const size_t path_bytes = strlen(path);
    if (path_bytes == 0u || path_bytes >= LOG_PATH_BYTES || path_bytes > UINT16_MAX - 1u)
        return STATUS_INVALID_PARAMETER;

    const ANSI_STRING name = {
        .length = (uint16_t)path_bytes,
        .maximum_length = (uint16_t)(path_bytes + 1u),
        .pointer = path
    };
    const OBJECT_ATTRIBUTES attributes = {
        .root_directory = OB_DOS_DEVICES,
        .name = &name,
        .attributes = 0u
    };
    IO_STATUS_BLOCK io_status = { 0 };
    static const uint64_t reserve_bytes = 1024u * 1024u;

    return NtCreateFile(
        handle,
        GENERIC_WRITE | SYNCHRONIZE,
        &attributes,
        &io_status,
        &reserve_bytes,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ,
        FILE_OVERWRITE_IF,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
}

static void write_line_locked(const char *bytes, size_t length_bytes)
{
    if (log_file == 0u || bytes == NULL || length_bytes == 0u)
        return;
    if (length_bytes > UINT32_MAX) {
        log_last_status = STATUS_INVALID_PARAMETER;
        return;
    }

    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS write_status = NtWriteFile(
        log_file,
        0u,
        NULL,
        NULL,
        &io_status,
        bytes,
        (uint32_t)length_bytes,
        NULL);
    if (!NT_SUCCESS(write_status) || io_status.information != (uint32_t)length_bytes) {
        log_last_status = NT_SUCCESS(write_status) ? STATUS_UNSUCCESSFUL : write_status;
        const NTSTATUS close_status = NtClose(log_file);
        if (NT_SUCCESS(close_status)) {
            log_file = 0u;
            log_path[0] = '\0';
        } else {
            log_last_status = close_status;
        }
    }
}

static bool ensure_log_lock(void)
{
    if (log_lock_ready)
        return true;
    RtlInitializeCriticalSection(&log_lock);
    log_lock_ready = true;
    return true;
}

NTSTATUS xsdk_log_open(void)
{
    if (!ensure_log_lock())
        return STATUS_UNSUCCESSFUL;

    RtlEnterCriticalSection(&log_lock);
    if (log_file != 0u) {
        RtlLeaveCriticalSection(&log_lock);
        return STATUS_SUCCESS;
    }

    HANDLE handle = 0u;
    NTSTATUS status = open_log_file(&handle, "game:\\StrongholdXbox360.log");
    if (!NT_SUCCESS(status)) {
        status = open_log_file(&handle, "cache:\\StrongholdXbox360.log");
    }
    if (NT_SUCCESS(status)) {
        log_file = handle;
        const int length = snprintf(
            log_path, sizeof(log_path), "%s",
            handle != 0u ? "game:\\StrongholdXbox360.log" : "");
        if (length <= 0 || (size_t)length >= sizeof(log_path)) {
            log_path[0] = '\0';
            const NTSTATUS close_status = NtClose(log_file);
            if (NT_SUCCESS(close_status))
                log_file = 0u;
            else
                log_last_status = close_status;
            status = STATUS_UNSUCCESSFUL;
        }
        if (status == STATUS_SUCCESS)
            log_last_status = STATUS_SUCCESS;
    } else {
        log_file = 0u;
        log_path[0] = '\0';
        log_last_status = status;
    }

    RtlLeaveCriticalSection(&log_lock);
    return status;
}

const char *xsdk_log_path(void)
{
    return log_file != 0u ? log_path : NULL;
}

void xsdk_log_write(const char *format, ...)
{
    if (format == NULL)
        return;
    if (!log_lock_ready || log_file == 0u) {
        (void)xsdk_log_open();
        if (!log_lock_ready || log_file == 0u)
            return;
    }

    RtlEnterCriticalSection(&log_lock);
    va_list args;
    va_start(args, format);
    int length = vsnprintf(log_line, sizeof(log_line) - 1u, format, args);
    va_end(args);
    if (length >= 0) {
        if ((size_t)length > sizeof(log_line) - 2u)
            length = (int)sizeof(log_line) - 2;
        log_line[length] = '\n';
        log_line[length + 1] = '\0';
        write_line_locked(log_line, (size_t)length + 1u);
    } else {
        log_last_status = STATUS_UNSUCCESSFUL;
    }
    RtlLeaveCriticalSection(&log_lock);
}

void xsdk_log_write_bytes(const char *bytes, size_t length_bytes)
{
    if (bytes == NULL || length_bytes == 0u)
        return;
    if (!log_lock_ready || log_file == 0u) {
        (void)xsdk_log_open();
        if (!log_lock_ready || log_file == 0u)
            return;
    }

    RtlEnterCriticalSection(&log_lock);
    while (length_bytes != 0u && log_file != 0u) {
        size_t chunk = length_bytes < sizeof(log_line) ? length_bytes : sizeof(log_line);
        memcpy(log_line, bytes, chunk);
        write_line_locked(log_line, chunk);
        bytes += chunk;
        length_bytes -= chunk;
    }
    RtlLeaveCriticalSection(&log_lock);
}

bool xsdk_log_set_dbgprint(bool on)
{
    (void)on;
    return false;
}

void xsdk_log_close(void)
{
    if (!log_lock_ready)
        return;
    RtlEnterCriticalSection(&log_lock);
    if (log_file != 0u) {
        const NTSTATUS close_status = NtClose(log_file);
        if (NT_SUCCESS(close_status)) {
            log_file = 0u;
            log_path[0] = '\0';
            log_last_status = STATUS_SUCCESS;
        } else {
            log_last_status = close_status;
        }
    }
    RtlLeaveCriticalSection(&log_lock);
}
'''


def patch_source(source: str) -> str:
    if "STRONGHOLD_NT_ONLY_LOGGER_V1" in source:
        return source

    # Refuse unpinned or structurally unexpected logger variants. The full XSDK
    # revision check is performed by main() before this transformation runs.
    required_source_markers = (
        '#include <sys/socket.h>',
        'static bool log_dbgprint;',
        'static int net_fd = -1;',
        'static void write_line(const char *line, size_t length_bytes)',
        'static void open_net_log(char *note, size_t note_bytes)',
        'NTSTATUS xsdk_log_open(void)',
        'void xsdk_log_write_bytes(const char *bytes, size_t length_bytes)',
        'bool xsdk_log_set_dbgprint(bool on)',
        'void xsdk_log_close(void)',
    )
    missing = [marker for marker in required_source_markers if marker not in source]
    if missing:
        raise ValueError("pinned XSDK logger source markers missing: " + ", ".join(missing))

    patched = NT_ONLY_LOGGER_SOURCE
    match = FORBIDDEN_CALL.search(patched)
    if match:
        raise ValueError(f"replacement logger contains forbidden call: {match.group(0)}")
    path = FORBIDDEN_PATH.search(patched)
    if path:
        raise ValueError(f"replacement logger contains forbidden path: {path.group(0)}")
    required_runtime = (
        'NTSTATUS xsdk_log_open(void)',
        'const char *xsdk_log_path(void)',
        'void xsdk_log_write(const char *format, ...)',
        'void xsdk_log_write_bytes(const char *bytes, size_t length_bytes)',
        'bool xsdk_log_set_dbgprint(bool on)',
        'void xsdk_log_close(void)',
        'NtCreateFile(',
        'NtWriteFile(',
        'NtClose(',
    )
    absent = [marker for marker in required_runtime if marker not in patched]
    if absent:
        raise ValueError("replacement logger is missing required XSDK API or NT operation: " + ", ".join(absent))
    if '#include <stdio.h>' not in patched:
        raise ValueError("stdio declarations for snprintf/vsnprintf must remain")
    return patched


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
