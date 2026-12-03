#include "map_directory.h"
#include "map_tiles.h"
#include "gm1_decode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_MAP_FILE_BYTES = 64 * 1024 * 1024,
    MAX_SECTION_BYTES = 8 * 1024 * 1024
};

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

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void dump_container_header(const uint8_t *p, size_t n)
{
    if (n < 20u) return;
    const uint32_t preview = rd32(p + 4u);
    printf("  header magic=%08x preview_size=%u preview_raw=%u preview_comp=%u preview_crc=%08x\n",
           rd32(p), preview, rd32(p + 8u), rd32(p + 12u), rd32(p + 16u));
    size_t at = 8u + preview;
    if (at > n || n - at < 24u) { printf("  desc offset out of range: %zu\n", at); return; }
    printf("  desc@%zu size=%u flags=%u index=%u raw=%u comp=%u crc=%08x\n",
           at, rd32(p+at), rd32(p+at+4u), rd32(p+at+8u),
           rd32(p+at+12u), rd32(p+at+16u), rd32(p+at+20u));
    uint32_t comp=rd32(p+at+16u);
    at += 24u + (size_t)comp;
    for (unsigned i=0;i<4u;i++) {
        if (at > n || n-at < 4u) { printf("  U%u length prefix out of range at %zu\n",i+1u,at); return; }
        uint32_t z=rd32(p+at);
        printf("  U%u@%zu len=%u\n",i+1u,at,z);
        if ((size_t)z > n-at-4u) { printf("  U%u payload out of range\n",i+1u); return; }
        at += 4u+(size_t)z;
    }
    if (at <= n && n-at >= 8u)
        printf("  reserved@%zu=%08x directory@%zu size=%u data=%u count=%u\n",
               at,rd32(p+at),at+4u,rd32(p+at+4u),rd32(p+at+8u),rd32(p+at+12u));
}

static bool print_u16_layer_stats(
    uint32_t section_id,
    const StrongholdMapTileLayer *layer)
{
    uint8_t seen[8192] = { 0 };
    uint32_t low_counts[16] = { 0 };
    uint32_t minimum = UINT32_MAX;
    uint32_t maximum = 0u;
    uint32_t unique = 0u;
    uint32_t zeros = 0u;

    if (layer == NULL || layer->element_width != 2u)
        return false;

    for (uint32_t tile = 0; tile < layer->element_count; ++tile) {
        uint32_t value = 0u;
        if (!stronghold_map_tile_layer_get(layer, tile, &value) ||
            value > UINT16_MAX)
            return false;

        if (value < minimum)
            minimum = value;
        if (value > maximum)
            maximum = value;
        if (value == 0u)
            ++zeros;
        if (value < 16u)
            ++low_counts[value];

        const uint32_t bucket = value >> 3;
        const uint8_t mask = (uint8_t)(1u << (value & 7u));
        if ((seen[bucket] & mask) == 0u) {
            seen[bucket] |= mask;
            ++unique;
        }
    }

    printf("  section %u u16 distribution: min=%u max=%u unique=%u zero=%u low=",
           (unsigned)section_id,
           (unsigned)minimum,
           (unsigned)maximum,
           (unsigned)unique,
           (unsigned)zeros);
    for (uint32_t value = 0; value < 16u; ++value)
        printf("%s%u:%u", value == 0u ? "" : ",",
               (unsigned)value, (unsigned)low_counts[value]);
    putchar('\n');
    return true;
}

