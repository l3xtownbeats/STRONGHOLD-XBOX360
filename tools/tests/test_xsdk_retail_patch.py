#!/usr/bin/env python3
"""Regression tests for the pinned XSDK Nt*-only logger patch."""
from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

SCRIPT = Path("tools/release/patch_xsdk_retail.py").resolve()
spec = importlib.util.spec_from_file_location("patch_xsdk_retail", SCRIPT)
assert spec is not None and spec.loader is not None
module = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = module
spec.loader.exec_module(module)

FIXTURE = """#include <arpa/inet.h>
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
enum {
\tLOG_LINE_BYTES = 512,
\tNET_SEQUENCE_BYTES = 4,
\tNET_NOTE_BYTES = 96,
\tLOG_RESERVE_BYTES = 1024 * 1024,
};
static HANDLE log_file;
// Each line to DbgPrint as well; off unless dbgprint.txt or xsdk_log_set_dbgprint turns it on.
static bool log_dbgprint;
// The network log, on where net_log.txt beside the .xex names the PC as "<address> <port>": each line also goes there
static int net_fd = -1;
static uint32_t net_sequence;
static uint32_t net_failures;
static char net_datagram[NET_SEQUENCE_BYTES + LOG_LINE_BYTES];
// The running .xex's name,
static NTSTATUS create_file(HANDLE *handle) { return NtCreateFile(handle); }
static void write_line(const char *line, size_t length_bytes)
{
\tif (log_dbgprint)
\t\t(void)DbgPrint("%s", line);
\tif (net_fd >= 0) {
\t\tconst uint32_t sequence = htonl(net_sequence++);
\t\tif (sendto(net_fd, line, length_bytes, 0, 0, 0) < 0)
\t\t\tnet_failures++;
\t}
\tif (!log_file)
\t\treturn;
\tIO_STATUS_BLOCK io_status;
\t(void)NtWriteFile(log_file, 0, NULL, NULL, &io_status, line, (uint32_t)length_bytes, NULL);
}

// Opens the network log where net_log.txt names the PC; note says what it found, for the log once the file is open.
static void open_net_log(char *note, size_t note_bytes) {}
NTSTATUS xsdk_log_open(void)
{
\t// Both before the file, so they get every line, the file's failures among them.
\tFILE *const dbgprint = fopen("dbgprint.txt", "r");
\tif (dbgprint) {
\t\tfclose(dbgprint);
\t\tlog_dbgprint = true;
\t}
\tchar net_note[NET_NOTE_BYTES];
\topen_net_log(net_note, sizeof net_note);
\tchar name[64];
\tHANDLE handle;
\tNTSTATUS status = create_file(&handle);
\tif (NT_SUCCESS(status)) {
\t\tlog_file = handle;
\t\txsdk_log_write("%s", net_note);
\t\tif (log_dbgprint)
\t\t\txsdk_log_write("log: to DbgPrint too, as dbgprint.txt asks");
\t\treturn status;
\t}
\txsdk_log_write("%s", net_note);
\treturn status;
}
bool xsdk_log_set_dbgprint(bool on)
{
\tRtlEnterCriticalSection(&log_lock);
\tconst bool was = log_dbgprint;
\tlog_dbgprint = on;
\tRtlLeaveCriticalSection(&log_lock);
\treturn was;
}

const char *xsdk_log_path(void) { return log_path; }
void xsdk_log_write(const char *format, ...) {}
void xsdk_log_write_bytes(const char *bytes, size_t length_bytes) {}
void xsdk_log_close(void)
{
\tRtlEnterCriticalSection(&log_lock);
\t// The socket stays open for what's logged after; the title's end closes it.
\tif (net_failures)
\t\txsdk_log_write("log: %u of %u lines not sent over the network", (unsigned)net_failures, (unsigned)net_sequence);
\tif (log_file)
\t\t(void)NtClose(log_file);
\tlog_file = 0;
\tRtlLeaveCriticalSection(&log_lock);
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
assert "game:\\StrongholdXbox360.log" in patched
assert "cache:\\StrongholdXbox360.log" in patched
assert "NtCreateFile(" in patched and "NtWriteFile(" in patched and "NtClose(" in patched
assert module.patch_source(patched) == patched

forbidden = re.compile(
    r"\b(?:fopen|freopen|fclose|fscanf|fread|fwrite|socket|sendto|inet_pton|DbgPrint)\s*\("
)
assert forbidden.search(patched) is None
assert "dbgprint.txt" not in patched and "net_log.txt" not in patched
assert "net_fd" not in patched and "log_dbgprint" not in patched
assert "NtCreateFile(" in patched and "NtWriteFile(" in patched and "NtClose(" in patched
assert "#include <stdio.h>" in patched
assert "static void write_line_locked" in patched
assert "NtWriteFile(" in patched[patched.index("static void write_line_locked"):]
assert module.patch_source(patched) == patched

# The pinned XSDK puts the next function's opening brace on a separate line.
# The DbgPrint setter replacement must not depend on the following prototype's layout.
split_brace_fixture = FIXTURE.replace(
    "const char *xsdk_log_path(void) {",
    "const char *xsdk_log_path(void)\n{",
)
split_brace_patched = module.patch_source(split_brace_fixture)
assert "net_log.txt" not in split_brace_patched
assert "bool xsdk_log_set_dbgprint(bool on)\n{\n    (void)on;" in split_brace_patched
assert module.patch_source(split_brace_patched) == split_brace_patched


mutated = patched + '\nvoid unrelated(void) { (void)fopen("unexpected", "r"); }\n'
try:
    module.patch_source(mutated)
except ValueError:
    pass
else:
    raise AssertionError("post-patch POSIX fopen was not rejected")

print("PASS: XSDK logger patch removes POSIX, UDP and DbgPrint; Nt* writer remains and patch is idempotent")
