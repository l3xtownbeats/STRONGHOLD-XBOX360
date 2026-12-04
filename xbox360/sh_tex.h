#ifndef STRONGHOLD_SH_TEX_H
#define STRONGHOLD_SH_TEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_SH_TEX_HEADER_BYTES = 1000,
    STRONGHOLD_SH_TEX_OFFSET_COUNT = 250,
    STRONGHOLD_SH_TEX_SECTION_COUNT = 250,
    STRONGHOLD_SH_TEX_MAX_FILE_BYTES = 8 * 1024 * 1024
};

typedef struct {
    const uint8_t *file_data;
    size_t file_size;
    uint32_t section_offsets[STRONGHOLD_SH_TEX_OFFSET_COUNT];
    uint32_t section_first_string[STRONGHOLD_SH_TEX_SECTION_COUNT];
    uint32_t section_string_count[STRONGHOLD_SH_TEX_SECTION_COUNT];
    uint32_t *string_offsets;
    uint32_t total_string_count;
    uint32_t nonempty_string_count;
} StrongholdShTex;

/*
 * Opens the original Stronghold 2001 sh.tex table in memory.
 * Offsets are 32-bit little-endian UTF-16 code-unit offsets from byte 1000.
 * Each string is NUL-terminated and the following two bytes are a record pad.
 * The 250th offset starts the final section, whose end is the file size.
 * The source buffer remains caller-owned and must outlive the parsed table.
 */
bool stronghold_sh_tex_init(
    StrongholdShTex *table, const uint8_t *file_data, size_t file_size);

/* Releases the parsed offset index; the caller still owns file_data. */
void stronghold_sh_tex_destroy(StrongholdShTex *table);

/*
 * Returns section/index as UTF-8. Empty strings are valid entries. On failure,
 * output is cleared when capacity is nonzero. codepoints_out may be NULL.
 */
bool stronghold_sh_tex_get_utf8(
    const StrongholdShTex *table,
    uint32_t section,
    uint32_t index,
    char *output,
    size_t output_capacity,
    uint32_t *codepoints_out);

#endif