static bool print_u8_layer_stats(
    uint32_t section_id,
    const StrongholdMapTileLayer *layer)
{
    uint8_t seen[32] = { 0 };
    uint32_t low_counts[16] = { 0 };
    uint32_t bit_counts[8] = { 0 };
    uint32_t minimum = UINT8_MAX;
    uint32_t maximum = 0u;
    uint32_t unique = 0u;
    uint32_t zeros = 0u;
    uint32_t bit_or = 0u;
    uint32_t bit_and = UINT8_MAX;

    if (layer == NULL || layer->element_width != 1u)
        return false;

    for (uint32_t tile = 0; tile < layer->element_count; ++tile) {
        uint32_t value = 0u;
        if (!stronghold_map_tile_layer_get(layer, tile, &value) ||
            value > UINT8_MAX)
            return false;

        if (value < minimum)
            minimum = value;
        if (value > maximum)
            maximum = value;
        if (value == 0u)
            ++zeros;
        if (value < 16u)
            ++low_counts[value];

        bit_or |= value;
        bit_and &= value;
        for (uint32_t bit = 0; bit < 8u; ++bit) {
            if ((value & (1u << bit)) != 0u)
                ++bit_counts[bit];
        }

        const uint32_t bucket = value >> 3;
        const uint8_t mask = (uint8_t)(1u << (value & 7u));
        if ((seen[bucket] & mask) == 0u) {
            seen[bucket] |= mask;
            ++unique;
        }
    }

    printf(
        "  section %u u8 distribution: min=%u max=%u unique=%u zero=%u "
        "bit_or=%02x bit_and=%02x bits=",
        (unsigned)section_id,
        (unsigned)minimum,
        (unsigned)maximum,
        (unsigned)unique,
        (unsigned)zeros,
        (unsigned)bit_or,
        (unsigned)bit_and);
    for (uint32_t bit = 0; bit < 8u; ++bit)
        printf("%s%u:%u", bit == 0u ? "" : ",",
               (unsigned)bit, (unsigned)bit_counts[bit]);
    printf(" low=");
    for (uint32_t value = 0; value < 16u; ++value)
        printf("%s%u:%u", value == 0u ? "" : ",",
               (unsigned)value, (unsigned)low_counts[value]);
    putchar('\n');
    return true;
}

