#include "map_directory.h"
#include "map_tiles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_MAP_FILE_BYTES = 64 * 1024 * 1024,
    MAX_SECTION_BYTES = 8 * 1024 * 1024,
    SECTION_COUNT = 23,
    PATH_BUFFER_BYTES = 1024
};

typedef struct {
    uint32_t id;
    uint8_t width;
    uint8_t *baseline;
    uint8_t *candidate;
    size_t baseline_size;
    size_t candidate_size;
    bool baseline_present;
    bool candidate_present;
    bool baseline_valid;
    bool candidate_valid;
    uint32_t changed_tiles;
    uint64_t changed_bytes;
} SectionDiff;

/*
 * SH1 tile-section candidates with widths checked against the repository's
 * section-size audit and the Sourcehold map-section reference. The semantic
 * descriptions are intentionally not encoded here: this tool measures
 * controlled byte/value changes and does not infer a section's meaning.
 */
static const struct {
    uint32_t id;
    uint8_t width;
} SECTION_SPECS[SECTION_COUNT] = {
    { 1001u, 2u }, { 1002u, 2u }, { 1003u, 4u }, { 1004u, 2u },
    { 1005u, 1u }, { 1006u, 1u }, { 1007u, 2u }, { 1008u, 2u },
    { 1009u, 2u }, { 1010u, 2u }, { 1012u, 2u }, { 1020u, 1u },
    { 1021u, 2u }, { 1026u, 2u }, { 1028u, 1u }, { 1029u, 1u },
    { 1030u, 1u }, { 1033u, 2u }, { 1036u, 2u }, { 1037u, 1u },
    { 1043u, 1u }, { 1045u, 1u }, { 1049u, 1u }
};

typedef struct {
    uint8_t *data;
    size_t size;
} MapFile;

static uint8_t *read_file(const char *path, size_t *size)
{
    *size = 0u;
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return NULL;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }

    const long length = ftell(file);
    if (length <= 0 || (unsigned long)length > MAX_MAP_FILE_BYTES ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    uint8_t *data = (uint8_t *)malloc((size_t)length);
    if (data == NULL) {
        fclose(file);
        return NULL;
    }

    if (fread(data, 1u, (size_t)length, file) != (size_t)length) {
        free(data);
        fclose(file);
        return NULL;
    }

    fclose(file);
    *size = (size_t)length;
    return data;
}

static uint32_t read_value_le(const uint8_t *data, size_t offset, uint8_t width)
{
    uint32_t value = 0u;
    for (uint8_t byte = 0u; byte < width; ++byte)
        value |= (uint32_t)data[offset + byte] << (8u * byte);
    return value;
}

static const StrongholdMapSectionInfo *find_section(
    const StrongholdMapDirectory *directory,
    uint32_t section_id)
{
    for (uint32_t i = 0u; i < directory->section_count; ++i) {
        if (directory->sections[i].id == section_id)
            return &directory->sections[i];
    }
    return NULL;
}

static bool load_map_section(
    const MapFile *map,
    const StrongholdMapContainer *container,
    uint32_t section_id,
    uint8_t expected_width,
    uint8_t **decoded,
    size_t *decoded_size,
    bool *present)
{
    *decoded = NULL;
    *decoded_size = 0u;
    *present = false;

    const StrongholdMapSectionInfo *entry =
        find_section(&container->directory, section_id);
    if (entry == NULL)
        return true;

    *present = true;
    const size_t expected_size =
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * expected_width;
    if (entry->uncompressed_size != expected_size ||
        entry->uncompressed_size > MAX_SECTION_BYTES)
        return true;

    uint8_t *buffer = (uint8_t *)malloc(expected_size);
    if (buffer == NULL)
        return false;

    bool crc_matches = false;
    size_t output_size = 0u;
    if (!stronghold_map_directory_decode_section(
            map->data, map->size, container->directory_offset,
            &container->directory, section_id,
            buffer, expected_size, &output_size, &crc_matches) ||
        output_size != expected_size) {
        free(buffer);
        return true;
    }

    *decoded = buffer;
    *decoded_size = output_size;
    return true;
}

