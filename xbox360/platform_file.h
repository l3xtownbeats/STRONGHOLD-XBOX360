#ifndef STRONGHOLD_PLATFORM_FILE_H
#define STRONGHOLD_PLATFORM_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Maximum byte length for normalized platform paths, including the terminator. */
enum { STRONGHOLD_PLATFORM_PATH_BYTES = 512 };

typedef bool (*StrongholdMapPathVisitor)(const char *path, void *context);
typedef bool (*StrongholdAssetPathVisitor)(const char *path, void *context);

typedef struct {
    uint32_t handle;
    uint64_t size;
    uint64_t position;
} StrongholdPlatformStream;

/* Startup/streaming I/O through xboxkrnl Nt* APIs; no POSIX host filesystem. */
uint8_t *stronghold_platform_read_file(
    const char *path, size_t max_bytes, size_t *size_out);

bool stronghold_platform_path_exists(const char *path, bool directory);
bool stronghold_platform_create_directory(
    void *user, const char *path, uint32_t *last_error);

/* Bounded sequential/random-access streaming; NtReadFile receives an explicit offset. */
bool stronghold_platform_stream_open(
    const char *path, uint64_t max_bytes, StrongholdPlatformStream *stream);
bool stronghold_platform_stream_read_at(
    StrongholdPlatformStream *stream, uint64_t offset,
    void *destination, size_t capacity, size_t *bytes_read);
bool stronghold_platform_stream_read(
    StrongholdPlatformStream *stream,
    void *destination, size_t capacity, size_t *bytes_read);
bool stronghold_platform_stream_close(StrongholdPlatformStream *stream);

struct StrongholdWin32HleContext;
struct StrongholdWin32HleFindData;

bool stronghold_platform_find_first_file(
    void *user, const char *path_pattern, uint32_t *backend_handle,
    struct StrongholdWin32HleFindData *data, uint32_t *last_error);
bool stronghold_platform_find_next_file(
    void *user, uint32_t backend_handle,
    struct StrongholdWin32HleFindData *data, uint32_t *last_error);
bool stronghold_platform_find_close(
    void *user, uint32_t backend_handle, uint32_t *last_error);

bool stronghold_platform_delay_ms(void *user, uint32_t milliseconds);

/* Bind the Nt*-backed file operations to a Win32 HLE runtime context. */
bool stronghold_platform_bind_win32_hle_file_ops(
    struct StrongholdWin32HleContext *context);

/* Nt* backed Win32-HLE file operations. Backend handles remain opaque to guest code. */
bool stronghold_platform_win32_file_open(
    void *user, const char *path, uint32_t desired_access,
    uint32_t share_mode, uint32_t creation_disposition,
    uint32_t flags_attributes, uint32_t *backend_handle,
    uint64_t *file_size, uint32_t *last_error);
bool stronghold_platform_win32_file_read(
    void *user, uint32_t backend_handle, uint64_t offset,
    void *destination, size_t requested, size_t *bytes_read,
    uint32_t *last_error);
bool stronghold_platform_win32_file_write(
    void *user, uint32_t backend_handle, uint64_t offset,
    const void *source, size_t requested, size_t *bytes_written,
    uint32_t *last_error);
bool stronghold_platform_win32_file_set_size(
    void *user, uint32_t backend_handle, uint64_t new_size,
    uint32_t *last_error);
bool stronghold_platform_win32_file_flush(
    void *user, uint32_t backend_handle, uint32_t *last_error);
bool stronghold_platform_win32_file_close(
    void *user, uint32_t backend_handle, uint32_t *last_error);

/* Visits MAP files in game:/data/maps in directory order; true stops the scan. */
bool stronghold_platform_visit_maps(
    StrongholdMapPathVisitor visitor, void *context);

/* Visits .gm1 assets in game:/data/g; visitor may reject non-terrain GM1 types. */
bool stronghold_platform_visit_gm1(
    StrongholdAssetPathVisitor visitor, void *context);

#endif
