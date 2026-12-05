#include "platform_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xsdk/kernel.h"
#include "win32_hle.h"

enum {
    STRONGHOLD_PLATFORM_PATH_BYTES = 512,
    STRONGHOLD_DIRECTORY_BUFFER_BYTES = 4096,
    STRONGHOLD_PLATFORM_WHOLE_READ_LIMIT_BYTES = 8 * 1024 * 1024,
    STRONGHOLD_PLATFORM_STREAM_READ_MAX_BYTES = 8 * 1024 * 1024
};

enum {
    STRONGHOLD_PLATFORM_FIND_HANDLE_BASE = 0xF2000000u,
    STRONGHOLD_PLATFORM_FIND_NAME_BYTES = 260u,
    STRONGHOLD_STATUS_NO_MORE_FILES = 0x80000006u
};

typedef struct {
    bool active;
    uint32_t backend_handle;
    HANDLE directory;
    bool first_query;
    size_t returned_bytes;
    size_t offset;
    char pattern_text[STRONGHOLD_PLATFORM_FIND_NAME_BYTES];
    ANSI_STRING pattern;
    union {
        uint64_t alignment;
        uint8_t bytes[STRONGHOLD_DIRECTORY_BUFFER_BYTES];
    } buffer;
} StrongholdPlatformFindState;

static StrongholdPlatformFindState platform_find_states[
    STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES];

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
        return (NTSTATUS)UINT32_C(0xC000000D);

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

enum {
    WIN32_FILE_FLAG_WRITE_THROUGH = 0x80000000u,
    WIN32_FILE_FLAG_OVERLAPPED = 0x40000000u,
    WIN32_FILE_FLAG_NO_BUFFERING = 0x20000000u,
    WIN32_FILE_FLAG_DELETE_ON_CLOSE = 0x04000000u,
    WIN32_FILE_FLAG_BACKUP_SEMANTICS = 0x02000000u,
    NT_FILE_WRITE_THROUGH = 0x00000002u,
    NT_FILE_NO_INTERMEDIATE_BUFFERING = 0x00000008u,
    NT_FILE_DELETE_ON_CLOSE = 0x00001000u
};

static uint32_t ntstatus_to_win32_error(NTSTATUS status)
{
    switch ((uint32_t)status) {
    case 0xC000000Du: return 87u;  /* STATUS_INVALID_PARAMETER */
    case 0xC0000008u: return 6u;   /* STATUS_INVALID_HANDLE */
    case 0xC0000011u: return 38u;  /* STATUS_END_OF_FILE */
    case 0xC0000022u: return 5u;   /* STATUS_ACCESS_DENIED */
    case 0xC0000033u: return 123u; /* STATUS_OBJECT_NAME_INVALID */
    case 0xC0000034u: return 2u;   /* STATUS_OBJECT_NAME_NOT_FOUND */
    case 0xC0000035u: return 80u;  /* STATUS_OBJECT_NAME_COLLISION */
    case 0xC000003Au: return 3u;   /* STATUS_OBJECT_PATH_NOT_FOUND */
    case 0xC0000043u: return 32u;  /* STATUS_SHARING_VIOLATION */
    case 0xC000007Fu: return 112u; /* STATUS_DISK_FULL */
    case 0xC0000103u: return 267u; /* STATUS_NOT_A_DIRECTORY */
    case 0xC0000106u: return 206u; /* STATUS_NAME_TOO_LONG */
    default: return 31u;           /* ERROR_GEN_FAILURE */
    }
}

static bool make_title_nt_path(
    const char *path,
    char destination[STRONGHOLD_PLATFORM_PATH_BYTES])
{
    if (!make_nt_path(path, destination) || strlen(destination) < 6u)
        return false;
    return (destination[0] == 'g' || destination[0] == 'G') &&
           (destination[1] == 'a' || destination[1] == 'A') &&
           (destination[2] == 'm' || destination[2] == 'M') &&
           (destination[3] == 'e' || destination[3] == 'E') &&
           destination[4] == ':' && destination[5] == '\\';
}

