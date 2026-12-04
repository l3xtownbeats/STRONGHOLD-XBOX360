// Minimal, bounds-checked readers for the PC Stronghold string containers.
// The files are little-endian; decode bytes explicitly because Xenon is PowerPC big-endian.

#include "asset_probe.h"
#include "../game/mlb_reader.h"
#include "../game/tex_reader.h"
#if defined(STRONGHOLD_XENIA_PROFILE)
#include "xsdk/log.h"
#endif

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "platform_file.h"
#include <string.h>

enum {
    MAX_PREVIEW_CODEPOINTS = 42,
    MAX_MLB_FILE_BYTES = 256 * 1024,
    MAX_TEX_FILE_BYTES = 512 * 1024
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

static bool mlb_record_has_cyrillic(
    const StrongholdMlbRecord *record,
    const uint8_t *text_le)
{
    if (record == NULL || text_le == NULL)
        return false;
    for (uint32_t i = 0u; i < record->utf16_code_units; ++i) {
        const size_t offset = (size_t)i * 2u;
        const uint16_t unit = (uint16_t)((uint16_t)text_le[offset] |
            ((uint16_t)text_le[offset + 1u] << 8));
        if ((unit >= 0x0400u && unit <= 0x052Fu) ||
            (unit >= 0xA640u && unit <= 0xA69Fu))
            return true;
    }
    return false;
}

static bool parse_mlb(StrongholdAssetProbe *result)
{
    ProbeFile *source = probe_open("game:/data/stronghold.mlb", "rb");
    if (source == NULL)
        return false;

    uint64_t file_bytes_u64 = 0u;
    bool valid = file_size(source, &file_bytes_u64) &&
                 file_bytes_u64 >= sizeof(uint16_t) &&
                 file_bytes_u64 <= MAX_MLB_FILE_BYTES &&
                 file_bytes_u64 <= SIZE_MAX;
    const size_t file_bytes = valid ? (size_t)file_bytes_u64 : 0u;
    uint8_t *bytes = valid ? (uint8_t *)malloc(file_bytes) : NULL;
    if (valid && bytes == NULL)
        valid = false;

    if (valid) {
        valid = probe_seek(source, 0L, SEEK_SET) == 0 &&
                probe_read(bytes, 1u, file_bytes, source) == file_bytes;
    }
    if (probe_close(source) != 0)
        valid = false;

    StrongholdMlbFile mlb = {0};
    if (valid)
        valid = stronghold_mlb_open(bytes, file_bytes, &mlb) == STRONGHOLD_MLB_OK;

    if (valid) {
        result->mlb_entries = mlb.record_count;
        for (uint32_t index = 0u; index < mlb.record_count; ++index) {
            StrongholdMlbRecord record = {0};
            const uint8_t *text_le = NULL;
            if (!stronghold_mlb_get_record(&mlb, index, &record, &text_le)) {
                valid = false;
                break;
            }
            if (mlb_record_has_cyrillic(&record, text_le))
                ++result->mlb_cyrillic_strings;
        }
        if (mlb.record_count > 0u && valid) {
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
        "file_bytes=%u status=%s",
        (unsigned)mlb.header_word, (unsigned)mlb.record_count,
        (unsigned)mlb.padding_bytes, (unsigned)file_bytes,
        valid ? "OK" : "FAIL");
#endif

    result->russian_mission_text_found = valid &&
        result->mlb_cyrillic_strings != 0u;
    free(bytes);
    return valid;
}

static bool parse_tex(StrongholdAssetProbe *result)
{
    ProbeFile *source = probe_open("game:/data/sh.tex", "rb");
    if (source == NULL)
        return false;

    uint64_t file_bytes_u64 = 0u;
    bool valid = file_size(source, &file_bytes_u64) &&
                 file_bytes_u64 >= STRONGHOLD_TEX_HEADER_BYTES &&
                 file_bytes_u64 <= MAX_TEX_FILE_BYTES &&
                 file_bytes_u64 <= SIZE_MAX;
    size_t file_bytes = valid ? (size_t)file_bytes_u64 : 0u;
    uint8_t *bytes = valid ? (uint8_t *)malloc(file_bytes) : NULL;
    if (valid && bytes == NULL)
        valid = false;

    if (valid) {
        valid = probe_seek(source, 0L, SEEK_SET) == 0 &&
                probe_read(bytes, 1u, file_bytes, source) == file_bytes;
    }
    if (probe_close(source) != 0)
        valid = false;

    StrongholdTexFile tex = {0};
    bool parser_attempted = false;
    StrongholdTexStatus tex_status = STRONGHOLD_TEX_INVALID_ARGUMENT;
    if (valid) {
        parser_attempted = true;
        tex_status = stronghold_tex_open(bytes, file_bytes, &tex);
        valid = tex_status == STRONGHOLD_TEX_OK;
    }

    if (valid) {
        result->tex_sections = STRONGHOLD_TEX_FILE_SECTION_COUNT;
        result->tex_strings = tex.record_count;

        /*
         * Sourcehold's MainMenu uses T_MAIN_MENU record 5 for the Quit
         * button. In the original Russian 2001 sh.tex this is the real
         * visible label "Покинуть Цитадель"; prefer it for the first
         * end-to-end UTF-16LE -> UTF-8 -> XSDK text-renderer check.
         */
        StrongholdTexRecord menu_quit = {0};
        const uint8_t *menu_quit_text = NULL;
        if (stronghold_tex_get_record(
                &tex, STRONGHOLD_TEX_MAIN_MENU, 5u,
                &menu_quit, &menu_quit_text) &&
            stronghold_tex_record_has_cyrillic(&menu_quit, menu_quit_text)) {
            if (!stronghold_tex_record_to_utf8(
                    &menu_quit, menu_quit_text, result->tex_preview,
                    sizeof(result->tex_preview), NULL))
                result->tex_preview[0] = '\0';
        }

        for (uint16_t section = 0u;
             section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
             ++section) {
            for (uint32_t index = 0u;
                 index < tex.sections[section].record_count;
                 ++index) {
                StrongholdTexRecord record = {0};
                const uint8_t *text_utf16le = NULL;
                if (!stronghold_tex_get_record(
                        &tex, section, index, &record, &text_utf16le)) {
                    valid = false;
                    break;
                }
                if (record.code_units == 0u)
                    ++result->tex_empty_strings;
                if (stronghold_tex_record_has_cyrillic(&record, text_utf16le))
                    ++result->tex_cyrillic_strings;
                if (result->tex_preview[0] == '\0' && record.code_units != 0u &&
                    stronghold_tex_record_has_cyrillic(&record, text_utf16le)) {
                    if (!stronghold_tex_record_to_utf8(
                            &record, text_utf16le, result->tex_preview,
                            sizeof(result->tex_preview), NULL))
                        result->tex_preview[0] = '\0';
                }
            }
            if (!valid)
                break;
        }

        /* ASCII host fixtures and English builds retain a useful text preview. */
        if (result->tex_preview[0] == '\0') {
            for (uint16_t section = 0u;
                 section < STRONGHOLD_TEX_FILE_SECTION_COUNT &&
                 result->tex_preview[0] == '\0';
                 ++section) {
                for (uint32_t index = 0u;
                     index < tex.sections[section].record_count;
                     ++index) {
                    StrongholdTexRecord record = {0};
                    const uint8_t *text_utf16le = NULL;
                    if (stronghold_tex_get_record(
                            &tex, section, index, &record, &text_utf16le) &&
                        record.code_units != 0u &&
                        stronghold_tex_record_to_utf8(
                            &record, text_utf16le, result->tex_preview,
                            sizeof(result->tex_preview), NULL))
                        break;
                }
            }
        }
    }

#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write(
        "ASSET_TEX_SUMMARY sections=%u strings=%u cyrillic=%u empty=%u "
        "encoding=%s file_bytes=%u parser_attempted=%u "
        "parse_status=%s(%u) failed_section=%u failed_byte_offset=%u status=%s",
        (unsigned)result->tex_sections, (unsigned)result->tex_strings,
        (unsigned)result->tex_cyrillic_strings,
        (unsigned)result->tex_empty_strings,
        valid && tex.encoding == STRONGHOLD_TEX_ENCODING_CP1251_WIDENED
            ? "CP1251_WIDENED" : (valid ? "UTF16LE" : "UNKNOWN"),
        (unsigned)file_bytes, parser_attempted ? 1u : 0u,
        stronghold_tex_status_name(tex_status), (unsigned)tex_status,
        (unsigned)tex.failure_section, (unsigned)tex.failure_byte_offset,
        valid ? "OK" : "FAIL");
#endif

    result->russian_ui_text_found = valid &&
        result->tex_cyrillic_strings != 0u;
    result->russian_mission_text_found = result->mlb_valid &&
        result->mlb_cyrillic_strings != 0u;
#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write(
        "ASSET_RUSSIAN_STATUS ui=%u ui_cyrillic=%u mission=%u mission_cyrillic=%u",
        result->russian_ui_text_found ? 1u : 0u,
        (unsigned)result->tex_cyrillic_strings,
        result->russian_mission_text_found ? 1u : 0u,
        (unsigned)result->mlb_cyrillic_strings);
#endif

    stronghold_tex_close(&tex);
    free(bytes);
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
