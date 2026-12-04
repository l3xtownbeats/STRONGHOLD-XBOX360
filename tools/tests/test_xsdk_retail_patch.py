#!/usr/bin/env python3
"""Regression tests for the pinned XSDK Nt*-only logger patch."""
from __future__ import annotations

import importlib.util
import re
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path("tools/release/patch_xsdk_retail.py").resolve()
spec = importlib.util.spec_from_file_location("patch_xsdk_retail", SCRIPT)
assert spec is not None and spec.loader is not None
module = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = module
spec.loader.exec_module(module)

FIXTURE = r"""#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include <arpa/inet.h>
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

enum {
    LOG_LINE_BYTES = 512,
    LOG_NAME_BYTES = 64,
    LOG_PATH_BYTES = 128,
    NET_SEQUENCE_BYTES = 4,
    NET_NOTE_BYTES = 96,
    LOG_RESERVE_BYTES = 1024 * 1024,
};

typedef struct {
    HANDLE root_directory;
    const char *folder;
} LogFolder;

static const LogFolder log_folders[] = {
    { OB_DOS_DEVICES, "game:\\" },
    { 0, "\\Device\\Harddisk0\\Partition1\\" },
    { 0, "\\Device\\Mass0\\" },
    { OB_DOS_DEVICES, "cache:\\" },
};

static RTL_CRITICAL_SECTION log_lock;
static HANDLE log_file;
static char log_line[LOG_LINE_BYTES];
static char log_path[LOG_PATH_BYTES];
// Each line to DbgPrint as well; off unless dbgprint.txt or xsdk_log_set_dbgprint turns it on.
static bool log_dbgprint;
// The network log, on where net_log.txt beside the .xex names the PC as "<address> <port>": each line also goes there
static int net_fd = -1;
static struct sockaddr_in net_to;
static uint32_t net_sequence;
static uint32_t net_failures;
static char net_datagram[NET_SEQUENCE_BYTES + LOG_LINE_BYTES];

// The running .xex's name, from the path the loader leaves in ExLoadedImageName.
static void log_name(char *name, size_t name_bytes)
{
    (void)snprintf(name, name_bytes, "StrongholdXbox360.log");
}

static NTSTATUS create_file(HANDLE *handle, HANDLE root_directory, const char *path)
{
    const ANSI_STRING name = {
        .length = (uint16_t)strlen(path),
        .maximum_length = (uint16_t)(strlen(path) + 1u),
        .pointer = path
    };
    const OBJECT_ATTRIBUTES attributes = {
        .root_directory = root_directory,
        .name = &name,
        .attributes = 0u
    };
    IO_STATUS_BLOCK io_status = { 0 };
    return NtCreateFile(
        handle, GENERIC_WRITE | SYNCHRONIZE, &attributes, &io_status, NULL,
        FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OVERWRITE_IF,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
}

static void write_line(const char *line, size_t length_bytes)
{
    if (log_dbgprint)
        (void)DbgPrint("%s", line);
    if (net_fd >= 0) {
        const uint32_t sequence = htonl(net_sequence++);
        memcpy(net_datagram, &sequence, NET_SEQUENCE_BYTES);
        memcpy(net_datagram + NET_SEQUENCE_BYTES, line, length_bytes);
        if (sendto(net_fd, net_datagram, NET_SEQUENCE_BYTES + length_bytes, 0, 0, 0) < 0)
            net_failures++;
    }
    if (!log_file)
        return;
    IO_STATUS_BLOCK io_status;
    (void)NtWriteFile(log_file, 0, NULL, NULL, &io_status, line, (uint32_t)length_bytes, NULL);
}

// Opens the network log where net_log.txt names the PC; note says what it found, for the log once the file is open.
static void open_net_log(char *note, size_t note_bytes) {}

NTSTATUS xsdk_log_open(void)
{
    RtlInitializeCriticalSection(&log_lock);
    FILE *const dbgprint = fopen("dbgprint.txt", "r");
    if (dbgprint) {
        fclose(dbgprint);
        log_dbgprint = true;
    }
    char net_note[NET_NOTE_BYTES];
    open_net_log(net_note, sizeof net_note);
    char name[LOG_NAME_BYTES];
    log_name(name, sizeof(name));
    HANDLE handle;
    NTSTATUS status = create_file(&handle, log_folders[0].root_directory, log_folders[0].folder);
    if (NT_SUCCESS(status)) {
        log_file = handle;
        xsdk_log_write("%s", net_note);
        if (log_dbgprint)
            xsdk_log_write("log: to DbgPrint too, as dbgprint.txt asks");
        return status;
    }
    xsdk_log_write("%s", net_note);
    return status;
}

bool xsdk_log_set_dbgprint(bool on)
{
    RtlEnterCriticalSection(&log_lock);
    const bool was = log_dbgprint;
    log_dbgprint = on;
    RtlLeaveCriticalSection(&log_lock);
    return was;
}

const char *xsdk_log_path(void) { return log_path; }
void xsdk_log_write(const char *format, ...) { (void)format; (void)log_line; }
void xsdk_log_write_bytes(const char *bytes, size_t length_bytes) { (void)bytes; (void)length_bytes; }
void xsdk_log_close(void)
{
    RtlEnterCriticalSection(&log_lock);
    if (net_failures)
        xsdk_log_write("log: %u of %u lines not sent over the network",
                       (unsigned)net_failures, (unsigned)net_sequence);
    if (log_file)
        (void)NtClose(log_file);
    log_file = 0;
    RtlLeaveCriticalSection(&log_lock);
}
"""

