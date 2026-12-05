#include "platform_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xsdk/kernel.h"

enum {
    STRONGHOLD_PLATFORM_PATH_BYTES = 512,
    STRONGHOLD_DIRECTORY_BUFFER_BYTES = 4096,
    STRONGHOLD_PLATFORM_WHOLE_READ_LIMIT_BYTES = 8 * 1024 * 1024,
    STRONGHOLD_PLATFORM_STREAM_READ_MAX_BYTES = 8 * 1024 * 1024
};

static bool make_nt_path(const char *source, char destination[STRONGHOLD_PLATFORM_PATH_BYTES])
{
    if (source == NULL)
        return false;

    const size_t length = strlen(source);
    if (length == 0u || length >= STRONGHOLD_PLATFORM_PATH_BYTES)
        return false;

    for (size_t i = 0u; i <= length; ++i) {
        const char ch = source[i];
        destination[i] = ch == '/' ? '\\' : ch;
    }
    return true;
}

static NTSTATUS open_nt_path(
    const char *path, uint32_t access, uint32_t options, HANDLE *handle)
{
    char normalized[STRONGHOLD_PLATFORM_PATH_BYTES];
    if (handle == NULL || !make_nt_path(path, normalized))
        return STATUS_INVALID_PARAMETER;

    const size_t length = strlen(normalized);
    const ANSI_STRING name = {
        .length = (uint16_t)length,
        .maximum_length = (uint16_t)(length + 1u),
        .pointer = normalized
    };
    const OBJECT_ATTRIBUTES attributes = {
        .root_directory = OB_DOS_DEVICES,
        .name = &name,
        .attributes = 0u
    };
    IO_STATUS_BLOCK io_status = {0};
    *handle = 0u;

    return NtCreateFile(
        handle, access | SYNCHRONIZE, &attributes, &io_status, NULL,
        FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OPEN,
        options | FILE_SYNCHRONOUS_IO_NONALERT);
}

uint8_t *stronghold_platform_read_file(
    const char *path, size_t max_bytes, size_t *size_out)
{
    if (size_out != NULL)
        *size_out = 0u;
    if (size_out == NULL || max_bytes == 0u ||
        max_bytes > STRONGHOLD_PLATFORM_WHOLE_READ_LIMIT_BYTES)
        return NULL;

    HANDLE file = 0u;
    NTSTATUS status = open_nt_path(
        path, GENERIC_READ, FILE_NON_DIRECTORY_FILE, &file);
    if (!NT_SUCCESS(status))
        return NULL;

    FILE_NETWORK_OPEN_INFORMATION information = {0};
    IO_STATUS_BLOCK io_status = {0};
    status = NtQueryInformationFile(
        file, &io_status, &information, sizeof(information),
        FILE_NETWORK_OPEN_INFORMATION_CLASS);

    uint8_t *bytes = NULL;
    if (NT_SUCCESS(status) && information.end_of_file != 0u &&
        information.end_of_file <= max_bytes &&
        information.end_of_file <= UINT32_MAX) {
        const size_t file_bytes = (size_t)information.end_of_file;
        bytes = (uint8_t *)malloc(file_bytes);
        if (bytes != NULL) {
            memset(&io_status, 0, sizeof(io_status));
            status = NtReadFile(
                file, 0u, NULL, NULL, &io_status, bytes,
                (uint32_t)file_bytes, NULL);
            if (!NT_SUCCESS(status) || io_status.information != file_bytes) {
                free(bytes);
                bytes = NULL;
            } else {
                *size_out = file_bytes;
            }
        }
    }

    const NTSTATUS close_status = NtClose(file);
    if (!NT_SUCCESS(close_status)) {
        free(bytes);
        bytes = NULL;
        *size_out = 0u;
    }
    return bytes;
}

bool stronghold_platform_path_exists(const char *path, bool directory)
{
    HANDLE handle = 0u;
    const NTSTATUS status = open_nt_path(
        path, GENERIC_READ,
        directory ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE, &handle);
    if (!NT_SUCCESS(status))
        return false;
    return NT_SUCCESS(NtClose(handle));
}

bool stronghold_platform_stream_open(
    const char *path, uint64_t max_bytes, StrongholdPlatformStream *stream)
{
    if (stream == NULL || max_bytes == 0u)
        return false;

    *stream = (StrongholdPlatformStream){0};

    HANDLE file = 0u;
    NTSTATUS status = open_nt_path(
        path, GENERIC_READ, FILE_NON_DIRECTORY_FILE, &file);
    if (!NT_SUCCESS(status))
        return false;

    FILE_NETWORK_OPEN_INFORMATION information = {0};
    IO_STATUS_BLOCK io_status = {0};
    status = NtQueryInformationFile(
        file, &io_status, &information, sizeof(information),
        FILE_NETWORK_OPEN_INFORMATION_CLASS);

    if (!NT_SUCCESS(status) || information.end_of_file > max_bytes) {
        const NTSTATUS close_status = NtClose(file);
        if (!NT_SUCCESS(close_status))
            return false;
        return false;
    }

    stream->handle = file;
    stream->size = information.end_of_file;
    stream->position = 0u;
    return true;
}

