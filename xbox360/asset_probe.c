// Minimal, bounds-checked readers for the PC Stronghold string containers.
// The files are little-endian; decode bytes explicitly because Xenon is PowerPC big-endian.

#include "asset_probe.h"
#if defined(STRONGHOLD_XENIA_PROFILE)
#include "xsdk/log.h"
#endif

#include <limits.h>
#include <stdio.h>
#include "platform_file.h"
#include <string.h>

enum {
    TEX_OFFSET_COUNT = 250,
    TEX_SECTION_COUNT = 249,
    TEX_HEADER_BYTES = 1000,
    MAX_PREVIEW_CODEPOINTS = 42,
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

static bool parse_mlb(StrongholdAssetProbe *result)
{
    ProbeFile *file = probe_open("game:/data/stronghold.mlb", "rb");
    if (file == NULL)
        return false;

    uint64_t length = 0;
    uint16_t entries = 0;
    bool valid = file_size(file, &length) &&
                 length >= 2u &&
                 read_u16_le(file, &entries) &&
                 (uint64_t)entries <= length / 18u;
#if defined(STRONGHOLD_XENIA_PROFILE)
    uint64_t cursor = 2u;
    uint32_t invalid_entry = UINT32_MAX;
    uint32_t invalid_offset = 0u;
    uint32_t invalid_length_units = 0u;
    uint32_t parsed_records = 0u;
    uint32_t zero_length_records = 0u;
    uint32_t first_zero_entry = UINT32_MAX;
    uint32_t first_zero_offset = 0u;
    const char *invalid_reason = "header";
#endif

    if (valid) {
        result->mlb_entries = entries;
#if defined(STRONGHOLD_XENIA_PROFILE)
        xsdk_log_write("ASSET_MLB_HEADER entries=%u file_bytes=%u", entries,
                       (unsigned)(length > UINT32_MAX ? UINT32_MAX : length));
#endif
    }

    for (uint32_t i = 0u; valid && i < entries; ++i) {
#if defined(STRONGHOLD_XENIA_PROFILE)
        const uint64_t record_start = cursor;
        invalid_entry = i;
        invalid_offset = (uint32_t)cursor;
        invalid_reason = "record_header_seek";
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (i == 0u) {
            uint8_t raw_header[32];
            char header_hex[32u * 3u + 1u];
            size_t used = 0u;
            const long saved_position = probe_tell(file);
            if (saved_position >= 0 && probe_seek(file, 0, SEEK_SET) == 0) {
                const size_t got = probe_read(raw_header, 1u, sizeof(raw_header), file);
                for (size_t byte = 0u; byte < got && used + 4u < sizeof(header_hex); ++byte) {
                    const int written = snprintf(header_hex + used, sizeof(header_hex) - used,
                                                 "%02x%s", raw_header[byte],
                                                 byte + 1u == got ? "" : " ");
                    if (written > 0)
                        used += (size_t)written;
                }
                header_hex[used] = '\0';
                xsdk_log_write("ASSET_MLB_FILE_HEADER bytes=%s", header_hex);
                (void)probe_seek(file, saved_position, SEEK_SET);
            }
        }
        if (i >= 180u && i <= 205u) {
            uint8_t raw[18];
            const long saved_position = probe_tell(file);
            char hex[18u * 3u + 1u];
            size_t used = 0u;
            if (saved_position >= 0 &&
                probe_seek(file, (long)record_start, SEEK_SET) == 0) {
                const size_t got = probe_read(raw, 1u, sizeof(raw), file);
                for (size_t byte = 0u; byte < got && used + 4u < sizeof(hex); ++byte) {
                    const int written = snprintf(hex + used, sizeof(hex) - used,
                                                 "%02x%s", raw[byte],
                                                 byte + 1u == got ? "" : " ");
                    if (written > 0)
                        used += (size_t)written;
                }
                hex[used] = '\0';
                xsdk_log_write("ASSET_MLB_RAW entry=%u offset=0x%08x bytes=%s",
                               i, (unsigned)record_start, hex);
                (void)probe_seek(file, saved_position, SEEK_SET);
            }
        }
#endif
        if (probe_seek(file, 14, SEEK_CUR) != 0) {
#if defined(STRONGHOLD_XENIA_PROFILE)
            uint8_t tail[16];
            const long saved_position = probe_tell(file);
            char hex[16u * 3u + 1u];
            size_t used = 0u;
            const size_t tail_bytes = length < sizeof(tail) ? (size_t)length : sizeof(tail);
            if (saved_position >= 0 &&
                probe_seek(file, (long)(length - tail_bytes), SEEK_SET) == 0) {
                const size_t got = probe_read(tail, 1u, tail_bytes, file);
                for (size_t byte = 0u; byte < got && used + 4u < sizeof(hex); ++byte) {
                    const int written = snprintf(hex + used, sizeof(hex) - used,
                                                 "%02x%s", tail[byte],
                                                 byte + 1u == got ? "" : " ");
                    if (written > 0)
                        used += (size_t)written;
                }
                hex[used] = '\0';
                xsdk_log_write("ASSET_MLB_TAIL offset=0x%08x bytes=%s",
                               (unsigned)(length - tail_bytes), hex);
                (void)probe_seek(file, saved_position, SEEK_SET);
            }
#endif
            valid = false;
            break;
        }
#if defined(STRONGHOLD_XENIA_PROFILE)
        cursor += 14u;
#endif

        uint32_t length_units = 0u;
#if defined(STRONGHOLD_XENIA_PROFILE)
        invalid_offset = (uint32_t)cursor;
        invalid_reason = "length_read";
#endif
        if (!read_u32_le(file, &length_units)) {
            valid = false;
            break;
        }
#if defined(STRONGHOLD_XENIA_PROFILE)
        cursor += 4u;
        invalid_length_units = length_units;
        invalid_reason = "length_units_out_of_range";
        if (i < 8u || (i % 50u) == 0u) {
            xsdk_log_write("ASSET_MLB_RECORD entry=%u header=0x%08x length_field=%u string_offset=0x%08x",
                           i, (unsigned)record_start, length_units, (unsigned)cursor);
        }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (length_units == 0u) {
            ++zero_length_records;
            if (first_zero_entry == UINT32_MAX) {
                first_zero_entry = i;
                first_zero_offset = (uint32_t)record_start;
                xsdk_log_write("ASSET_MLB_ZERO_TRANSITION entry=%u header=0x%08x",
                               first_zero_entry, first_zero_offset);
            }
        }
#endif
        if (length_units > UINT16_MAX) {
            valid = false;
            break;
        }

        char sample[STRONGHOLD_ASSET_PREVIEW_BYTES];
        uint32_t units_read = 0u;
#if defined(STRONGHOLD_XENIA_PROFILE)
        invalid_offset = (uint32_t)cursor;
        invalid_reason = "string_read";
#endif
        if (!read_utf16(file, length_units, false, length, sample,
                        sizeof(sample), &units_read)) {
            valid = false;
            break;
        }
#if defined(STRONGHOLD_XENIA_PROFILE)
        cursor += (uint64_t)units_read * 2u;
        if (i < 8u || (i % 50u) == 0u) {
            xsdk_log_write("ASSET_MLB_STRING entry=%u units_read=%u next_offset=0x%08x",
                           i, units_read, (unsigned)cursor);
        }
#endif

#if defined(STRONGHOLD_XENIA_PROFILE)
        ++parsed_records;
#endif
        if (result->mlb_preview[0] == '\0' && sample[0] != '\0')
            (void)snprintf(result->mlb_preview, sizeof(result->mlb_preview),
                           "%s", sample);
    }

#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write("ASSET_MLB_SUMMARY declared=%u parsed=%u zero_length=%u first_zero=%u first_zero_offset=0x%08x final_offset=0x%08x file_bytes=%u",
                   entries, parsed_records, zero_length_records,
                   first_zero_entry, first_zero_offset, (unsigned)cursor,
                   (unsigned)(length > UINT32_MAX ? UINT32_MAX : length));
    if (!valid) {
        xsdk_log_write(
            "ASSET_MLB_PARSE_FAIL entry=%u offset=0x%08x length_units=%u reason=%s file_bytes=%u",
            invalid_entry, invalid_offset, invalid_length_units, invalid_reason,
            (unsigned)(length > UINT32_MAX ? UINT32_MAX : length));
    }
#endif

    (void)probe_close(file);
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
