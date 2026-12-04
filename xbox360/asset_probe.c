// Minimal, bounds-checked readers for the PC Stronghold string containers.
// The files are little-endian; decode bytes explicitly because Xenon is PowerPC big-endian.

#include "asset_probe.h"
#include "../game/mlb_reader.h"
#if defined(STRONGHOLD_XENIA_PROFILE)
#include "xsdk/log.h"
#endif

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "platform_file.h"
#include <string.h>

enum {
    TEX_OFFSET_COUNT = 250,
    TEX_SECTION_COUNT = 249,
    TEX_HEADER_BYTES = 1000,
    MAX_PREVIEW_CODEPOINTS = 42,
    MAX_MLB_FILE_BYTES = 256 * 1024,
};

typedef StrongholdPlatformStream ProbeFile;

static ProbeFile probe_streams[4];

static ProbeFile *probe_open(const char *path, const char *mode)
{
    if (mode == NULL || strcmp(mode, "rb") != 0)
        return NULL;
    for (size_t i = 0u; i < sizeof(probe_streams) / sizeof(probe_streams[0]); ++i) {
        if (probe_streams[i].handle == 0u &&
            stronghold_platform_stream_open(path, UINT64_MAX, &probe_streams[i]))
            return &probe_streams[i];
    }
    return NULL;
}

static int probe_close(ProbeFile *file)
{
    if (file == NULL || file->handle == 0u)
        return -1;
    stronghold_platform_stream_close(file);
    return 0;
}

static long probe_tell(ProbeFile *file)
{
    return file == NULL || file->position > (uint64_t)LONG_MAX
        ? -1L : (long)file->position;
}

static int probe_seek(ProbeFile *file, long offset, int origin)
{
    if (file == NULL)
        return -1;
    uint64_t base = origin == SEEK_SET ? 0u :
                    origin == SEEK_CUR ? file->position :
                    origin == SEEK_END ? file->size : UINT64_MAX;
    if (base == UINT64_MAX)
        return -1;
    if (offset < 0) {
        const uint64_t magnitude = (uint64_t)(-(offset + 1L)) + 1u;
        if (magnitude > base)
            return -1;
        file->position = base - magnitude;
    } else {
        if (base > file->size || (uint64_t)offset > file->size - base)
            return -1;
        file->position = base + (uint64_t)offset;
    }
    return 0;
}

static size_t probe_read(void *destination, size_t size, size_t count, ProbeFile *file)
{
    if (file == NULL || size == 0u || count == 0u || count > SIZE_MAX / size)
        return 0u;
    size_t received = 0u;
    if (!stronghold_platform_stream_read(file, destination, size * count, &received))
        return 0u;
    return received / size;
}

static bool directory_exists(const char *path)
{
    return stronghold_platform_path_exists(path, true);
}

static bool file_exists(const char *path)
{
    return stronghold_platform_path_exists(path, false);
}

static bool file_size(ProbeFile *file, uint64_t *size)
{
    if (probe_seek(file, 0, SEEK_END) != 0)
        return false;
    const long end = probe_tell(file);
    if (end < 0 || probe_seek(file, 0, SEEK_SET) != 0)
        return false;
    *size = (uint64_t)end;
    return true;
}

static bool seek_to(ProbeFile *file, uint64_t offset)
{
    if (offset > (uint64_t)LONG_MAX)
        return false;
    return probe_seek(file, (long)offset, SEEK_SET) == 0;
}