bool stronghold_platform_win32_file_open(
    void *user,
    const char *path,
    uint32_t desired_access,
    uint32_t share_mode,
    uint32_t creation_disposition,
    uint32_t flags_attributes,
    uint32_t *backend_handle,
    uint64_t *file_size,
    uint32_t *last_error)
{
    (void)user;
    if (backend_handle != NULL)
        *backend_handle = 0u;
    if (file_size != NULL)
        *file_size = 0u;
    if (last_error != NULL)
        *last_error = 0u;
    if (backend_handle == NULL || file_size == NULL || last_error == NULL ||
        (share_mode & ~7u) != 0u) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }

    uint32_t nt_disposition = 0u;
    switch (creation_disposition) {
    case 1u: nt_disposition = FILE_CREATE; break;         /* CREATE_NEW */
    case 2u: nt_disposition = FILE_OVERWRITE_IF; break;   /* CREATE_ALWAYS */
    case 3u: nt_disposition = FILE_OPEN; break;           /* OPEN_EXISTING */
    case 4u: nt_disposition = FILE_OPEN_IF; break;        /* OPEN_ALWAYS */
    case 5u: nt_disposition = FILE_OVERWRITE; break;      /* TRUNCATE_EXISTING */
    default:
        *last_error = 87u;
        return false;
    }

    if ((flags_attributes & WIN32_FILE_FLAG_OVERLAPPED) != 0u) {
        *last_error = 50u; /* ERROR_NOT_SUPPORTED */
        return false;
    }

    char normalized[STRONGHOLD_PLATFORM_PATH_BYTES];
    if (!make_title_nt_path(path, normalized)) {
        *last_error = 123u; /* ERROR_INVALID_NAME */
        return false;
    }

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
    uint32_t options = FILE_SYNCHRONOUS_IO_NONALERT;
    options |= (flags_attributes & WIN32_FILE_FLAG_BACKUP_SEMANTICS) != 0u
        ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE;
    if ((flags_attributes & WIN32_FILE_FLAG_WRITE_THROUGH) != 0u)
        options |= NT_FILE_WRITE_THROUGH;
    if ((flags_attributes & WIN32_FILE_FLAG_NO_BUFFERING) != 0u)
        options |= NT_FILE_NO_INTERMEDIATE_BUFFERING;
    if ((flags_attributes & WIN32_FILE_FLAG_DELETE_ON_CLOSE) != 0u)
        options |= NT_FILE_DELETE_ON_CLOSE;

    uint32_t file_attributes = flags_attributes & 0x0000FFFFu;
    if (file_attributes == 0u)
        file_attributes = FILE_ATTRIBUTE_NORMAL;

    HANDLE handle = 0u;
    IO_STATUS_BLOCK io_status = {0};
    NTSTATUS status = NtCreateFile(
        &handle, desired_access | SYNCHRONIZE, &attributes,
        &io_status, NULL, file_attributes, share_mode,
        nt_disposition, options);
    if (!NT_SUCCESS(status) || handle == 0u) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }

    FILE_NETWORK_OPEN_INFORMATION information = {0};
    memset(&io_status, 0, sizeof(io_status));
    status = NtQueryInformationFile(
        handle, &io_status, &information, sizeof(information),
        FILE_NETWORK_OPEN_INFORMATION_CLASS);
    if (!NT_SUCCESS(status) || information.end_of_file.QuadPart < 0) {
        (void)NtClose(handle);
        *last_error = ntstatus_to_win32_error(
            NT_SUCCESS(status) ? (NTSTATUS)0xC000000Du : status);
        return false;
    }

    *backend_handle = handle;
    *file_size = (uint64_t)information.end_of_file.QuadPart;
    return true;
}

bool stronghold_platform_win32_file_read(
    void *user, uint32_t backend_handle, uint64_t offset,
    void *destination, size_t requested, size_t *bytes_read,
    uint32_t *last_error)
{
    (void)user;
    if (bytes_read != NULL)
        *bytes_read = 0u;
    if (last_error != NULL)
        *last_error = 0u;
    if (bytes_read == NULL || last_error == NULL || backend_handle == 0u ||
        (destination == NULL && requested != 0u) || (uint64_t)requested > UINT32_MAX ||
        offset > INT64_MAX) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    uint8_t zero_length_buffer = 0u;
    void *const read_target =
        requested == 0u ? (void *)&zero_length_buffer : destination;
    const LARGE_INTEGER byte_offset = { .QuadPart = (int64_t)offset };
    IO_STATUS_BLOCK io_status = {0};
    const NTSTATUS status = NtReadFile(
        backend_handle, 0u, NULL, NULL, &io_status,
        read_target, (uint32_t)requested, &byte_offset);
    if ((uint32_t)status == 0xC0000011u) { /* EOF is a successful zero-byte read. */
        *bytes_read = 0u;
        *last_error = 0u;
        return true;
    }
    if (!NT_SUCCESS(status) || io_status.information > requested) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }
    *bytes_read = (size_t)io_status.information;
    *last_error = 0u;
    return true;
}

bool stronghold_platform_win32_file_write(
    void *user, uint32_t backend_handle, uint64_t offset,
    const void *source, size_t requested, size_t *bytes_written,
    uint32_t *last_error)
{
    (void)user;
    if (bytes_written != NULL)
        *bytes_written = 0u;
    if (last_error != NULL)
        *last_error = 0u;
    if (bytes_written == NULL || last_error == NULL || backend_handle == 0u ||
        (source == NULL && requested != 0u) || (uint64_t)requested > UINT32_MAX ||
        offset > INT64_MAX) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    const uint8_t zero_length_buffer = 0u;
    const void *const write_source =
        requested == 0u ? (const void *)&zero_length_buffer : source;
    const LARGE_INTEGER byte_offset = { .QuadPart = (int64_t)offset };
    IO_STATUS_BLOCK io_status = {0};
    const NTSTATUS status = NtWriteFile(
        backend_handle, 0u, NULL, NULL, &io_status,
        write_source, (uint32_t)requested, &byte_offset);
    if (!NT_SUCCESS(status) || io_status.information > requested) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }
    *bytes_written = (size_t)io_status.information;
    *last_error = 0u;
    return true;
}

