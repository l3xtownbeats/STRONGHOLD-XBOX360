#include "../platform_file.h"
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>

enum { HOST_STREAMS = 8 };
static FILE *host_files[HOST_STREAMS];

uint8_t *stronghold_platform_read_file(
    const char *path, size_t max_bytes, size_t *size_out)
{
    if (size_out != NULL)
        *size_out = 0u;
    if (path == NULL || size_out == NULL || max_bytes == 0u)
        return NULL;

    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return NULL;
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    const long end = ftell(file);
    if (end < 0 || (uint64_t)end > (uint64_t)max_bytes ||
        fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    const size_t bytes = (size_t)end;
    uint8_t *image = (uint8_t *)malloc(bytes == 0u ? 1u : bytes);
    if (image == NULL) {
        fclose(file);
        return NULL;
    }
    const bool read_ok = bytes == 0u || fread(image, 1u, bytes, file) == bytes;
    const bool close_ok = fclose(file) == 0;
    if (!read_ok || !close_ok) {
        free(image);
        return NULL;
    }
    *size_out = bytes;
    return image;
}

bool stronghold_platform_path_exists(const char *path, bool directory)
{
    struct stat info;
    return path != NULL && stat(path, &info) == 0 &&
           (directory ? S_ISDIR(info.st_mode) : S_ISREG(info.st_mode));
}

bool stronghold_platform_stream_open(
    const char *path, uint64_t max_bytes, StrongholdPlatformStream *stream)
{
    if (path == NULL || stream == NULL)
        return false;
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return false;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return false;
    }
    const long end = ftell(file);
    if (end < 0 || (uint64_t)end > max_bytes || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return false;
    }
    for (uint32_t i = 0u; i < HOST_STREAMS; ++i) {
        if (host_files[i] == NULL) {
            host_files[i] = file;
            stream->handle = i + 1u;
            stream->size = (uint64_t)end;
            stream->position = 0u;
            return true;
        }
    }
    fclose(file);
    return false;
}

bool stronghold_platform_stream_read_at(
    StrongholdPlatformStream *stream, uint64_t offset,
    void *destination, size_t capacity, size_t *bytes_read)
{
    if (bytes_read == NULL)
        return false;
    *bytes_read = 0u;
    if (stream == NULL || stream->handle == 0u || stream->handle > HOST_STREAMS ||
        offset > stream->size || (destination == NULL && capacity != 0u))
        return false;
    FILE *file = host_files[stream->handle - 1u];
    if (file == NULL || offset > (uint64_t)LONG_MAX ||
        fseek(file, (long)offset, SEEK_SET) != 0)
        return false;
    const size_t remaining = (size_t)(stream->size - offset);
    const size_t request = capacity < remaining ? capacity : remaining;
    *bytes_read = fread(destination, 1u, request, file);
    return *bytes_read == request;
}

bool stronghold_platform_stream_read(
    StrongholdPlatformStream *stream,
    void *destination, size_t capacity, size_t *bytes_read)
{
    if (stream == NULL)
        return false;
    size_t received = 0u;
    if (!stronghold_platform_stream_read_at(
            stream, stream->position, destination, capacity, &received))
        return false;
    stream->position += received;
    if (bytes_read != NULL)
        *bytes_read = received;
    return true;
}

bool stronghold_platform_stream_close(StrongholdPlatformStream *stream)
{
    if (stream == NULL)
        return false;
    bool success = true;
    if (stream->handle != 0u && stream->handle <= HOST_STREAMS) {
        const uint32_t slot = stream->handle - 1u;
        if (host_files[slot] != NULL)
            success = fclose(host_files[slot]) == 0;
        host_files[slot] = NULL;
    }
    *stream = (StrongholdPlatformStream){0};
    return success;
}
