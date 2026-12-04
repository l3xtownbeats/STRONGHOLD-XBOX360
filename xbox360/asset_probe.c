/*
 * Hash-locked original Stronghold text readers.
 *
 * sh.tex and stronghold.mlb are little-endian UTF-16LE containers. Parse
 * their bytes explicitly; Xenon is PowerPC big-endian. XSDK text draw accepts
 * UTF-8 and its bundled public-domain 10x20 font includes Cyrillic glyphs.
 */
#include "asset_probe.h"

#include "../game/mlb_reader.h"
#include "../game/tex_reader.h"
#include "platform_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_MLB_FILE_BYTES = 1024 * 1024,
    MAX_TEX_FILE_BYTES = 512 * 1024,
    MAX_PREVIEW_CODEPOINTS = 42
};

static bool directory_exists(const char *path)
{
    return stronghold_platform_path_exists(path, true);
}

static bool file_exists(const char *path)
{
    return stronghold_platform_path_exists(path, false);
}

static bool is_cyrillic(uint32_t codepoint)
{
    return (codepoint >= 0x0400u && codepoint <= 0x052Fu) ||
           (codepoint >= 0xA640u && codepoint <= 0xA69Fu);
}

static bool append_utf8(
    char *output, size_t capacity, size_t *used, uint32_t codepoint)
{
    uint8_t encoded[4];
    size_t count = 0u;

    if (codepoint <= 0x7Fu) {
        encoded[0] = (uint8_t)codepoint;
        count = 1u;
    } else if (codepoint <= 0x7FFu) {
        encoded[0] = (uint8_t)(0xC0u | (codepoint >> 6));
        encoded[1] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 2u;
    } else if (codepoint <= 0xFFFFu) {
        encoded[0] = (uint8_t)(0xE0u | (codepoint >> 12));
        encoded[1] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        encoded[2] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 3u;
    } else if (codepoint <= 0x10FFFFu) {
        encoded[0] = (uint8_t)(0xF0u | (codepoint >> 18));
        encoded[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
        encoded[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        encoded[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 4u;
    } else {
        return false;
    }

    if (*used >= capacity || count > capacity - *used - 1u)
        return false;
    memcpy(output + *used, encoded, count);
    *used += count;
    output[*used] = '\0';
    return true;
}

/* Input has already passed the readers' strict UTF-16LE validation. */
static bool utf16le_preview(
    const uint8_t *text, uint32_t code_units,
    char *output, size_t output_capacity)
{
    if (text == NULL || output == NULL || output_capacity == 0u)
        return false;

    size_t used = 0u;
    output[0] = '\0';
    uint32_t emitted = 0u;
    for (uint32_t index = 0u;
         index < code_units && emitted < MAX_PREVIEW_CODEPOINTS;
         ++index) {
        const size_t offset = (size_t)index * 2u;
        const uint16_t first =
            (uint16_t)((uint16_t)text[offset] |
                       ((uint16_t)text[offset + 1u] << 8));
        uint32_t codepoint = first;
        if (first >= 0xD800u && first <= 0xDBFFu) {
            const size_t next_offset = (size_t)(index + 1u) * 2u;
            const uint16_t second =
                (uint16_t)((uint16_t)text[next_offset] |
                           ((uint16_t)text[next_offset + 1u] << 8));
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            ++index;
        }
        if (codepoint == '\r' || codepoint == '\n' || codepoint == '\t')
            codepoint = ' ';
        if (codepoint < 0x20u)
            continue;
        if (!append_utf8(output, output_capacity, &used, codepoint))
            break;
        ++emitted;
    }
    return true;
}

static bool mlb_record_has_cyrillic(
    const StrongholdMlbRecord *record, const uint8_t *text_le)
{
    if (record == NULL || text_le == NULL)
        return false;
    for (uint32_t index = 0u; index < record->utf16_code_units; ++index) {
        const size_t offset = (size_t)index * 2u;
        const uint16_t unit =
            (uint16_t)((uint16_t)text_le[offset] |
                       ((uint16_t)text_le[offset + 1u] << 8));
        if (is_cyrillic(unit))
            return true;
        if (unit >= 0xD800u && unit <= 0xDBFFu)
            ++index;
    }
    return false;
}

static bool parse_mlb(StrongholdAssetProbe *result)
{
    size_t byte_count = 0u;
    uint8_t *bytes = stronghold_platform_read_file(
        "game:/data/stronghold.mlb", MAX_MLB_FILE_BYTES, &byte_count);
    if (bytes == NULL)
        return false;

    StrongholdMlbFile file = {0};
    bool valid = stronghold_mlb_open(bytes, byte_count, &file) == STRONGHOLD_MLB_OK;
    if (valid) {
        result->mlb_entries = file.record_count;
        for (uint32_t index = 0u; index < file.record_count; ++index) {
            StrongholdMlbRecord record = {0};
            const uint8_t *text_le = NULL;
            if (!stronghold_mlb_get_record(&file, index, &record, &text_le)) {
                valid = false;
                break;
            }
            if (mlb_record_has_cyrillic(&record, text_le))
                ++result->mlb_cyrillic_strings;
            if (result->mlb_preview[0] == '\0' &&
                record.utf16_code_units != 0u) {
                (void)utf16le_preview(
                    text_le, record.utf16_code_units,
                    result->mlb_preview, sizeof(result->mlb_preview));
            }
        }
    }
    result->russian_mission_text_found =
        valid && result->mlb_cyrillic_strings != 0u;
    free(bytes);
    return valid;
}

static bool parse_tex(StrongholdAssetProbe *result)
{
    size_t byte_count = 0u;
    uint8_t *bytes = stronghold_platform_read_file(
        "game:/data/sh.tex", MAX_TEX_FILE_BYTES, &byte_count);
    if (bytes == NULL)
        return false;

    StrongholdTexFile file = {0};
    bool valid = stronghold_tex_open(bytes, byte_count, &file) == STRONGHOLD_TEX_OK;
    if (valid) {
        result->tex_sections = STRONGHOLD_TEX_FILE_SECTION_COUNT;
        result->tex_strings = file.record_count;

        /*
         * Sourcehold's named section table identifies Main Menu section 5.
         * Original Russian sh.tex record 5 is the real Quit label
         * "Покинуть Цитадель". Prefer this known menu string; otherwise use
         * the first validated Cyrillic record, then the first non-empty
         * record for English/ASCII host fixtures.
         */
        StrongholdTexRecord record = {0};
        const uint8_t *text = NULL;
        if (stronghold_tex_get_record(
                &file, STRONGHOLD_TEX_MAIN_MENU, 5u, &record, &text) &&
            stronghold_tex_record_has_cyrillic(&record, text)) {
            (void)stronghold_tex_record_to_utf8(
                &record, text, result->tex_preview,
                sizeof(result->tex_preview), NULL);
        }

        for (uint16_t section = 0u;
             section < STRONGHOLD_TEX_FILE_SECTION_COUNT && valid;
             ++section) {
            for (uint32_t index = 0u;
                 index < file.sections[section].record_count;
                 ++index) {
                if (!stronghold_tex_get_record(
                        &file, section, index, &record, &text)) {
                    valid = false;
                    break;
                }
                if (record.code_units == 0u)
                    ++result->tex_empty_strings;
                if (stronghold_tex_record_has_cyrillic(&record, text)) {
                    ++result->tex_cyrillic_strings;
                    if (result->tex_preview[0] == '\0') {
                        (void)stronghold_tex_record_to_utf8(
                            &record, text, result->tex_preview,
                            sizeof(result->tex_preview), NULL);
                    }
                }
            }
        }

        if (valid && result->tex_preview[0] == '\0') {
            for (uint16_t section = 0u;
                 section < STRONGHOLD_TEX_FILE_SECTION_COUNT &&
                 result->tex_preview[0] == '\0';
                 ++section) {
                for (uint32_t index = 0u;
                     index < file.sections[section].record_count;
                     ++index) {
                    if (stronghold_tex_get_record(
                            &file, section, index, &record, &text) &&
                        record.code_units != 0u) {
                        (void)stronghold_tex_record_to_utf8(
                            &record, text, result->tex_preview,
                            sizeof(result->tex_preview), NULL);
                        break;
                    }
                }
            }
        }
    }

    result->russian_ui_text_found =
        valid && result->tex_cyrillic_strings != 0u;
    stronghold_tex_close(&file);
    free(bytes);
    return valid;
}

StrongholdAssetProbe stronghold_asset_probe(void)
{
    static const char *const required_dirs[] = {
        "gm", "gfx", "gfx8", "fx", "maps", "help"
    };
    StrongholdAssetProbe result = {0};
    char path[96];

    result.data_dir_found = directory_exists("game:/data");
    if (result.data_dir_found) {
        result.mlb_found = file_exists("game:/data/stronghold.mlb");
        result.tex_found = file_exists("game:/data/sh.tex");
        result.binks_found = directory_exists("game:/data/binks");

        for (size_t index = 0u;
             index < sizeof(required_dirs) / sizeof(required_dirs[0]);
             ++index) {
            const int written = snprintf(
                path, sizeof(path), "game:/data/%s", required_dirs[index]);
            if (written > 0 && (size_t)written < sizeof(path) &&
                directory_exists(path))
                ++result.core_dirs_found;
        }
    }

    if (result.mlb_found)
        result.mlb_valid = parse_mlb(&result);
    if (result.tex_found)
        result.tex_valid = parse_tex(&result);

    result.ready = result.data_dir_found &&
                   result.mlb_valid &&
                   result.tex_valid &&
                   result.core_dirs_found ==
                       (uint32_t)(sizeof(required_dirs) / sizeof(required_dirs[0]));
    return result;
}