bool stronghold_platform_win32_file_set_size(
    void *user, uint32_t backend_handle, uint64_t new_size,
    uint32_t *last_error)
{
    (void)user;
    if (last_error == NULL || backend_handle == 0u ||
        new_size > INT64_MAX) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    const FILE_END_OF_FILE_INFORMATION information = {
        .end_of_file = { .QuadPart = (int64_t)new_size }
    };
    IO_STATUS_BLOCK io_status = {0};
    const NTSTATUS status = NtSetInformationFile(
        backend_handle, &io_status, &information, sizeof(information),
        FILE_END_OF_FILE_INFORMATION_CLASS);
    if (!NT_SUCCESS(status)) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }
    *last_error = 0u;
    return true;
}

bool stronghold_platform_win32_file_flush(
    void *user, uint32_t backend_handle, uint32_t *last_error)
{
    (void)user;
    if (last_error == NULL || backend_handle == 0u) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    IO_STATUS_BLOCK io_status = {0};
    const NTSTATUS status = NtFlushBuffersFile(backend_handle, &io_status);
    if (!NT_SUCCESS(status)) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }
    *last_error = 0u;
    return true;
}

bool stronghold_platform_win32_file_close(
    void *user, uint32_t backend_handle, uint32_t *last_error)
{
    (void)user;
    if (last_error == NULL || backend_handle == 0u) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    const NTSTATUS status = NtClose(backend_handle);
    if (!NT_SUCCESS(status)) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }
    *last_error = 0u;
    return true;
}

static bool platform_path_exists_for_hle(
    void *user, const char *path, bool directory)
{
    (void)user;
    return stronghold_platform_path_exists(path, directory);
}

bool stronghold_platform_delay_ms(void *user, uint32_t milliseconds)
{
    (void)user;
    const int64_t interval =
        -(int64_t)milliseconds * INT64_C(10000);
    return NT_SUCCESS(KeDelayExecutionThread(0u, 0u, &interval));
}

enum {
    STRONGHOLD_PLATFORM_FIND_SLOTS = 16,
    STRONGHOLD_PLATFORM_FIND_HANDLE_BASE = 0xE4000000u,
    STRONGHOLD_PLATFORM_FIND_NAME_BYTES = 260,
    STATUS_NO_MORE_FILES_VALUE = 0x80000006u
};

typedef struct {
    uint32_t guest_backend_handle;
    HANDLE directory_handle;
    char pattern[STRONGHOLD_PLATFORM_FIND_NAME_BYTES];
    union {
        uint64_t alignment;
        uint8_t bytes[STRONGHOLD_DIRECTORY_BUFFER_BYTES];
    } buffer;
    size_t information;
    size_t offset;
    bool first_query;
    bool active;
} StrongholdPlatformFindState;

static StrongholdPlatformFindState platform_find_states[
    STRONGHOLD_PLATFORM_FIND_SLOTS];

static StrongholdPlatformFindState *platform_find_state(uint32_t backend_handle)
{
    if (backend_handle < STRONGHOLD_PLATFORM_FIND_HANDLE_BASE)
        return NULL;
    const uint32_t delta = backend_handle -
        STRONGHOLD_PLATFORM_FIND_HANDLE_BASE;
    if ((delta & 3u) != 0u)
        return NULL;
    const uint32_t index = delta / 4u;
    if (index >= STRONGHOLD_PLATFORM_FIND_SLOTS)
        return NULL;
    StrongholdPlatformFindState *const state = &platform_find_states[index];
    return state->active && state->guest_backend_handle == backend_handle
        ? state : NULL;
}

static uint8_t platform_cp1251_upper(uint8_t value)
{
    if (value >= (uint8_t)'a' && value <= (uint8_t)'z')
        return (uint8_t)(value - 0x20u);
    if (value >= 0xE0u)
        return (uint8_t)(value - 0x20u);
    if (value == 0xB8u)
        return 0xA8u;
    return value;
}

static bool platform_utf16_to_cp1251(
    const uint8_t *source, size_t source_bytes,
    char destination[STRONGHOLD_PLATFORM_FIND_NAME_BYTES])
{
    if (source == NULL || destination == NULL ||
        (source_bytes & 1u) != 0u ||
        source_bytes == 0u ||
        source_bytes / 2u >= STRONGHOLD_PLATFORM_FIND_NAME_BYTES)
        return false;
    const size_t units = source_bytes / 2u;
    for (size_t i = 0u; i < units; ++i) {
        const uint16_t code_unit = (uint16_t)(
            (uint16_t)source[i * 2u] |
            ((uint16_t)source[i * 2u + 1u] << 8));
        if (code_unit >= 0x20u && code_unit <= 0x7Eu) {
            destination[i] = (char)code_unit;
        } else if (code_unit >= 0x0410u && code_unit <= 0x044Fu) {
            destination[i] = (char)(
                code_unit <= 0x042Fu
                    ? 0xC0u + (uint8_t)(code_unit - 0x0410u)
                    : 0xE0u + (uint8_t)(code_unit - 0x0430u));
        } else if (code_unit == 0x0401u) {
            destination[i] = (char)0xA8u;
        } else if (code_unit == 0x0451u) {
            destination[i] = (char)0xB8u;
        } else {
            return false;
        }
    }
    destination[units] = '\0';
    return true;
}