bool stronghold_platform_stream_read_at(
    StrongholdPlatformStream *stream, uint64_t offset,
    void *destination, size_t capacity, size_t *bytes_read)
{
    if (bytes_read == NULL)
        return false;
    *bytes_read = 0u;

    if (stream == NULL || stream->handle == 0u ||
        (destination == NULL && capacity != 0u) ||
        offset > stream->size)
        return false;
    if (capacity == 0u || offset == stream->size)
        return true;

    const uint64_t remaining = stream->size - offset;
    size_t request = capacity;
    if (request > STRONGHOLD_PLATFORM_STREAM_READ_MAX_BYTES)
        request = STRONGHOLD_PLATFORM_STREAM_READ_MAX_BYTES;
    if ((uint64_t)request > remaining)
        request = (size_t)remaining;

    const uint64_t byte_offset = offset;
    IO_STATUS_BLOCK io_status = {0};
    const NTSTATUS status = NtReadFile(
        (HANDLE)stream->handle, 0u, NULL, NULL, &io_status,
        destination, (uint32_t)request, &byte_offset);

    if (!NT_SUCCESS(status) || io_status.information > request)
        return false;

    *bytes_read = (size_t)io_status.information;
    /* A zero-byte read before EOF is an I/O failure, not successful completion. */
    return *bytes_read != 0u;
}

bool stronghold_platform_stream_read(
    StrongholdPlatformStream *stream,
    void *destination, size_t capacity, size_t *bytes_read)
{
    if (bytes_read != NULL)
        *bytes_read = 0u;
    if (stream == NULL)
        return false;

    size_t received = 0u;
    if (!stronghold_platform_stream_read_at(
            stream, stream->position, destination, capacity, &received))
        return false;

    stream->position += (uint64_t)received;
    if (bytes_read != NULL)
        *bytes_read = received;
    return true;
}

bool stronghold_platform_stream_close(StrongholdPlatformStream *stream)
{
    if (stream == NULL)
        return false;
    if (stream->handle == 0u) {
        *stream = (StrongholdPlatformStream){0};
        return true;
    }
    const NTSTATUS status = NtClose((HANDLE)stream->handle);
    *stream = (StrongholdPlatformStream){0};
    return NT_SUCCESS(status);
}

static bool utf16_ascii_name(
    const char *source, size_t source_bytes,
    char *destination, size_t destination_bytes)
{
    if (source == NULL || destination == NULL ||
        (source_bytes & 1u) != 0u ||
        source_bytes == 0u || source_bytes / 2u >= destination_bytes)
        return false;

    const size_t units = source_bytes / 2u;
    for (size_t i = 0u; i < units; ++i) {
        const size_t byte_offset = i * 2u;
        const uint16_t low = (uint8_t)source[byte_offset];
        const uint16_t high = (uint16_t)(uint8_t)source[byte_offset + 1u] << 8;
        const uint16_t ch = (uint16_t)(low | high);
        if (ch < 0x20u || ch > 0x7Eu || ch == '/' || ch == '\\')
            return false;
        destination[i] = (char)ch;
    }
    destination[units] = '\0';
    return true;
}

static bool is_map_name(const char *name)
{
    const size_t length = strlen(name);
    if (length < 4u)
        return false;
    const size_t dot = length - 4u;
    return name[dot] == '.' &&
        (name[dot + 1u] == 'm' || name[dot + 1u] == 'M') &&
        (name[dot + 2u] == 'a' || name[dot + 2u] == 'A') &&
        (name[dot + 3u] == 'p' || name[dot + 3u] == 'P');
}