static bool initialize_diffs(
    const MapFile *baseline,
    const StrongholdMapContainer *baseline_container,
    const MapFile *candidate,
    const StrongholdMapContainer *candidate_container,
    SectionDiff diffs[SECTION_COUNT])
{
    for (size_t i = 0u; i < SECTION_COUNT; ++i) {
        SectionDiff *diff = &diffs[i];
        memset(diff, 0, sizeof(*diff));
        diff->id = SECTION_SPECS[i].id;
        diff->width = SECTION_SPECS[i].width;

        if (!load_map_section(
                baseline, baseline_container, diff->id, diff->width,
                &diff->baseline, &diff->baseline_size,
                &diff->baseline_present) ||
            !load_map_section(
                candidate, candidate_container, diff->id, diff->width,
                &diff->candidate, &diff->candidate_size,
                &diff->candidate_present))
            return false;

        diff->baseline_valid = diff->baseline != NULL;
        diff->candidate_valid = diff->candidate != NULL;
    }
    return true;
}

static void free_diffs(SectionDiff diffs[SECTION_COUNT])
{
    for (size_t i = 0u; i < SECTION_COUNT; ++i) {
        free(diffs[i].baseline);
        free(diffs[i].candidate);
        diffs[i].baseline = NULL;
        diffs[i].candidate = NULL;
    }
}