static bool platform_wildcard_match(const char *pattern, const char *name)
{
    if (pattern == NULL || name == NULL)
        return false;
    const char *star = NULL;
    const char *retry = NULL;
    while (*name != '\0') {
        if (*pattern == '?' ||
            platform_cp1251_upper((uint8_t)*pattern) ==
                platform_cp1251_upper((uint8_t)*name)) {
            ++pattern;
            ++name;
        } else if (*pattern == '*') {
            star = pattern++;
            retry = name;
        } else if (star != NULL) {
            pattern = star + 1;
            name = ++retry;
        } else {
            return false;
        }
    }
    while (*pattern == '*')
        ++pattern;
    return *pattern == '\0';
}

static bool title_directory_path_is_safe(const char *path);

static bool platform_split_find_pattern(
    const char *source,
    char directory[STRONGHOLD_PLATFORM_PATH_BYTES],
    char pattern[STRONGHOLD_PLATFORM_FIND_NAME_BYTES])
{
    if (source == NULL || directory == NULL || pattern == NULL)
        return false;
    char normalized[STRONGHOLD_PLATFORM_PATH_BYTES];
    if (!make_title_nt_path(source, normalized))
        return false;
    char *const slash = strrchr(normalized, '\\');
    if (slash == NULL || slash[1] == '\0')
        return false;
    const size_t directory_length = (size_t)(slash - normalized);
    const size_t pattern_length = strlen(slash + 1);
    if (directory_length < 6u ||
        directory_length >= STRONGHOLD_PLATFORM_PATH_BYTES ||
        pattern_length == 0u ||
        pattern_length >= STRONGHOLD_PLATFORM_FIND_NAME_BYTES)
        return false;
    for (size_t i = 0u; i < pattern_length; ++i) {
        const unsigned char value = (unsigned char)slash[1u + i];
        if (value < 0x20u || value == ':' || value == '\\' || value == '/')
            return false;
    }
    memcpy(directory, normalized, directory_length);
    directory[directory_length] = '\0';
    if (!title_directory_path_is_safe(directory))
        return false;
    memcpy(pattern, slash + 1, pattern_length + 1u);
    return true;
}

static bool platform_query_find_buffer(
    StrongholdPlatformFindState *state, uint32_t *last_error)
{
    static const char *const unused = NULL;
    (void)unused;
    ANSI_STRING pattern = {
        .length = (uint16_t)strlen(state->pattern),
        .maximum_length = (uint16_t)(strlen(state->pattern) + 1u),
        .pointer = state->pattern
    };
    IO_STATUS_BLOCK io_status = {0};
    const NTSTATUS status = NtQueryDirectoryFile(
        state->directory_handle, 0u, NULL, NULL, &io_status,
        (FILE_DIRECTORY_INFORMATION *)state->buffer.bytes,
        (uint32_t)sizeof(state->buffer.bytes),
        state->first_query ? &pattern : NULL,
        state->first_query ? 1u : 0u);
    state->first_query = false;
    if ((uint32_t)status == STATUS_NO_MORE_FILES_VALUE ||
        (NT_SUCCESS(status) && io_status.information == 0u)) {
        *last_error = 18u; /* ERROR_NO_MORE_FILES */
        state->information = 0u;
        state->offset = 0u;
        return false;
    }
    if (!NT_SUCCESS(status) ||
        io_status.information > sizeof(state->buffer.bytes)) {
        *last_error = ntstatus_to_win32_error(status);
        state->information = 0u;
        state->offset = 0u;
        return false;
    }
    state->information = (size_t)io_status.information;
    state->offset = 0u;
    *last_error = 0u;
    return true;
}

static bool platform_fill_find_data(
    const FILE_DIRECTORY_INFORMATION *entry,
    size_t returned_bytes,
    StrongholdWin32HleFindData *data)
{
    const size_t fixed_bytes = offsetof(FILE_DIRECTORY_INFORMATION, file_name);
    const size_t name_bytes = entry->file_name_length;
    char name[STRONGHOLD_PLATFORM_FIND_NAME_BYTES];
    if (fixed_bytes > returned_bytes ||
        name_bytes > returned_bytes - fixed_bytes ||
        !platform_utf16_to_cp1251(
            (const uint8_t *)entry->file_name, name_bytes, name))
        return false;
    memset(data, 0, sizeof(*data));
    data->file_attributes = entry->attributes;
    data->creation_time = (uint64_t)entry->creation_time.QuadPart;
    data->last_access_time = (uint64_t)entry->last_access_time.QuadPart;
    data->last_write_time = (uint64_t)entry->last_write_time.QuadPart;
    data->file_size = entry->end_of_file.QuadPart > 0
        ? (uint64_t)entry->end_of_file.QuadPart : 0u;
    memcpy(data->file_name, name, strlen(name) + 1u);
    return true;
}