static int print_terrain_relationship_stats(
    const StrongholdMapTileLayer *layer1036,
    const StrongholdMapTileLayer *layer1037)
{
    enum {
        MAP_COORDINATE_SIDE = 401,
        CLASS_COUNT = 256,
        U16_VALUE_COUNT = 65536,
        U16_BITSET_BYTES = U16_VALUE_COUNT / 8
    };

    uint32_t class_counts[CLASS_COUNT] = { 0 };
    uint8_t *class_seen = NULL;
    uint16_t class_unique_1036[CLASS_COUNT] = { 0 };
    uint32_t low_byte_counts[256] = { 0 };
    uint32_t high_byte_counts[256] = { 0 };
    uint8_t low_byte_seen[32] = { 0 };
    uint8_t high_byte_seen[32] = { 0 };
    uint32_t *index_by_position = NULL;
    uint32_t adjacency_total = 0u;
    uint32_t adjacency_equal = 0u;
    uint32_t class_total = 0u;
    uint32_t class_value_count = 0u;
    uint32_t low_unique = 0u;
    uint32_t high_unique = 0u;
    uint8_t le_index_seen[64] = { 0 };
    uint8_t be_index_seen[64] = { 0 };
    uint32_t le_index_count = 0u;
    uint32_t be_index_count = 0u;
    uint32_t le_index_unique = 0u;
    uint32_t be_index_unique = 0u;
    uint32_t be_unique_all = 0u;
    uint8_t be_seen_all[8192] = { 0 };

    if (layer1036 == NULL || layer1037 == NULL ||
        layer1036->element_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT ||
        layer1037->element_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT ||
        layer1036->element_width != 2u || layer1037->element_width != 1u)
        return 1;

    const size_t position_count =
        (size_t)MAP_COORDINATE_SIDE * MAP_COORDINATE_SIDE;
    index_by_position = (uint32_t *)malloc(
        position_count * sizeof(*index_by_position));
    class_seen = (uint8_t *)calloc(
        (size_t)CLASS_COUNT, (size_t)U16_BITSET_BYTES);
    if (index_by_position == NULL || class_seen == NULL) {
        free(index_by_position);
        free(class_seen);
        return 1;
    }
    for (size_t i = 0; i < position_count; ++i)
        index_by_position[i] = UINT32_MAX;

    for (uint32_t tile = 0; tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        uint32_t value1036 = 0u;
        uint32_t value1037 = 0u;
        StrongholdMapTilePosition position = { 0 };
        if (!stronghold_map_tile_layer_get(layer1036, tile, &value1036) ||
            !stronghold_map_tile_layer_get(layer1037, tile, &value1037) ||
            value1036 > UINT16_MAX || value1037 > UINT8_MAX ||
            !stronghold_map_tile_position(tile, &position)) {
            free(index_by_position);
            free(class_seen);
            return 1;
        }

        const size_t coordinate =
            (size_t)position.screen_y * MAP_COORDINATE_SIDE +
            position.screen_x;
        if (coordinate >= position_count ||
            index_by_position[coordinate] != UINT32_MAX) {
            free(index_by_position);
            free(class_seen);
            return 1;
        }
        index_by_position[coordinate] = tile;

        if (class_counts[value1037] == 0u)
            ++class_value_count;
        ++class_counts[value1037];
        ++class_total;

        const uint8_t low = (uint8_t)value1036;
        const uint8_t high = (uint8_t)(value1036 >> 8);
        const uint32_t value_be =
            ((uint32_t)layer1036->data[(size_t)tile * 2u] << 8) |
            (uint32_t)layer1036->data[(size_t)tile * 2u + 1u];
        if (value1036 < 512u) {
            ++le_index_count;
            const uint8_t mask = (uint8_t)(1u << (value1036 & 7u));
            if ((le_index_seen[value1036 >> 3] & mask) == 0u) {
                le_index_seen[value1036 >> 3] |= mask;
                ++le_index_unique;
            }
        }
        if (value_be < 512u) {
            ++be_index_count;
            const uint8_t mask = (uint8_t)(1u << (value_be & 7u));
            if ((be_index_seen[value_be >> 3] & mask) == 0u) {
                be_index_seen[value_be >> 3] |= mask;
                ++be_index_unique;
            }
        }
        const uint32_t be_bucket = value_be >> 3;
        const uint8_t be_mask = (uint8_t)(1u << (value_be & 7u));
        if ((be_seen_all[be_bucket] & be_mask) == 0u) {
            be_seen_all[be_bucket] |= be_mask;
            ++be_unique_all;
        }
        ++low_byte_counts[low];
        ++high_byte_counts[high];
        const uint8_t low_mask = (uint8_t)(1u << (low & 7u));
        const uint8_t high_mask = (uint8_t)(1u << (high & 7u));
        if ((low_byte_seen[low >> 3] & low_mask) == 0u) {
            low_byte_seen[low >> 3] |= low_mask;
            ++low_unique;
        }
        if ((high_byte_seen[high >> 3] & high_mask) == 0u) {
            high_byte_seen[high >> 3] |= high_mask;
            ++high_unique;
        }

        const uint8_t value_mask =
            (uint8_t)(1u << (value1036 & 7u));
        uint8_t *class_bits =
            class_seen + (size_t)value1037 * U16_BITSET_BYTES;
        const size_t value_byte = (size_t)value1036 >> 3;
        if ((class_bits[value_byte] & value_mask) == 0u) {
            class_bits[value_byte] |= value_mask;
            ++class_unique_1036[value1037];
        }
    }

    for (uint32_t tile = 0; tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        StrongholdMapTilePosition position = { 0 };
        uint32_t current_class = 0u;
        if (!stronghold_map_tile_position(tile, &position) ||
            !stronghold_map_tile_layer_get(layer1037, tile, &current_class)) {
            free(index_by_position);
            free(class_seen);
            return 1;
        }

        const int32_t x = (int32_t)position.screen_x;
        const int32_t y = (int32_t)position.screen_y;
        const int32_t neighbor_x[2] = { x + 1, x + 1 };
        const int32_t neighbor_y[2] = { y + 1, y - 1 };
        for (size_t direction = 0; direction < 2u; ++direction) {
            if (neighbor_x[direction] < 0 ||
                neighbor_y[direction] < 0 ||
                neighbor_x[direction] >= MAP_COORDINATE_SIDE ||
                neighbor_y[direction] >= MAP_COORDINATE_SIDE)
                continue;

            const size_t neighbor_coordinate =
                (size_t)neighbor_y[direction] * MAP_COORDINATE_SIDE +
                (size_t)neighbor_x[direction];
            const uint32_t neighbor =
                index_by_position[neighbor_coordinate];
            if (neighbor == UINT32_MAX)
                continue;

            uint32_t neighbor_class = 0u;
            if (!stronghold_map_tile_layer_get(
                    layer1037, neighbor, &neighbor_class)) {
                free(index_by_position);
                free(class_seen);
                return 1;
            }
            ++adjacency_total;
            if (neighbor_class == current_class)
                ++adjacency_equal;
        }
    }
    free(index_by_position);

    printf(
        "  1037 lattice-diagonal adjacency: equal=%u total=%u ratio=%.2f%% "
        "distinct_classes=%u values=%u\n",
        (unsigned)adjacency_equal,
        (unsigned)adjacency_total,
        adjacency_total == 0u ? 0.0 :
            (100.0 * (double)adjacency_equal / (double)adjacency_total),
        (unsigned)class_value_count,
        (unsigned)class_total);
    printf(
        "  1036 index candidates: LE_count_lt512=%u LE_unique_lt512=%u "
        "BE_count_lt512=%u BE_unique_lt512=%u BE_unique_all=%u\n",
        (unsigned)le_index_count, (unsigned)le_index_unique,
        (unsigned)be_index_count, (unsigned)be_index_unique,
        (unsigned)be_unique_all);
    printf(
        "  1036 bytes: low_unique=%u high_unique=%u "
        "low0=%u low1=%u low2=%u low255=%u "
        "high0=%u high1=%u high2=%u high255=%u\n",
        (unsigned)low_unique,
        (unsigned)high_unique,
        (unsigned)low_byte_counts[0],
        (unsigned)low_byte_counts[1],
        (unsigned)low_byte_counts[2],
        (unsigned)low_byte_counts[255],
        (unsigned)high_byte_counts[0],
        (unsigned)high_byte_counts[1],
        (unsigned)high_byte_counts[2],
        (unsigned)high_byte_counts[255]);

    printf("  1037 classes / 1036 unique values (LE; values<512):");
    for (uint32_t value = 0; value < CLASS_COUNT; ++value) {
        if (class_counts[value] != 0u) {
            uint32_t in_range_unique = 0u;
            const uint8_t *bits = class_seen + (size_t)value * U16_BITSET_BYTES;
            for (uint32_t v = 0; v < 512u; ++v) {
                if ((bits[v >> 3] & (uint8_t)(1u << (v & 7u))) != 0u)
                    ++in_range_unique;
            }
            printf(" %u:%u/%u/%u",
                   (unsigned)value,
                   (unsigned)class_counts[value],
                   (unsigned)class_unique_1036[value],
                   (unsigned)in_range_unique);
        }
    }
    putchar('\n');

    printf("  1036 low-byte top:");
    for (uint32_t rank = 0; rank < 8u; ++rank) {
        uint32_t best_value = 0u;
        for (uint32_t value = 1u; value < 256u; ++value) {
            if (low_byte_counts[value] > low_byte_counts[best_value])
                best_value = value;
        }
        printf(" %u:%u", (unsigned)best_value,
               (unsigned)low_byte_counts[best_value]);
        low_byte_counts[best_value] = 0u;
    }
    printf("\n  1036 high-byte top:");
    for (uint32_t rank = 0; rank < 8u; ++rank) {
        uint32_t best_value = 0u;
        for (uint32_t value = 1u; value < 256u; ++value) {
            if (high_byte_counts[value] > high_byte_counts[best_value])
                best_value = value;
        }
        printf(" %u:%u", (unsigned)best_value,
               (unsigned)high_byte_counts[best_value]);
        high_byte_counts[best_value] = 0u;
    }
    putchar('\n');
    return 0;
}