static bool is_comparable(const SectionDiff *diff)
{
    return diff->baseline_valid && diff->candidate_valid &&
           diff->baseline_size ==
               (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * diff->width &&
           diff->candidate_size ==
               (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * diff->width;
}

static void calculate_section_diffs(SectionDiff diffs[SECTION_COUNT])
{
    for (size_t section = 0u; section < SECTION_COUNT; ++section) {
        SectionDiff *diff = &diffs[section];
        if (!is_comparable(diff))
            continue;

        for (uint32_t tile = 0u;
             tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
            const size_t offset = (size_t)tile * diff->width;
            const uint32_t before =
                read_value_le(diff->baseline, offset, diff->width);
            const uint32_t after =
                read_value_le(diff->candidate, offset, diff->width);

            if (before == after)
                continue;

            ++diff->changed_tiles;
            for (uint8_t byte = 0u; byte < diff->width; ++byte) {
                if (diff->baseline[offset + byte] !=
                    diff->candidate[offset + byte])
                    ++diff->changed_bytes;
            }
        }
    }
}

static const char *section_status(const SectionDiff *diff)
{
    if (!diff->baseline_present && !diff->candidate_present)
        return "MISSING_BOTH";
    if (!diff->baseline_present)
        return "MISSING_BASELINE";
    if (!diff->candidate_present)
        return "MISSING_CANDIDATE";
    if (!diff->baseline_valid || !diff->candidate_valid)
        return "DECODE_OR_SIZE_MISMATCH";
    return "COMPARED";
}

static bool write_section_summary(
    const char *path,
    const SectionDiff diffs[SECTION_COUNT])
{
    FILE *file = fopen(path, "wb");
    if (file == NULL)
        return false;

    fputs("section_id,element_width,baseline_present,candidate_present,"
          "baseline_unpacked_bytes,candidate_unpacked_bytes,changed_tiles,"
          "changed_bytes,status\n", file);

    for (size_t i = 0u; i < SECTION_COUNT; ++i) {
        const SectionDiff *diff = &diffs[i];
        fprintf(file, "%u,%u,%u,%u,%zu,%zu,%u,%llu,%s\n",
                (unsigned)diff->id, (unsigned)diff->width,
                diff->baseline_present ? 1u : 0u,
                diff->candidate_present ? 1u : 0u,
                diff->baseline_size, diff->candidate_size,
                (unsigned)diff->changed_tiles,
                (unsigned long long)diff->changed_bytes,
                section_status(diff));
    }

    const bool ok = ferror(file) == 0;
    if (fclose(file) != 0)
        return false;
    return ok;
}

static bool has_focus_change(const SectionDiff diffs[SECTION_COUNT],
                             uint32_t tile)
{
    const SectionDiff *s1036 = &diffs[18];
    const SectionDiff *s1037 = &diffs[19];

    if (is_comparable(s1036)) {
        const size_t offset = (size_t)tile * s1036->width;
        if (read_value_le(s1036->baseline, offset, s1036->width) !=
            read_value_le(s1036->candidate, offset, s1036->width))
            return true;
    }

    if (is_comparable(s1037)) {
        const size_t offset = (size_t)tile * s1037->width;
        if (read_value_le(s1037->baseline, offset, s1037->width) !=
            read_value_le(s1037->candidate, offset, s1037->width))
            return true;
    }

    return false;
}

static bool has_any_change(const SectionDiff diffs[SECTION_COUNT],
                           uint32_t tile)
{
    for (size_t section = 0u; section < SECTION_COUNT; ++section) {
        const SectionDiff *diff = &diffs[section];
        if (!is_comparable(diff))
            continue;

        const size_t offset = (size_t)tile * diff->width;
        if (read_value_le(diff->baseline, offset, diff->width) !=
            read_value_le(diff->candidate, offset, diff->width))
            return true;
    }
    return false;
}

static void write_change_header(FILE *file)
{
    fputs("serialized_index,serialized_row,serialized_column,screen_x,screen_y,"
          "changed_sections,focus_1036_1037\n", file);
    for (size_t i = 0u; i < SECTION_COUNT; ++i) {
        fprintf(file, "section_%u_baseline,section_%u_candidate",
                (unsigned)SECTION_SPECS[i].id,
                (unsigned)SECTION_SPECS[i].id);
        fputc(i + 1u == SECTION_COUNT ? '\n' : ',', file);
    }
}

static void write_value_pair(
    FILE *file,
    const SectionDiff *diff,
    uint32_t tile)
{
    if (!is_comparable(diff)) {
        fputs("NA,NA", file);
        return;
    }

    const size_t offset = (size_t)tile * diff->width;
    const uint32_t before =
        read_value_le(diff->baseline, offset, diff->width);
    const uint32_t after =
        read_value_le(diff->candidate, offset, diff->width);
    fprintf(file, "%u,%u", (unsigned)before, (unsigned)after);
}

static bool write_change_rows(
    FILE *file,
    const SectionDiff diffs[SECTION_COUNT],
    bool focus_only,
    uint32_t *row_count)
{
    *row_count = 0u;
    write_change_header(file);

    for (uint32_t tile = 0u;
         tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        const bool any_change = has_any_change(diffs, tile);
        const bool focus_change = has_focus_change(diffs, tile);
        if (!any_change || (focus_only && !focus_change))
            continue;

        StrongholdMapTilePosition position = { 0 };
        if (!stronghold_map_tile_position(tile, &position))
            return false;

        char changed_ids[256];
        size_t used = 0u;
        changed_ids[0] = '\0';
        for (size_t section = 0u; section < SECTION_COUNT; ++section) {
            const SectionDiff *diff = &diffs[section];
            if (!is_comparable(diff))
                continue;
            const size_t offset = (size_t)tile * diff->width;
            const uint32_t before =
                read_value_le(diff->baseline, offset, diff->width);
            const uint32_t after =
                read_value_le(diff->candidate, offset, diff->width);
            if (before == after)
                continue;

            const int written = snprintf(
                changed_ids + used, sizeof(changed_ids) - used,
                "%s%u", used == 0u ? "" : ";", (unsigned)diff->id);
            if (written < 0 ||
                (size_t)written >= sizeof(changed_ids) - used)
                return false;
            used += (size_t)written;
        }

        fprintf(file, "%u,%u,%u,%u,%u,%s,%u",
                (unsigned)tile,
                (unsigned)position.serialized_row,
                (unsigned)position.serialized_column,
                (unsigned)position.screen_x,
                (unsigned)position.screen_y,
                changed_ids,
                focus_change ? 1u : 0u);
        for (size_t section = 0u; section < SECTION_COUNT; ++section) {
            fputc(',', file);
            write_value_pair(file, &diffs[section], tile);
        }
        fputc('\n', file);
        ++*row_count;
    }

    return ferror(file) == 0;
}

static bool output_path(char buffer[PATH_BUFFER_BYTES],
                        const char *prefix,
                        const char *suffix)
{
    const int written = snprintf(buffer, PATH_BUFFER_BYTES, "%s%s",
                                 prefix, suffix);
    return written >= 0 && (size_t)written < PATH_BUFFER_BYTES;
}

static int run_pair_diff(const char *baseline_path,
                         const char *candidate_path,
                         const char *output_prefix)
{
    MapFile baseline = { 0 };
    MapFile candidate = { 0 };
    StrongholdMapContainer baseline_container = { 0 };
    StrongholdMapContainer candidate_container = { 0 };
    SectionDiff diffs[SECTION_COUNT];
    memset(diffs, 0, sizeof(diffs));

    int result = 1;
    char summary_path[PATH_BUFFER_BYTES];
    char changed_path[PATH_BUFFER_BYTES];
    char focus_path[PATH_BUFFER_BYTES];

    baseline.data = read_file(baseline_path, &baseline.size);
    candidate.data = read_file(candidate_path, &candidate.size);
    if (baseline.data == NULL || candidate.data == NULL) {
        fprintf(stderr, "FAIL: cannot read both MAP inputs (64 MiB cap)\n");
        goto cleanup;
    }

    if (!stronghold_map_container_parse(
            baseline.data, baseline.size, &baseline_container)) {
        fprintf(stderr, "FAIL: baseline MAP container parse: %s\n",
                baseline_path);
        goto cleanup;
    }
    if (!stronghold_map_container_parse(
            candidate.data, candidate.size, &candidate_container)) {
        fprintf(stderr, "FAIL: candidate MAP container parse: %s\n",
                candidate_path);
        goto cleanup;
    }

    if (!initialize_diffs(
            &baseline, &baseline_container,
            &candidate, &candidate_container, diffs)) {
        fprintf(stderr, "FAIL: cannot allocate section buffers\n");
        goto cleanup;
    }
    calculate_section_diffs(diffs);

    if (!output_path(summary_path, output_prefix, ".sections.csv") ||
        !output_path(changed_path, output_prefix, ".changed.csv") ||
        !output_path(focus_path, output_prefix, ".focus.csv")) {
        fprintf(stderr, "FAIL: output path exceeds %u bytes\n",
                (unsigned)PATH_BUFFER_BYTES);
        goto cleanup;
    }

    if (!write_section_summary(summary_path, diffs)) {
        fprintf(stderr, "FAIL: cannot write %s\n", summary_path);
        goto cleanup;
    }

    FILE *changed_file = fopen(changed_path, "wb");
    if (changed_file == NULL) {
        fprintf(stderr, "FAIL: cannot write %s\n", changed_path);
        goto cleanup;
    }
    uint32_t changed_rows = 0u;
    const bool changed_ok =
        write_change_rows(changed_file, diffs, false, &changed_rows);
    const bool changed_close_ok = fclose(changed_file) == 0;
    if (!changed_ok || !changed_close_ok) {
        fprintf(stderr, "FAIL: writing %s\n", changed_path);
        goto cleanup;
    }

    FILE *focus_file = fopen(focus_path, "wb");
    if (focus_file == NULL) {
        fprintf(stderr, "FAIL: cannot write %s\n", focus_path);
        goto cleanup;
    }
    uint32_t focus_rows = 0u;
    const bool focus_ok =
        write_change_rows(focus_file, diffs, true, &focus_rows);
    const bool focus_close_ok = fclose(focus_file) == 0;
    if (!focus_ok || !focus_close_ok) {
        fprintf(stderr, "FAIL: writing %s\n", focus_path);
        goto cleanup;
    }

    uint32_t comparable_sections = 0u;
    for (size_t i = 0u; i < SECTION_COUNT; ++i) {
        if (is_comparable(&diffs[i]))
            ++comparable_sections;
    }

    printf("PAIR_DIFF_SUMMARY_V1,comparable_sections=%u,changed_tiles=%u,"
           "focus_1036_1037_tiles=%u\n",
           (unsigned)comparable_sections,
           (unsigned)changed_rows,
           (unsigned)focus_rows);
    printf("PAIR_DIFF_OUTPUTS,sections=%s,changed=%s,focus=%s\n",
           summary_path, changed_path, focus_path);
    result = comparable_sections == 0u ? 2 : 0;

cleanup:
    free_diffs(diffs);
    free(baseline.data);
    free(candidate.data);
    return result;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr,
                "Usage: %s BASELINE.map CANDIDATE.map OUTPUT_PREFIX\n"
                "Writes OUTPUT_PREFIX.sections.csv, .changed.csv and .focus.csv.\n"
                "The focus report contains only cells changed in section 1036 or 1037.\n",
                argv[0]);
        return 2;
    }

    return run_pair_diff(argv[1], argv[2], argv[3]);
}