static bool platform_next_find_data(
    StrongholdPlatformFindState *state,
    StrongholdWin32HleFindData *data,
    uint32_t *last_error)
{
    if (state == NULL || data == NULL || last_error == NULL)
        return false;
    for (;;) {
        while (state->offset < state->information) {
            const size_t offset = state->offset;
            const size_t remaining = state->information - offset;
            if (remaining < offsetof(FILE_DIRECTORY_INFORMATION, file_name)) {
                *last_error = 31u;
                return false;
            }
            const FILE_DIRECTORY_INFORMATION *const entry =
                (const FILE_DIRECTORY_INFORMATION *)(state->buffer.bytes + offset);
            const size_t fixed_bytes =
                offsetof(FILE_DIRECTORY_INFORMATION, file_name);
            const size_t name_bytes = entry->file_name_length;
            if (name_bytes > remaining - fixed_bytes) {
                *last_error = 31u;
                return false;
            }
            if (entry->next_entry_offset == 0u) {
                state->offset = state->information;
            } else if (entry->next_entry_offset > remaining) {
                *last_error = 31u;
                return false;
            } else {
                state->offset += entry->next_entry_offset;
            }
            char name[STRONGHOLD_PLATFORM_FIND_NAME_BYTES];
            if (!platform_utf16_to_cp1251(
                    (const uint8_t *)entry->file_name, name_bytes, name)) {
                *last_error = 123u;
                return false;
            }
            if (platform_wildcard_match(state->pattern, name)) {
                if (!platform_fill_find_data(
                        entry, fixed_bytes + name_bytes, data)) {
                    *last_error = 31u;
                    return false;
                }
                *last_error = 0u;
                return true;
            }
        }
        if (!platform_query_find_buffer(state, last_error))
            return false;
    }
}

bool stronghold_platform_find_first_file(
    void *user, const char *path_pattern, uint32_t *backend_handle,
    struct StrongholdWin32HleFindData *data, uint32_t *last_error)
{
    (void)user;
    if (backend_handle != NULL)
        *backend_handle = 0u;
    if (last_error != NULL)
        *last_error = 0u;
    if (backend_handle == NULL || data == NULL || last_error == NULL) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    char directory[STRONGHOLD_PLATFORM_PATH_BYTES];
    char pattern[STRONGHOLD_PLATFORM_FIND_NAME_BYTES];
    if (!platform_split_find_pattern(path_pattern, directory, pattern)) {
        *last_error = 123u;
        return false;
    }
    size_t slot = STRONGHOLD_PLATFORM_FIND_SLOTS;
    for (size_t i = 0u; i < STRONGHOLD_PLATFORM_FIND_SLOTS; ++i) {
        if (!platform_find_states[i].active) {
            slot = i;
            break;
        }
    }
    if (slot == STRONGHOLD_PLATFORM_FIND_SLOTS) {
        *last_error = 4u;
        return false;
    }
    HANDLE directory_handle = 0u;
    const NTSTATUS status = open_nt_path(
        directory, GENERIC_READ, FILE_DIRECTORY_FILE, &directory_handle);
    if (!NT_SUCCESS(status)) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }
    StrongholdPlatformFindState *const state = &platform_find_states[slot];
    memset(state, 0, sizeof(*state));
    state->directory_handle = directory_handle;
    memcpy(state->pattern, pattern, strlen(pattern) + 1u);
    state->guest_backend_handle = STRONGHOLD_PLATFORM_FIND_HANDLE_BASE +
        (uint32_t)(slot * 4u);
    state->first_query = true;
    state->active = true;
    if (!platform_query_find_buffer(state, last_error) ||
        !platform_next_find_data(state, data, last_error)) {
        (void)NtClose(directory_handle);
        memset(state, 0, sizeof(*state));
        return false;
    }
    *backend_handle = state->guest_backend_handle;
    *last_error = 0u;
    return true;
}

bool stronghold_platform_find_next_file(
    void *user, uint32_t backend_handle,
    struct StrongholdWin32HleFindData *data, uint32_t *last_error)
{
    (void)user;
    if (last_error == NULL || data == NULL) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    StrongholdPlatformFindState *const state =
        platform_find_state(backend_handle);
    if (state == NULL) {
        *last_error = 6u;
        return false;
    }
    return platform_next_find_data(state, data, last_error);
}

bool stronghold_platform_find_close(
    void *user, uint32_t backend_handle, uint32_t *last_error)
{
    (void)user;
    if (last_error == NULL) {
        return false;
    }
    StrongholdPlatformFindState *const state =
        platform_find_state(backend_handle);
    if (state == NULL) {
        *last_error = 6u;
        return false;
    }
    const NTSTATUS status = NtClose(state->directory_handle);
    if (!NT_SUCCESS(status)) {
        *last_error = ntstatus_to_win32_error(status);
        if (*last_error == 0u)
            *last_error = 6u; /* ERROR_INVALID_HANDLE */
        return false;
    }
    memset(state, 0, sizeof(*state));
    *last_error = 0u;
    return true;
}