static int inspect_candidate_terrain_relationships(
    const uint8_t *file_data,
    size_t file_size,
    const StrongholdMapContainer *container)
{
    const StrongholdMapSectionInfo *entry1036 = NULL;
    const StrongholdMapSectionInfo *entry1037 = NULL;
    for (uint32_t i = 0; i < container->directory.section_count; ++i) {
        const StrongholdMapSectionInfo *entry =
            &container->directory.sections[i];
        if (entry->id == 1036u)
            entry1036 = entry;
        else if (entry->id == 1037u)
            entry1037 = entry;
    }
    if (entry1036 == NULL || entry1037 == NULL)
        return 0;
    if (entry1036->uncompressed_size > MAX_SECTION_BYTES ||
        entry1037->uncompressed_size > MAX_SECTION_BYTES)
        return 1;

    uint8_t *data1036 = (uint8_t *)malloc(
        (size_t)entry1036->uncompressed_size);
    uint8_t *data1037 = (uint8_t *)malloc(
        (size_t)entry1037->uncompressed_size);
    if (data1036 == NULL || data1037 == NULL) {
        free(data1036);
        free(data1037);
        return 1;
    }

    size_t size1036 = 0u;
    size_t size1037 = 0u;
    bool crc1036 = false;
    bool crc1037 = false;
    const bool decoded1036 = stronghold_map_directory_decode_section(
        file_data, file_size, container->directory_offset,
        &container->directory, 1036u, data1036,
        (size_t)entry1036->uncompressed_size, &size1036, &crc1036);
    const bool decoded1037 = stronghold_map_directory_decode_section(
        file_data, file_size, container->directory_offset,
        &container->directory, 1037u, data1037,
        (size_t)entry1037->uncompressed_size, &size1037, &crc1037);
    StrongholdMapTileLayer layer1036 = { 0 };
    StrongholdMapTileLayer layer1037 = { 0 };
    const bool typed1036 = decoded1036 && stronghold_map_tile_layer_init(
        data1036, size1036, 2u, &layer1036);
    const bool typed1037 = decoded1037 && stronghold_map_tile_layer_init(
        data1037, size1037, 1u, &layer1037);
    const int result = typed1036 && typed1037 ?
        print_terrain_relationship_stats(&layer1036, &layer1037) : 1;

    free(data1036);
    free(data1037);
    return result;
}