static bool read_u16_le(ProbeFile *file, uint16_t *value)
{
    uint8_t bytes[2];
    if (probe_read(bytes, 1, sizeof(bytes), file) != sizeof(bytes))
        return false;
    *value = (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
    return true;
}

static bool read_u32_le(ProbeFile *file, uint32_t *value)
{
    uint8_t bytes[4];
    if (probe_read(bytes, 1, sizeof(bytes), file) != sizeof(bytes))
        return false;
    *value = (uint32_t)bytes[0] |
             ((uint32_t)bytes[1] << 8) |
             ((uint32_t)bytes[2] << 16) |
             ((uint32_t)bytes[3] << 24);
    return true;
}

static void append_utf8(char *out, size_t capacity, size_t *used, uint32_t codepoint)
{
    uint8_t bytes[4];
    size_t count;

    if (codepoint <= 0x7Fu) {
        bytes[0] = (uint8_t)codepoint;
        count = 1;
    } else if (codepoint <= 0x7FFu) {
        bytes[0] = (uint8_t)(0xC0u | (codepoint >> 6));
        bytes[1] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 2;
    } else if (codepoint <= 0xFFFFu) {
        bytes[0] = (uint8_t)(0xE0u | (codepoint >> 12));
        bytes[1] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[2] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 3;
    } else {
        bytes[0] = (uint8_t)(0xF0u | (codepoint >> 18));
        bytes[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
        bytes[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 4;
    }

    if (*used + count >= capacity)
        return;
    memcpy(out + *used, bytes, count);
    *used += count;
    out[*used] = '\0';
}

// Reads either exactly requested_units or a NUL-terminated UTF-16LE string.
// units_read excludes the terminator, but includes both halves of a surrogate pair.
static bool read_utf16(
    ProbeFile *file,
    uint32_t requested_units,
    bool nul_terminated,
    uint64_t limit,
    char *out,
    size_t out_capacity,
    uint32_t *units_read)
{
    size_t used = 0;
    uint32_t consumed = 0;
    uint32_t codepoints = 0;
    bool terminated = false;

    if (out_capacity == 0)
        return false;
    out[0] = '\0';

    while (nul_terminated || consumed < requested_units) {
        const long position = probe_tell(file);
        if (position < 0 || (uint64_t)position + 2u > limit)
            return false;

        uint16_t first;
        if (!read_u16_le(file, &first))
            return false;

        if (nul_terminated && first == 0) {
            terminated = true;
            break;
        }

        ++consumed;
        uint32_t codepoint = first;

        if (first >= 0xD800u && first <= 0xDBFFu) {
            if (!nul_terminated && consumed >= requested_units)
                return false;
            const long second_position = probe_tell(file);
            uint16_t second = 0;
            if (second_position >= 0 &&
                (uint64_t)second_position + 2u <= limit &&
                read_u16_le(file, &second)) {
                if (second >= 0xDC00u && second <= 0xDFFFu) {
                    codepoint = 0x10000u +
                        (((uint32_t)first - 0xD800u) << 10) +
                        ((uint32_t)second - 0xDC00u);
                    ++consumed;
                } else {
                    if (probe_seek(file, second_position, SEEK_SET) != 0)
                        return false;
                    codepoint = 0xFFFDu;
                }
            } else {
                codepoint = 0xFFFDu;
            }
        } else if (first >= 0xDC00u && first <= 0xDFFFu) {
            codepoint = 0xFFFDu;
        }

        if (codepoints < MAX_PREVIEW_CODEPOINTS) {
            // Keep the preview printable; line breaks become spaces on the diagnostic screen.
            if (codepoint == '\r' || codepoint == '\n' || codepoint == '\t')
                codepoint = ' ';
            if (codepoint >= 0x20u)
                append_utf8(out, out_capacity, &used, codepoint);
        }
        ++codepoints;
    }

    if (nul_terminated && !terminated)
        return false;

    *units_read = consumed;
    return true;
}

static void mlb_preview_utf8(
    const StrongholdMlbRecord *record,
    const uint8_t *text_le,
    char *out,
    size_t out_capacity)
{
    if (record == NULL || text_le == NULL || out == NULL || out_capacity == 0u)
        return;

    size_t used = 0u;
    uint32_t codepoints = 0u;
    out[0] = '\0';

    for (uint32_t i = 0u;
         i < record->utf16_code_units && codepoints < MAX_PREVIEW_CODEPOINTS;
         ++i) {
        const size_t offset = (size_t)i * 2u;
        const uint16_t first = (uint16_t)((uint16_t)text_le[offset] |
            ((uint16_t)text_le[offset + 1u] << 8));
        uint32_t codepoint = first;

        if (first >= 0xD800u && first <= 0xDBFFu) {
            const size_t next_offset = (size_t)(i + 1u) * 2u;
            const uint16_t second = (uint16_t)((uint16_t)text_le[next_offset] |
                ((uint16_t)text_le[next_offset + 1u] << 8));
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            ++i;
        }

        if (codepoint == '\r' || codepoint == '\n' || codepoint == '\t')
            codepoint = ' ';
        if (codepoint >= 0x20u)
            append_utf8(out, out_capacity, &used, codepoint);
        ++codepoints;
    }
}

static bool parse_mlb(StrongholdAssetProbe *result)
{
    size_t byte_count = 0u;
    uint8_t *bytes = stronghold_platform_read_file(
        "game:/data/stronghold.mlb", MAX_MLB_FILE_BYTES, &byte_count);
    if (bytes == NULL)
        return false;

    StrongholdMlbFile mlb = {0};
    const StrongholdMlbStatus status =
        stronghold_mlb_open(bytes, byte_count, &mlb);
    bool valid = status == STRONGHOLD_MLB_OK;

    if (valid) {
        result->mlb_entries = mlb.record_count;
        if (mlb.record_count > 0u) {
            StrongholdMlbRecord first_record = {0};
            const uint8_t *first_text = NULL;
            if (!stronghold_mlb_get_record(
                    &mlb, 0u, &first_record, &first_text)) {
                valid = false;
            } else if (first_record.utf16_code_units > 0u) {
                mlb_preview_utf8(
                    &first_record, first_text, result->mlb_preview,
                    sizeof(result->mlb_preview));
            }
        }
    }

#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write(
        "ASSET_MLB_SUMMARY header_word=%u records=%u zero_padding=%u "
        "file_bytes=%u status=%u",
        (unsigned)mlb.header_word, (unsigned)mlb.record_count,
        (unsigned)mlb.padding_bytes, (unsigned)byte_count, (unsigned)status);
#endif

    free(bytes);
    return valid;
}

static bool parse_tex(StrongholdAssetProbe *result)
{
    ProbeFile *file = probe_open("game:/data/sh.tex", "rb");
    if (file == NULL)
        return false;

    uint64_t length = 0;
    uint32_t offsets[TEX_OFFSET_COUNT];
    bool valid = file_size(file, &length) && length >= TEX_HEADER_BYTES;

    for (uint32_t i = 0; valid && i < TEX_OFFSET_COUNT; ++i)
        valid = read_u32_le(file, &offsets[i]);

    for (uint32_t section = 0; valid && section < TEX_SECTION_COUNT; ++section) {
        if (offsets[section + 1] < offsets[section]) {
            valid = false;
            break;
        }

        const uint64_t start = TEX_HEADER_BYTES + (uint64_t)offsets[section] * 2u;
        const uint64_t raw_end = TEX_HEADER_BYTES + (uint64_t)offsets[section + 1] * 2u;
        if (start > length || raw_end > length || raw_end < start) {
            valid = false;
            break;
        }

        const uint64_t section_end = raw_end >= 9u ? raw_end - 9u : 0u;
        uint64_t cursor = start;

        while (cursor < section_end) {
            if (!seek_to(file, cursor)) {
                valid = false;
                break;
            }

            char sample[STRONGHOLD_ASSET_PREVIEW_BYTES];
            uint32_t units_read = 0;
            if (!read_utf16(file, 0, true, raw_end, sample, sizeof(sample), &units_read)) {
                valid = false;
                break;
            }

            ++result->tex_strings;
            if (result->tex_preview[0] == '\0' && sample[0] != '\0')
                (void)snprintf(result->tex_preview, sizeof(result->tex_preview), "%s", sample);

            const uint64_t next = cursor + (uint64_t)units_read * 2u + 4u;
            if (next <= cursor || next > length) {
                valid = false;
                break;
            }
            cursor = next;
        }
    }

    if (valid)
        result->tex_sections = TEX_SECTION_COUNT;

    (void)probe_close(file);
    return valid;
}

StrongholdAssetProbe stronghold_asset_probe(void)
{
    static const char *const required_dirs[] = {
        "gm", "gfx", "gfx8", "fx", "maps", "help"
    };
    StrongholdAssetProbe result = { 0 };
    char path[96];

    result.data_dir_found = directory_exists("game:/data");
    if (result.data_dir_found) {
        result.mlb_found = file_exists("game:/data/stronghold.mlb");
        result.tex_found = file_exists("game:/data/sh.tex");

        for (size_t i = 0; i < sizeof(required_dirs) / sizeof(required_dirs[0]); ++i) {
            const int written = snprintf(path, sizeof(path), "game:/data/%s", required_dirs[i]);
            if (written > 0 && (size_t)written < sizeof(path) && directory_exists(path))
                ++result.core_dirs_found;
        }
        result.binks_found = directory_exists("game:/data/binks");
    }

    if (result.mlb_found)
        result.mlb_valid = parse_mlb(&result);
    if (result.tex_found)
        result.tex_valid = parse_tex(&result);

    result.ready = result.data_dir_found &&
                   result.mlb_valid &&
                   result.tex_valid &&
                   result.core_dirs_found == (uint32_t)(sizeof(required_dirs) / sizeof(required_dirs[0]));

    return result;
}