bool stronghold_platform_bind_win32_hle_file_ops(
    struct StrongholdWin32HleContext *context)
{
    if (context == NULL)
        return false;
    stronghold_win32_hle_set_file_ops(
        context,
        stronghold_platform_win32_file_open,
        stronghold_platform_win32_file_read,
        stronghold_platform_win32_file_write,
        stronghold_platform_win32_file_set_size,
        stronghold_platform_win32_file_flush,
        stronghold_platform_win32_file_close,
        NULL);
    stronghold_win32_hle_set_path_exists(
        context, platform_path_exists_for_hle, NULL);
    stronghold_win32_hle_set_create_directory(
        context, stronghold_platform_create_directory, NULL);
    stronghold_win32_hle_set_find_ops(
        context,
        stronghold_platform_find_first_file,
        stronghold_platform_find_next_file,
        stronghold_platform_find_close,
        NULL);
    stronghold_win32_hle_set_delay_ms(
        context, stronghold_platform_delay_ms, NULL);
    return true;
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
    if (NT_SUCCESS(status) && information.end_of_file.QuadPart > 0 &&
        (uint64_t)information.end_of_file.QuadPart <= (uint64_t)max_bytes &&
        (uint64_t)information.end_of_file.QuadPart <= UINT32_MAX) {
        const size_t file_bytes = (size_t)information.end_of_file.QuadPart;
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

static bool title_directory_path_is_safe(const char *path)
{
    if (path == NULL || strlen(path) <= 6u)
        return false;

    const char *component = path + 6u; /* Skip "game:\\". */
    while (*component != '\0') {
        while (*component == '\\')
            ++component;
        if (*component == '\0')
            break;

        const char *const start = component;
        while (*component != '\0' && *component != '\\') {
            const unsigned char value = (unsigned char)*component;
            if (value < 0x20u || value == '*' || value == '?' ||
                value == '"' || value == '<' || value == '>' ||
                value == '|' || value == ':')
                return false;
            ++component;
        }
        const size_t length = (size_t)(component - start);
        if (length == 0u ||
            (length == 1u && start[0] == '.') ||
            (length == 2u && start[0] == '.' && start[1] == '.'))
            return false;
    }
    return true;
}

bool stronghold_platform_create_directory(
    void *user, const char *path, uint32_t *last_error)
{
    (void)user;
    if (last_error == NULL)
        return false;
    *last_error = 0u;

    char normalized[STRONGHOLD_PLATFORM_PATH_BYTES];
    if (!make_title_nt_path(path, normalized) ||
        !title_directory_path_is_safe(normalized)) {
        *last_error = 123u; /* ERROR_INVALID_NAME */
        return false;
    }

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
    HANDLE directory = 0u;
    const NTSTATUS status = NtCreateFile(
        &directory,
        GENERIC_READ | SYNCHRONIZE,
        &attributes,
        &io_status,
        NULL,
        0x00000010u, /* FILE_ATTRIBUTE_DIRECTORY */
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        FILE_CREATE,
        FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT);
    if (!NT_SUCCESS(status) || directory == 0u) {
        *last_error = (uint32_t)status == UINT32_C(0xC0000035)
            ? 183u /* ERROR_ALREADY_EXISTS */
            : ntstatus_to_win32_error(status);
        return false;
    }

    const NTSTATUS close_status = NtClose(directory);
    if (!NT_SUCCESS(close_status)) {
        *last_error = ntstatus_to_win32_error(close_status);
        return false;
    }
    return true;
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

    if (!NT_SUCCESS(status) || information.end_of_file.QuadPart <= 0 ||
        (uint64_t)information.end_of_file.QuadPart > max_bytes) {
        const NTSTATUS close_status = NtClose(file);
        if (!NT_SUCCESS(close_status))
            return false;
        return false;
    }

    stream->handle = file;
    stream->size = (uint64_t)information.end_of_file.QuadPart;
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

    if (offset > INT64_MAX)
        return false;
    const LARGE_INTEGER byte_offset = { .QuadPart = (int64_t)offset };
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

/* FILE_DIRECTORY_INFORMATION.file_name is a UTF-16LE byte sequence;
 * file_name_length is a byte count, not a character count. Convert only
 * printable ASCII names because the current XDK path adapter is ANSI-based. */
static bool utf16_ascii_name(
    const char *source, size_t source_bytes,
    char *destination, size_t destination_bytes)
{
    if (source == NULL || destination == NULL ||
        source_bytes == 0u || (source_bytes & 1u) != 0u ||
        source_bytes / 2u >= destination_bytes)
        return false;

    const size_t units = source_bytes / 2u;
    for (size_t i = 0u; i < units; ++i) {
        const size_t byte_offset = i * 2u;
        const uint16_t low = (uint8_t)source[byte_offset];
        const uint16_t high =
            (uint16_t)(uint8_t)source[byte_offset + 1u] << 8;
        const uint16_t code_unit = (uint16_t)(low | high);
        if (code_unit < 0x20u || code_unit > 0x7Eu ||
            code_unit == '/' || code_unit == 0x5Cu)
            return false;
        destination[i] = (char)code_unit;
    }
    destination[units] = '\0';
    return true;
}

static bool platform_ascii_equal_fold(char left, char right)
{
    if (left >= 'A' && left <= 'Z')
        left = (char)(left + ('a' - 'A'));
    if (right >= 'A' && right <= 'Z')
        right = (char)(right + ('a' - 'A'));
    return left == right;
}

static bool platform_wildcard_match(const char *pattern, const char *name)
{
    const char *star = NULL;
    const char *retry = NULL;
    if (pattern == NULL || name == NULL)
        return false;
    while (*name != '\0') {
        if (*pattern == '?' ||
            (*pattern != '\0' && platform_ascii_equal_fold(*pattern, *name))) {
            ++pattern;
            ++name;
            continue;
        }
        if (*pattern == '*') {
            star = pattern++;
            retry = name;
            continue;
        }
        if (star != NULL) {
            pattern = star + 1;
            name = ++retry;
            continue;
        }
        return false;
    }
    while (*pattern == '*')
        ++pattern;
    return *pattern == '\0';
}

static StrongholdPlatformFindState *platform_find_state(uint32_t backend_handle)
{
    if (backend_handle < STRONGHOLD_PLATFORM_FIND_HANDLE_BASE ||
        ((backend_handle - STRONGHOLD_PLATFORM_FIND_HANDLE_BASE) & 3u) != 0u)
        return NULL;
    const uint32_t slot =
        (backend_handle - STRONGHOLD_PLATFORM_FIND_HANDLE_BASE) / 4u;
    if (slot >= STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES)
        return NULL;
    StrongholdPlatformFindState *const state = &platform_find_states[slot];
    return state->active && state->backend_handle == backend_handle
        ? state : NULL;
}

static bool platform_find_read_next(
    StrongholdPlatformFindState *state,
    StrongholdWin32HleFindData *data,
    uint32_t *last_error)
{
    if (last_error != NULL)
        *last_error = 0u;
    if (state == NULL || !state->active || state->directory == 0u ||
        data == NULL || last_error == NULL) {
        if (last_error != NULL)
            *last_error = 6u;
        return false;
    }

    for (;;) {
        if (state->offset >= state->returned_bytes) {
            IO_STATUS_BLOCK io_status = {0};
            const bool first = state->first_query;
            const NTSTATUS status = NtQueryDirectoryFile(
                state->directory, 0u, NULL, NULL, &io_status,
                (FILE_DIRECTORY_INFORMATION *)state->buffer.bytes,
                (uint32_t)sizeof(state->buffer.bytes),
                first ? &state->pattern : NULL, first ? 1u : 0u);
            state->first_query = false;

            if ((uint32_t)status == STRONGHOLD_STATUS_NO_MORE_FILES ||
                (NT_SUCCESS(status) && io_status.information == 0u)) {
                state->returned_bytes = 0u;
                state->offset = 0u;
                *last_error = 18u;
                return false;
            }
            if (!NT_SUCCESS(status) ||
                io_status.information > sizeof(state->buffer.bytes)) {
                *last_error = NT_SUCCESS(status)
                    ? 31u : ntstatus_to_win32_error(status);
                return false;
            }
            state->returned_bytes = (size_t)io_status.information;
            state->offset = 0u;
        }

        const size_t returned = state->returned_bytes;
        const size_t offset = state->offset;
        const size_t fixed_bytes =
            offsetof(FILE_DIRECTORY_INFORMATION, file_name);
        if (offset > returned || fixed_bytes > returned - offset) {
            *last_error = 31u;
            return false;
        }

        const FILE_DIRECTORY_INFORMATION *const entry =
            (const FILE_DIRECTORY_INFORMATION *)(state->buffer.bytes + offset);
        const size_t name_bytes = entry->file_name_length;
        const size_t remaining = returned - offset;
        if (name_bytes == 0u || name_bytes > remaining - fixed_bytes) {
            *last_error = 31u;
            return false;
        }

        if (entry->next_entry_offset == 0u) {
            state->offset = returned;
        } else {
            const size_t minimum = fixed_bytes + name_bytes;
            if (entry->next_entry_offset < minimum ||
                entry->next_entry_offset > remaining) {
                *last_error = 31u;
                return false;
            }
            state->offset += entry->next_entry_offset;
        }

        char filename[STRONGHOLD_PLATFORM_FIND_NAME_BYTES];
        if (!utf16_ascii_name((const char *)entry->file_name, name_bytes,
                              filename, sizeof(filename)))
            continue;
        if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0 ||
            !platform_wildcard_match(state->pattern_text, filename))
            continue;

        memset(data, 0, sizeof(*data));
        data->file_attributes = entry->attributes;
        data->creation_time = (uint64_t)entry->creation_time.QuadPart;
        data->last_access_time = (uint64_t)entry->last_access_time.QuadPart;
        data->last_write_time = (uint64_t)entry->last_write_time.QuadPart;
        data->file_size = entry->end_of_file.QuadPart > 0
            ? (uint64_t)entry->end_of_file.QuadPart : 0u;
        (void)snprintf(data->file_name, sizeof(data->file_name), "%s", filename);
        return true;
    }
}

bool stronghold_platform_find_first_file(
    void *user, const char *path_pattern, uint32_t *backend_handle,
    struct StrongholdWin32HleFindData *data, uint32_t *last_error)
{
    (void)user;
    if (backend_handle != NULL)
        *backend_handle = 0u;
    if (last_error != NULL)
        *last_error = 0u;
    if (path_pattern == NULL || backend_handle == NULL ||
        data == NULL || last_error == NULL) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }

    char nt_pattern[STRONGHOLD_PLATFORM_PATH_BYTES];
    if (!make_title_nt_path(path_pattern, nt_pattern)) {
        *last_error = 123u;
        return false;
    }
    char *const separator = strrchr(nt_pattern, '\\');
    if (separator == NULL || separator[1] == '\0') {
        *last_error = 123u;
        return false;
    }

    char pattern[STRONGHOLD_PLATFORM_FIND_NAME_BYTES];
    const size_t pattern_length = strlen(separator + 1);
    if (pattern_length == 0u || pattern_length >= sizeof(pattern)) {
        *last_error = 123u;
        return false;
    }
    memcpy(pattern, separator + 1, pattern_length + 1u);
    for (size_t i = 0u; i < pattern_length; ++i) {
        const unsigned char value = (unsigned char)pattern[i];
        if (value < 0x20u || value == ':' || value == '/' || value == '\\' ||
            value == '"' || value == '<' || value == '>' || value == '|') {
            *last_error = 123u;
            return false;
        }
    }

    char directory[STRONGHOLD_PLATFORM_PATH_BYTES];
    if (separator == nt_pattern + 5) {
        memcpy(directory, "game:\\", 6u);
        directory[6] = '\0';
    } else {
        const size_t directory_length = (size_t)(separator - nt_pattern);
        if (directory_length + 1u > sizeof(directory)) {
            *last_error = 123u;
            return false;
        }
        memcpy(directory, nt_pattern, directory_length);
        directory[directory_length] = '\0';
        if (!title_directory_path_is_safe(directory)) {
            *last_error = 123u;
            return false;
        }
    }

    size_t slot = STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES; ++i) {
        if (!platform_find_states[i].active) {
            slot = i;
            break;
        }
    }
    if (slot == STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES) {
        *last_error = 4u;
        return false;
    }