static int inspect_candidate_terrain_layers(
    const char *path,
    const uint8_t *file_data,
    size_t file_size,
    const StrongholdMapContainer *container)
{
    static const struct {
        uint32_t id;
        uint8_t width;
    } candidates[] = {
        { 1036u, 2u },
        { 1037u, 1u }
    };

    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        const StrongholdMapSectionInfo *entry = NULL;
        for (uint32_t j = 0; j < container->directory.section_count; ++j) {
            if (container->directory.sections[j].id == candidates[i].id) {
                entry = &container->directory.sections[j];
                break;
            }
        }
        if (entry == NULL) {
            printf("  candidate section %u: NOT PRESENT\n",
                   (unsigned)candidates[i].id);
            continue;
        }
        if (entry->uncompressed_size > MAX_SECTION_BYTES) {
            printf("  candidate section %u: SKIP output cap (%u bytes)\n",
                   (unsigned)entry->id, (unsigned)entry->uncompressed_size);
            return 1;
        }

        uint8_t *decoded = (uint8_t *)malloc((size_t)entry->uncompressed_size);
        if (decoded == NULL)
            return 1;

        size_t decoded_size = 0u;
        bool crc_matches = false;
        const bool ok = stronghold_map_directory_decode_section(
            file_data, file_size, container->directory_offset,
            &container->directory, entry->id,
            decoded, (size_t)entry->uncompressed_size,
            &decoded_size, &crc_matches);
        StrongholdMapTileLayer layer = { 0 };
        const bool typed = ok && stronghold_map_tile_layer_init(
            decoded, decoded_size, candidates[i].width, &layer);

        printf(
            "  candidate section %u: %s, stored=%u unpacked=%u width=%u crc=%s\n",
            (unsigned)entry->id,
            typed ? "PASS 80400 entries" :
                (ok ? "SIZE/TYPE MISMATCH" : "DECODE FAIL"),
            (unsigned)entry->stored_size,
            (unsigned)decoded_size,
            (unsigned)candidates[i].width,
            entry->compression == 0u ? "raw" : (crc_matches ? "valid" : "bad"));

        bool stats_ok = true;
        if (typed && candidates[i].width == 2u)
            stats_ok = print_u16_layer_stats(entry->id, &layer);
        else if (typed && candidates[i].width == 1u)
            stats_ok = print_u8_layer_stats(entry->id, &layer);

        free(decoded);
        if (!stats_ok) {
            fprintf(stderr, "FAIL candidate layer values: %s section %u\n",
                    path, (unsigned)entry->id);
            return 1;
        }
    }
    return 0;
}

