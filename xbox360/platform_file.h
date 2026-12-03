#ifndef STRONGHOLD_PLATFORM_FILE_H
#define STRONGHOLD_PLATFORM_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef bool (*StrongholdMapPathVisitor)(const char *path, void *context);

/* Startup/streaming I/O through xboxkrnl Nt* APIs; no POSIX host filesystem. */
uint8_t *stronghold_platform_read_file(
    const char *path, size_t max_bytes, size_t *size_out);

/* Visits game:/data/maps/*.map in directory order; visitor true stops the scan. */
bool stronghold_platform_visit_maps(
    StrongholdMapPathVisitor visitor, void *context);

#endif