    HANDLE directory_handle = 0u;
    const NTSTATUS open_status = open_nt_path(
        directory, GENERIC_READ, FILE_DIRECTORY_FILE, &directory_handle);
    if (!NT_SUCCESS(open_status)) {
        *last_error = ntstatus_to_win32_error(open_status);
        return false;
    }

    StrongholdPlatformFindState *const state = &platform_find_states[slot];
    memset(state, 0, sizeof(*state));
    state->active = true;
    state->directory = directory_handle;
    state->backend_handle =
        STRONGHOLD_PLATFORM_FIND_HANDLE_BASE + (uint32_t)(slot * 4u);
    state->first_query = true;
    memcpy(state->pattern_text, pattern, pattern_length + 1u);
    state->pattern.length = (uint16_t)pattern_length;
    state->pattern.maximum_length = (uint16_t)(pattern_length + 1u);
    state->pattern.pointer = state->pattern_text;

    if (!platform_find_read_next(state, data, last_error)) {
        (void)NtClose(state->directory);
        memset(state, 0, sizeof(*state));
        return false;
    }

    *backend_handle = state->backend_handle;
    *last_error = 0u;
    return true;
}

bool stronghold_platform_find_next_file(
    void *user, uint32_t backend_handle,
    struct StrongholdWin32HleFindData *data, uint32_t *last_error)
{
    (void)user;
    if (last_error != NULL)
        *last_error = 0u;
    if (data == NULL || last_error == NULL) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    StrongholdPlatformFindState *const state =
        platform_find_state(backend_handle);
    if (state == NULL) {
        *last_error = 6u;
        return false;
    }
    return platform_find_read_next(state, data, last_error);
}

