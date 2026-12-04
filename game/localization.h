#ifndef STRONGHOLD_LOCALIZATION_H
#define STRONGHOLD_LOCALIZATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mlb_reader.h"
#include "tex_reader.h"

typedef enum {
    STRONGHOLD_LOCALIZATION_OK = 0,
    STRONGHOLD_LOCALIZATION_INVALID_ARGUMENT,
    STRONGHOLD_LOCALIZATION_TEX_INVALID,
    STRONGHOLD_LOCALIZATION_MLB_INVALID
} StrongholdLocalizationStatus;

/*
 * A parsed localization view. File buffers remain caller-owned and must
 * outlive this object. The TEX index is owned by this object and released by
 * stronghold_localization_close().
 */
typedef struct {
    const uint8_t *tex_bytes;
    size_t tex_byte_count;
    StrongholdTexFile tex;
    const uint8_t *mlb_bytes;
    size_t mlb_byte_count;
    StrongholdMlbFile mlb;
    bool has_tex;
    bool has_mlb;
} StrongholdLocalization;

typedef struct {
    uint32_t tex_records;
    uint32_t tex_nonempty_records;
    uint32_t tex_empty_records;
    uint32_t tex_cyrillic_records;
    uint32_t tex_non_cyrillic_records;
    uint32_t tex_sections_with_text;
    uint32_t tex_sections_with_cyrillic;
    uint32_t mlb_records;
    uint32_t mlb_nonempty_records;
    uint32_t mlb_empty_records;
    uint32_t mlb_cyrillic_records;
    uint32_t mlb_non_cyrillic_records;
} StrongholdLocalizationAudit;

/*
 * Parses either or both source tables. At least one non-empty file buffer is
 * required. This function does not alter or copy either input.
 */
StrongholdLocalizationStatus stronghold_localization_open(
    const uint8_t *tex_bytes,
    size_t tex_byte_count,
    const uint8_t *mlb_bytes,
    size_t mlb_byte_count,
    StrongholdLocalization *localization);

void stronghold_localization_close(StrongholdLocalization *localization);

/* Returns one sh.tex string addressed by its physical section and record. */
bool stronghold_localization_get_tex_utf8(
    const StrongholdLocalization *localization,
    uint16_t section,
    uint32_t index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

/* Returns the first non-empty Russian string in a section, if one exists. */
bool stronghold_localization_get_first_russian_tex_utf8(
    const StrongholdLocalization *localization,
    uint16_t section,
    char *output,
    size_t output_capacity,
    size_t *record_index);

/* Searches from start_index in direction +/-1, wrapping within one section. */
bool stronghold_localization_find_russian_tex_utf8(
    const StrongholdLocalization *localization,
    uint16_t section,
    uint32_t start_index,
    int32_t direction,
    char *output,
    size_t output_capacity,
    uint32_t *record_index);

/* Returns one MLB string addressed by its validated physical record index. */
bool stronghold_localization_get_mlb_utf8(
    const StrongholdLocalization *localization,
    uint32_t record_index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

/* Returns the first non-empty Russian MLB record that fits the output buffer. */
bool stronghold_localization_get_first_russian_mlb_utf8(
    const StrongholdLocalization *localization,
    char *output,
    size_t output_capacity,
    uint32_t *record_index);

/* Finds a Russian MLB record in direction +/-1; output may be a UTF-8-safe preview. */
bool stronghold_localization_find_russian_mlb_utf8(
    const StrongholdLocalization *localization,
    uint32_t start_index,
    int32_t direction,
    char *output,
    size_t output_capacity,
    uint32_t *record_index);

/* Counts source-table coverage without making an unsupported translation claim. */
bool stronghold_localization_audit(
    const StrongholdLocalization *localization,
    StrongholdLocalizationAudit *audit);

#endif