static int inspect_map(const char *path, const StrongholdGm1Tileset *tileset)
{
    size_t file_size = 0u;
    uint8_t *file_data = read_file(path, &file_size);
    if (file_data == NULL) {
        fprintf(stderr, "FAIL read: %s\n", path);
        return 1;
    }

    StrongholdMapContainer container = { 0 };
    if (!stronghold_map_container_parse(file_data, file_size, &container)) {
        fprintf(stderr, "FAIL container: %s (%zu bytes)\n", path, file_size);
        dump_container_header(file_data, file_size);
        free(file_data);
        return 1;
    }

    static const struct {
        uint32_t id;
        uint8_t width;
    } layers[] = {
        { 1001u, 2u }, { 1002u, 2u }, { 1003u, 4u }, { 1004u, 2u },
        { 1005u, 1u }, { 1006u, 1u }, { 1008u, 2u }
    };

    unsigned valid_layers = 0u;
    unsigned present_layers = 0u;
    printf("MAP %s: %zu bytes, %u sections, %u slots U4=%u reserved=%08x\n",
           path, file_size,
           (unsigned)container.directory.section_count,
           (unsigned)container.directory.slot_count,
           (unsigned)container.u_block_sizes[3],
           (unsigned)container.reserved);

    printf("  section inventory (id:unpacked/stored/compression):");
    for (uint32_t i = 0; i < container.directory.section_count; ++i) {
        const StrongholdMapSectionInfo *entry = &container.directory.sections[i];
        printf(" %u:%u/%u/c%u",
               (unsigned)entry->id,
               (unsigned)entry->uncompressed_size,
               (unsigned)entry->stored_size,
               (unsigned)entry->compression);
    }
    putchar('\n');

    for (size_t i = 0; i < sizeof(layers) / sizeof(layers[0]); ++i) {
        const StrongholdMapSectionInfo *entry = NULL;
        for (uint32_t j = 0; j < container.directory.section_count; ++j) {
            if (container.directory.sections[j].id == layers[i].id) {
                entry = &container.directory.sections[j];
                break;
            }
        }
        if (entry == NULL)
            continue;
        ++present_layers;
        if (entry->uncompressed_size > MAX_SECTION_BYTES) {
            printf("  section %u: SKIP output cap (%u bytes)\n",
                   (unsigned)entry->id, (unsigned)entry->uncompressed_size);
            continue;
        }

        uint8_t *decoded = (uint8_t *)malloc((size_t)entry->uncompressed_size);
        if (decoded == NULL) {
            free(file_data);
            return 1;
        }
        size_t decoded_size = 0u;
        bool crc_matches = false;
        const bool ok = stronghold_map_directory_decode_section(
            file_data, file_size, container.directory_offset,
            &container.directory, entry->id,
            decoded, (size_t)entry->uncompressed_size,
            &decoded_size, &crc_matches);
        StrongholdMapTileLayer layer = { 0 };
        const bool typed = ok && stronghold_map_tile_layer_init(
            decoded, decoded_size, layers[i].width, &layer);
        printf("  section %u: %s, stored=%u unpacked=%u width=%u crc=%s\n",
               (unsigned)entry->id,
               typed ? "PASS 80400 entries" : (ok ? "SIZE/TYPE MISMATCH" : "DECODE FAIL"),
               (unsigned)entry->stored_size,
               (unsigned)decoded_size,
               (unsigned)layers[i].width,
               entry->compression == 0u ? "raw" : (crc_matches ? "valid" : "bad"));
        if (typed)
            ++valid_layers;

        /*
         * Collect comparable distributions for the other known 16-bit layers.
         * These statistics do not identify their semantic fields or prove a
         * direct relationship to GM1 indices.
         */
        if (typed && entry->id != 1001u && layers[i].width == 2u &&
            !print_u16_layer_stats(entry->id, &layer)) {
            free(decoded);
            free(file_data);
            return 1;
        }

        /*
         * Compare real section-1001 values with the original GM1 tile count.
         * This is a range/distribution probe only: an in-range value is not
         * proof that the game uses it as a direct atlas index.
         */
        if (typed && entry->id == 1001u && tileset != NULL) {
            uint8_t seen[8192] = { 0 };
            uint32_t low_counts[16] = { 0 };
            uint32_t minimum = UINT32_MAX;
            uint32_t maximum = 0u;
            uint32_t in_range = 0u;
            uint32_t out_of_range = 0u;
            uint32_t unique = 0u;
            uint32_t zeros = 0u;

            for (uint32_t tile = 0; tile < layer.element_count; ++tile) {
                uint32_t value = 0u;
                if (!stronghold_map_tile_layer_get(&layer, tile, &value)) {
                    free(decoded);
                    free(file_data);
                    return 1;
                }
                if (value < minimum)
                    minimum = value;
                if (value > maximum)
                    maximum = value;
                if (value == 0u)
                    ++zeros;
                if (value < tileset->tile_count)
                    ++in_range;
                else
                    ++out_of_range;
                if (value < 16u)
                    ++low_counts[value];

                const uint32_t bucket = value >> 3;
                const uint8_t mask = (uint8_t)(1u << (value & 7u));
                if ((seen[bucket] & mask) == 0u) {
                    seen[bucket] |= mask;
                    ++unique;
                }
            }

            printf(
                "  section 1001 / GM1 range: tiles=%u min=%u max=%u "
                "in-range=%u out-of-range=%u unique=%u zero=%u low=",
                (unsigned)tileset->tile_count,
                (unsigned)minimum,
                (unsigned)maximum,
                (unsigned)in_range,
                (unsigned)out_of_range,
                (unsigned)unique,
                (unsigned)zeros);
            for (uint32_t value = 0; value < 16u; ++value)
                printf("%s%u:%u", value == 0u ? "" : ",",
                       (unsigned)value, (unsigned)low_counts[value]);
            putchar('\n');
        }
        free(decoded);
    }

    if (inspect_candidate_terrain_relationships(
            file_data, file_size, &container) != 0) {
        fprintf(stderr, "FAIL terrain relationship stats: %s\\n", path);
        free(file_data);
        return 1;
    }

    if (inspect_candidate_terrain_layers(
            path, file_data, file_size, &container) != 0) {
        free(file_data);
        return 1;
    }

    printf("  typed layers: %u/%u present\n", valid_layers, present_layers);
    free(file_data);
    return 0;
}