bool stronghold_platform_find_close(
    void *user, uint32_t backend_handle, uint32_t *last_error)
{
    (void)user;
    if (last_error != NULL)
        *last_error = 0u;
    if (last_error == NULL)
        return false;
    StrongholdPlatformFindState *const state =
        platform_find_state(backend_handle);
    if (state == NULL) {
        *last_error = 6u;
        return false;
    }
    const NTSTATUS status = NtClose(state->directory);
    if (!NT_SUCCESS(status)) {
        *last_error = ntstatus_to_win32_error(status);
        return false;
    }
    memset(state, 0, sizeof(*state));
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
            const size_t fixed_bytes =
                offsetof(FILE_DIRECTORY_INFORMATION, file_name);
            const size_t returned_bytes = (size_t)io_status.information;

            if (offset > returned_bytes ||
                fixed_bytes > returned_bytes - offset ||
                name_bytes > returned_bytes - offset - fixed_bytes)
                break;

            if ((entry->attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u &&
                name_bytes < 240u) {
                char filename[120];
                if (utf16_ascii_name((const char *)entry->file_name, name_bytes,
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
            const size_t fixed_bytes =
                offsetof(FILE_DIRECTORY_INFORMATION, file_name);
            const size_t returned_bytes = (size_t)io_status.information;

            if (offset > returned_bytes ||
                fixed_bytes > returned_bytes - offset ||
                name_bytes > returned_bytes - offset - fixed_bytes)
                break;

            if ((entry->attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u &&
                name_bytes < 240u) {
                char filename[120];
                if (utf16_ascii_name((const char *)entry->file_name, name_bytes,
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