bool stronghold_platform_visit_maps(
    StrongholdMapPathVisitor visitor, void *context)
{
    if (visitor == NULL)
        return false;

    HANDLE directory = 0u;
    NTSTATUS status = open_nt_path(
        "game:/data/maps", GENERIC_READ, FILE_DIRECTORY_FILE, &directory);
    if (!NT_SUCCESS(status))
        return false;

    static const char pattern_text[] = "*.map";
    const ANSI_STRING pattern = {
        .length = (uint16_t)(sizeof(pattern_text) - 1u),
        .maximum_length = (uint16_t)sizeof(pattern_text),
        .pointer = pattern_text
    };

    union {
        uint64_t alignment;
        uint8_t bytes[STRONGHOLD_DIRECTORY_BUFFER_BYTES];
    } buffer;
    bool found = false;
    bool first_query = true;

    for (;;) {
        IO_STATUS_BLOCK io_status = {0};
        status = NtQueryDirectoryFile(
            directory, 0u, NULL, NULL, &io_status,
            (FILE_DIRECTORY_INFORMATION *)buffer.bytes,
            (uint32_t)sizeof(buffer.bytes),
            first_query ? &pattern : NULL, first_query ? 1u : 0u);
        first_query = false;

        if (!NT_SUCCESS(status) ||
            io_status.information > sizeof(buffer.bytes))
            break;

        uint32_t offset = 0u;
        while (offset < io_status.information) {
            const FILE_DIRECTORY_INFORMATION *entry =
                (const FILE_DIRECTORY_INFORMATION *)(buffer.bytes + offset);
            const size_t name_bytes = entry->file_name_length;
            const size_t fixed_bytes = offsetof(FILE_DIRECTORY_INFORMATION, file_name);

            if (name_bytes > sizeof(buffer.bytes) - offset - fixed_bytes)
                break;

            if ((entry->attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u &&
                name_bytes < 240u) {
                char filename[120];
                if (utf16_ascii_name(entry->file_name, name_bytes,
                                     filename, sizeof(filename)) &&
                    is_map_name(filename)) {
                    char path[STRONGHOLD_PLATFORM_PATH_BYTES];
                    const int written = snprintf(
                        path, sizeof(path), "game:/data/maps/%s", filename);
                    if (written > 0 && (size_t)written < sizeof(path) &&
                        visitor(path, context)) {
                        found = true;
                        break;
                    }
                }
            }

            if (entry->next_entry_offset == 0u)
                break;
            if (entry->next_entry_offset > io_status.information - offset)
                break;
            offset += entry->next_entry_offset;
        }

        if (found || io_status.information == 0u)
            break;
    }

    const NTSTATUS close_status = NtClose(directory);
    return found && NT_SUCCESS(close_status);
}


static bool is_gm1_name(const char *name)
{
    const size_t length = strlen(name);
    if (length < 5u)
        return false;
    const size_t dot = length - 4u;
    return name[dot] == '.' &&
        (name[dot + 1u] == 'g' || name[dot + 1u] == 'G') &&
        (name[dot + 2u] == 'm' || name[dot + 2u] == 'M') &&
        (name[dot + 3u] == '1');
}

bool stronghold_platform_visit_gm1(
    StrongholdAssetPathVisitor visitor, void *context)
{
    if (visitor == NULL)
        return false;

    HANDLE directory = 0u;
    NTSTATUS status = open_nt_path(
        "game:/data/gm", GENERIC_READ, FILE_DIRECTORY_FILE, &directory);
    if (!NT_SUCCESS(status))
        return false;

    static const char pattern_text[] = "*.gm1";
    const ANSI_STRING pattern = {
        .length = (uint16_t)(sizeof(pattern_text) - 1u),
        .maximum_length = (uint16_t)sizeof(pattern_text),
        .pointer = pattern_text
    };

    union {
        uint64_t alignment;
        uint8_t bytes[STRONGHOLD_DIRECTORY_BUFFER_BYTES];
    } buffer;
    bool found = false;
    bool first_query = true;

    for (;;) {
        IO_STATUS_BLOCK io_status = {0};
        status = NtQueryDirectoryFile(
            directory, 0u, NULL, NULL, &io_status,
            (FILE_DIRECTORY_INFORMATION *)buffer.bytes,
            (uint32_t)sizeof(buffer.bytes),
            first_query ? &pattern : NULL, first_query ? 1u : 0u);
        first_query = false;

        if (!NT_SUCCESS(status) ||
            io_status.information > sizeof(buffer.bytes))
            break;

        uint32_t offset = 0u;
        while (offset < io_status.information) {
            const FILE_DIRECTORY_INFORMATION *entry =
                (const FILE_DIRECTORY_INFORMATION *)(buffer.bytes + offset);
            const size_t name_bytes = entry->file_name_length;
            const size_t fixed_bytes = offsetof(FILE_DIRECTORY_INFORMATION, file_name);

            if (name_bytes > sizeof(buffer.bytes) - offset - fixed_bytes)
                break;

            if ((entry->attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u &&
                name_bytes < 240u) {
                char filename[120];
                if (utf16_ascii_name(entry->file_name, name_bytes,
                                     filename, sizeof(filename)) &&
                    is_gm1_name(filename)) {
                    char path[STRONGHOLD_PLATFORM_PATH_BYTES];
                    const int written = snprintf(
                        path, sizeof(path), "game:/data/gm/%s", filename);
                    if (written > 0 && (size_t)written < sizeof(path) &&
                        visitor(path, context)) {
                        found = true;
                        break;
                    }
                }
            }

            if (entry->next_entry_offset == 0u)
                break;
            if (entry->next_entry_offset > io_status.information - offset)
                break;
            offset += entry->next_entry_offset;
        }

        if (found || io_status.information == 0u)
            break;
    }

    const NTSTATUS close_status = NtClose(directory);
    return found && NT_SUCCESS(close_status);
}
