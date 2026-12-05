#ifndef STRONGHOLD_PLATFORM_FILE_H
#define STRONGHOLD_PLATFORM_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

/* Visits MAP files in game:/data/maps in directory order; true stops the scan. */
bool stronghold_platform_visit_maps(
    StrongholdMapPathVisitor visitor, void *context);

/* Visits .gm1 assets in game:/data/g; visitor may reject non-terrain GM1 types. */
bool stronghold_platform_visit_gm1(
    StrongholdAssetPathVisitor visitor, void *context);

#endif