int main(int argc, char **argv)
{
    int first_map = 1;
    StrongholdGm1Tileset tileset = { 0 };
    bool have_tileset = false;

    if (argc >= 4 && strcmp(argv[1], "--tileset") == 0) {
        size_t tileset_size = 0u;
        uint8_t *tileset_data = read_file(argv[2], &tileset_size);
        if (tileset_data == NULL ||
            !stronghold_gm1_decode_tiles(tileset_data, tileset_size, &tileset)) {
            fprintf(stderr, "FAIL GM1 tileset decode: %s\n", argv[2]);
            free(tileset_data);
            return 2;
        }
        free(tileset_data);
        have_tileset = true;
        first_map = 3;
        printf("GM1 tileset %s: %u tile entries\n",
               argv[2], (unsigned)tileset.tile_count);
    }

    if (first_map >= argc) {
        fprintf(stderr,
                "usage: inspect_stronghold_maps [--tileset tile_land8.gm1] "
                "<map> [map ...]\n");
        stronghold_gm1_tileset_free(&tileset);
        return 2;
    }

    int failures = 0;
    for (int i = first_map; i < argc; ++i)
        failures += inspect_map(argv[i], have_tileset ? &tileset : NULL);

    stronghold_gm1_tileset_free(&tileset);
    return failures == 0 ? 0 : 1;
}
