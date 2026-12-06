#!/usr/bin/env python3
from pathlib import Path

header = Path("xbox360/platform_file.h").read_text(encoding="utf-8")
source = Path("xbox360/platform_file.c").read_text(encoding="utf-8")
assert "stronghold_platform_stream_open(" in header
assert "stronghold_platform_stream_read_at(" in header
assert "stronghold_platform_stream_read(" in header
assert "stronghold_platform_stream_close(" in header
assert "const uint64_t byte_offset = offset;" in source
fake_kernel = Path("xbox360/tests/fakes/xsdk/kernel.h").read_text(encoding="utf-8")
assert "const uint64_t *byte_offset" in fake_kernel
assert "LARGE_INTEGER" not in source
assert "typedef union" in fake_kernel
assert "int64_t QuadPart" in fake_kernel
assert "LARGE_INTEGER *interval" in fake_kernel
assert "destination, (uint32_t)request, &byte_offset" in source
assert "stream->position += (uint64_t)received;" in source
assert "NT_SUCCESS(NtClose(handle))" in source
assert "const NTSTATUS close_status = NtClose(file);" in source
assert "const NTSTATUS close_status = NtClose(directory);" in source
assert "return NT_SUCCESS(status);" in source
assert "bool stronghold_platform_stream_close(" in header

# Error-path cleanup may intentionally ignore NtClose when preserving an
# earlier failure. The stream close operation itself must report its result.
stream_close_start = source.index("bool stronghold_platform_stream_close(")
stream_close_end = source.index("/* FILE_DIRECTORY_INFORMATION", stream_close_start)
stream_close = source[stream_close_start:stream_close_end]
assert "const NTSTATUS status = NtClose((HANDLE)stream->handle);" in stream_close
assert "return NT_SUCCESS(status);" in stream_close

print("PASS: streaming reader uses bounded NtReadFile with explicit offsets")

assert "STRONGHOLD_PLATFORM_WHOLE_READ_LIMIT_BYTES = 8 * 1024 * 1024" in source
assert "max_bytes > STRONGHOLD_PLATFORM_WHOLE_READ_LIMIT_BYTES" in source
assert "STRONGHOLD_PLATFORM_STREAM_READ_MAX_BYTES = 8 * 1024 * 1024" in source
assert "request > STRONGHOLD_PLATFORM_STREAM_READ_MAX_BYTES" in source
assert "request = STRONGHOLD_PLATFORM_STREAM_READ_MAX_BYTES" in source

# A zero-byte NtReadFile result before EOF must not be accepted as success.
assert "return *bytes_read != 0u;" in source
assert "if (bytes_read != NULL)" in source
assert source.index("if (bytes_read != NULL)") < source.index(
    "if (stream == NULL)", source.index("bool stronghold_platform_stream_read(")
)
assert "offset + (uint64_t)request == stream->size" not in source