patched = module.patch_source(FIXTURE)
assert "STRONGHOLD_NT_ONLY_LOGGER_V1" in patched
assert "xsdk_log_open(void)" in patched
assert "xsdk_log_path(void)" in patched
assert "xsdk_log_write(const char *format, ...)" in patched
assert "xsdk_log_write_bytes(const char *bytes, size_t length_bytes)" in patched
assert "xsdk_log_set_dbgprint(bool on)" in patched
assert "xsdk_log_close(void)" in patched
assert patched.index("game:") < patched.index("cache:")
assert "cache:" in patched  # Xenia/diagnostic-only last resort; not save or game-data storage
assert "NtCreateFile(" in patched and "NtWriteFile(" in patched and "NtClose(" in patched
assert "static void write_line(const char *line, size_t length_bytes)" in patched
assert module.patch_source(patched) == patched

forbidden = re.compile(
    r"\b(?:fopen|freopen|fclose|fscanf|fread|fwrite|socket|sendto|inet_pton|DbgPrint)\s*\("
)
assert forbidden.search(patched) is None
assert "dbgprint.txt" not in patched and "net_log.txt" not in patched
assert "net_fd" not in patched and "log_dbgprint" not in patched
assert "#include <stdio.h>" in patched
assert "NtWriteFile(" in patched[patched.index("static void write_line"):]

# Compile the transformed source itself against a strict, minimal NT API shim.
with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    (root / "xsdk").mkdir()
    (root / "xsdk" / "log.h").write_text(
        '#pragma once\n#include "kernel.h"\n#include <stdbool.h>\n#include <stddef.h>\n'
        'NTSTATUS xsdk_log_open(void);\nconst char *xsdk_log_path(void);\n'
        'void xsdk_log_write(const char *, ...);\n'
        'void xsdk_log_write_bytes(const char *, size_t);\n'
        'bool xsdk_log_set_dbgprint(bool);\nvoid xsdk_log_close(void);\n',
        encoding="utf-8",
    )
    (root / "xsdk" / "kernel.h").write_text(
        r'''#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef int32_t NTSTATUS;
typedef uint32_t HANDLE;
typedef struct { uint16_t length, maximum_length; const char *pointer; } ANSI_STRING;
typedef struct { HANDLE root_directory; const ANSI_STRING *name; uint32_t attributes; } OBJECT_ATTRIBUTES;
typedef struct { NTSTATUS status; uint32_t information; } IO_STATUS_BLOCK;
typedef struct { uint32_t opaque[7]; } RTL_CRITICAL_SECTION;
#define OB_DOS_DEVICES ((HANDLE)0xFFFFFFFDu)
#define GENERIC_WRITE 0x40000000u
#define SYNCHRONIZE 0x00100000u
#define FILE_ATTRIBUTE_NORMAL 0x80u
#define FILE_SHARE_READ 1u
#define FILE_OVERWRITE_IF 5u
#define FILE_SYNCHRONOUS_IO_NONALERT 0x20u
#define FILE_NON_DIRECTORY_FILE 0x40u
#define STATUS_SUCCESS 0
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001u)
#define STATUS_INVALID_PARAMETER ((NTSTATUS)0xC000000Du)
#define STATUS_NOT_IMPLEMENTED ((NTSTATUS)0xC0000002u)
#define NT_SUCCESS(status) ((NTSTATUS)(status) >= 0)
extern const char *const ExLoadedImageName;
NTSTATUS NtCreateFile(HANDLE *, uint32_t, const OBJECT_ATTRIBUTES *, IO_STATUS_BLOCK *,
                      const uint64_t *, uint32_t, uint32_t, uint32_t, uint32_t);
NTSTATUS NtWriteFile(HANDLE, HANDLE, void *, void *, IO_STATUS_BLOCK *,
                     const void *, uint32_t, const uint64_t *);
NTSTATUS NtClose(HANDLE);
NTSTATUS DbgPrint(const char *, ...);
void RtlInitializeCriticalSection(RTL_CRITICAL_SECTION *);
void RtlEnterCriticalSection(RTL_CRITICAL_SECTION *);
void RtlLeaveCriticalSection(RTL_CRITICAL_SECTION *);
''',
        encoding="utf-8",
    )
    source = root / "logger.c"
    source.write_text(patched, encoding="utf-8")
    built = subprocess.run(
        ["gcc", "-std=c17", "-Wall", "-Wextra", "-Werror",
         "-I", str(root), "-fsyntax-only", str(source)],
        capture_output=True, text=True,
    )
    assert built.returncode == 0, built.stderr

mutated = patched + '\nvoid unrelated(void) { (void)fopen("unexpected", "r"); }\n'
try:
    module.patch_source(mutated)
except ValueError:
    pass
else:
    raise AssertionError("post-patch POSIX fopen was not rejected")

print("PASS: brace-balanced XSDK logger patch removes POSIX/UDP/DbgPrint and compiles Nt* writer with -Werror")
