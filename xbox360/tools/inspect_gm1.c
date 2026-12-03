#include "gm1_decode.h"
#include "tgx_decode.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

static uint32_t rd32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t *read_all(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL || fseek(f, 0, SEEK_END) != 0) {
        if (f != NULL) fclose(f);
        return NULL;
    }
    long n = ftell(f);
    if (n <= 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    uint8_t *p = (uint8_t *)malloc((size_t)n);
    if (p == NULL || fread(p, 1, (size_t)n, f) != (size_t)n) {
        free(p);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *size = (size_t)n;
    return p;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: inspect_gm1 <file.gm1>\n");
        return 2;
    }

    size_t file_size = 0;
    uint8_t *data = read_all(argv[1], &file_size);
    if (data == NULL) {
        fprintf(stderr, "FAIL: cannot read %s\n", argv[1]);
        return 1;
    }

    StrongholdGm1EntryInfo first = { 0 };
    if (!stronghold_gm1_get_entry_info(data, file_size, 0, &first)) {
        fprintf(stderr, "FAIL: invalid GM1 header/table\n");
        free(data);
        return 1;
    }

    /* Two 32-bit arrays (offsets and sizes), followed by 16-byte headers. */
    const uint64_t arrays_bytes = (uint64_t)first.entry_count * 8u;
    const uint64_t headers_bytes = (uint64_t)first.entry_count * 16u;
    const uint64_t data_start = 88u + 5120u + arrays_bytes + headers_bytes;
    uint64_t max_end = 0;
    uint64_t sum_sizes = 0;
    uint32_t zero_size = 0, invalid = 0, parts_nonzero = 0;
    uint32_t part_hist[256] = { 0 }, parts_hist[256] = { 0 };
    uint32_t width_hist[1025] = { 0 }, height_hist[1025] = { 0 };
    uint32_t tile_y_hist[1025] = { 0 };
    uint32_t direction_hist[256] = { 0 };
    uint32_t horizontal_offset_hist[256] = { 0 };
    uint32_t part_width_hist[256] = { 0 };
    uint32_t color_hist[256] = { 0 };
    uint32_t contiguous_entries = 0;
    uint32_t noncontiguous_entries = 0;
    uint64_t payload_gap_bytes = 0;
    uint32_t tgx_tail_header_candidates = 0;
    uint32_t tgx_tail_decodes = 0;
    uint8_t tgx_probe_output[128u * 128u * 4u];
    uint32_t extension_ge_1 = 0, extension_ge_64 = 0;
    uint32_t exact_512 = 0, less_512 = 0;
    uint32_t extension_min = UINT32_MAX, extension_max = 0;
    uint64_t extension_sum = 0;
    uint32_t monotonic_offsets = 0, previous_offset = 0, previous_size = 0;
    uint64_t max_gap = 0;

    printf("GM1_REPORT_V1,file=%s,file_bytes=%zu,entries=%u,type=%u,data_start=%llu\n",
           argv[1], file_size, first.entry_count, first.data_type,
           (unsigned long long)data_start);
    puts("index,offset,size,width,height,x,y,part,parts,tile_y,direction,horizontal_offset,part_width,color,bytes_after_512,payload_prefix_hex,bytes_after_512_prefix_hex");

    for (uint32_t i = 0; i < first.entry_count; ++i) {
        StrongholdGm1EntryInfo e = { 0 };
        if (!stronghold_gm1_get_entry_info(data, file_size, i, &e)) {
            ++invalid;
            printf("INVALID,%u\n", i);
            continue;
        }
        const uint64_t end = (uint64_t)e.entry_offset + e.entry_size;
        if (end > max_end) max_end = end;
        sum_sizes += e.entry_size;
        if (e.entry_size == 0) ++zero_size;
        if (e.entry_size == 512) ++exact_512;
        if (e.entry_size < 512) ++less_512;
        const uint32_t extension = e.entry_size > 512 ? e.entry_size - 512 : 0;
        if (extension >= 1) ++extension_ge_1;
        if (extension >= 64) ++extension_ge_64;
        if (extension < extension_min) extension_min = extension;
        if (extension > extension_max) extension_max = extension;
        extension_sum += extension;
        if (e.parts != 0) ++parts_nonzero;
        ++part_hist[e.part];
        ++parts_hist[e.parts];
        if (e.width <= 1024) ++width_hist[e.width];
        if (e.height <= 1024) ++height_hist[e.height];
        if (e.tile_offset_y <= 1024) ++tile_y_hist[e.tile_offset_y];
        ++direction_hist[e.direction];
        ++horizontal_offset_hist[e.horizontal_offset];
        ++part_width_hist[e.part_width];
        ++color_hist[e.color];
        if (i != 0) {
            const uint64_t previous_end =
                (uint64_t)previous_offset + (uint64_t)previous_size;
            if ((uint64_t)e.entry_offset == previous_end)
                ++contiguous_entries;
            else {
                ++noncontiguous_entries;
                if ((uint64_t)e.entry_offset > previous_end)
                    payload_gap_bytes += (uint64_t)e.entry_offset - previous_end;
            }
        }
        if (i != 0 && e.entry_offset >= previous_offset) ++monotonic_offsets;
        if (i != 0 && e.entry_offset > previous_offset &&
            (uint64_t)e.entry_offset - previous_offset > max_gap)
            max_gap = (uint64_t)e.entry_offset - previous_offset;
        previous_offset = e.entry_offset;
        previous_size = e.entry_size;

        const uint8_t *payload = data + (size_t)data_start + e.entry_offset;
        printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,",
               i, e.entry_offset, e.entry_size, e.width, e.height,
               e.offset_x, e.offset_y, e.part, e.parts, e.tile_offset_y,
               e.direction, e.horizontal_offset, e.part_width, e.color, extension);
        const uint32_t payload_prefix =
            e.entry_size < 32u ? e.entry_size : 32u;
        for (uint32_t b = 0; b < payload_prefix; ++b)
            printf("%02x", payload[b]);
        putchar(',');
        const uint32_t extension_prefix =
            extension < 32u ? extension : 32u;
        for (uint32_t b = 0; b < extension_prefix; ++b)
            printf("%02x", payload[512u + b]);
        putchar('\n');

        if (extension >= 8u) {
            const uint8_t *tail = payload + 512u;
            const uint32_t tail_width = rd32le(tail);
            const uint32_t tail_height = rd32le(tail + 4u);
            if (tail_width > 0u && tail_width <= 128u &&
                tail_height > 0u && tail_height <= 128u) {
                ++tgx_tail_header_candidates;
                uint32_t decoded_width = 0u;
                uint32_t decoded_height = 0u;
                if (stronghold_tgx_decode_file(
                        tail, extension, NULL, 0u,
                        &decoded_width, &decoded_height,
                        tgx_probe_output, sizeof(tgx_probe_output)))
                    ++tgx_tail_decodes;
            }
        }
    }

    const uint64_t expected_size = data_start + max_end;
    /* A 30x16 RGB555 rectangle is 960 B; the 256-pixel diamond is 512 B.
       The 448 B difference is transparent geometric padding, not stored data. */
    const uint32_t diamond_bytes = 256u * 2u;
    const uint32_t rectangle_bytes = 30u * 16u * 2u;
    const uint32_t transparent_padding_bytes = rectangle_bytes - diamond_bytes;
    printf("SUMMARY,invalid=%u,zero_size=%u,exact_512=%u,less_512=%u,"
           "bytes_after_512_ge_1=%u,bytes_after_512_ge_64=%u,"
           "bytes_after_512_min=%u,bytes_after_512_max=%u,bytes_after_512_sum=%llu,"
           "parts_nonzero=%u,offsets_nondecreasing=%u,max_gap=%llu,"
           "contiguous_entries=%u,noncontiguous_entries=%u,payload_gap_bytes=%llu,"
           "sum_entry_sizes=%llu,max_entry_end=%llu,computed_file_size=%llu,"
           "actual_file_size=%zu,size_predicate=%s,diamond_rgb555_bytes=%u,"
           "rectangle_rgb555_bytes=%u,transparent_padding_bytes=%u,"
           "tgx_tail_header_candidates=%u,tgx_tail_decodes=%u\n",
           invalid, zero_size, exact_512, less_512, extension_ge_1, extension_ge_64,
           extension_min == UINT32_MAX ? 0u : extension_min, extension_max,
           (unsigned long long)extension_sum, parts_nonzero, monotonic_offsets,
           (unsigned long long)max_gap, contiguous_entries,
           noncontiguous_entries, (unsigned long long)payload_gap_bytes,
           (unsigned long long)sum_sizes,
           (unsigned long long)max_end, (unsigned long long)expected_size,
           file_size, expected_size == file_size ? "MATCH" : "MISMATCH",
           diamond_bytes, rectangle_bytes, transparent_padding_bytes,
           tgx_tail_header_candidates, tgx_tail_decodes);

    puts("PART_HISTOGRAM");
    for (unsigned i = 0; i < 256; ++i)
        if (part_hist[i] != 0) printf("part,%u,%u\n", i, part_hist[i]);
    puts("PARTS_HISTOGRAM");
    for (unsigned i = 0; i < 256; ++i)
        if (parts_hist[i] != 0) printf("parts,%u,%u\n", i, parts_hist[i]);
    puts("WIDTH_HISTOGRAM");
    for (unsigned i = 1; i < 1025; ++i)
        if (width_hist[i] != 0) printf("width,%u,%u\n", i, width_hist[i]);
    puts("HEIGHT_HISTOGRAM");
    for (unsigned i = 1; i < 1025; ++i)
        if (height_hist[i] != 0) printf("height,%u,%u\n", i, height_hist[i]);
    puts("TILE_OFFSET_Y_HISTOGRAM");
    for (unsigned i = 0; i < 1025; ++i)
        if (tile_y_hist[i] != 0) printf("tile_y,%u,%u\n", i, tile_y_hist[i]);
    puts("DIRECTION_HISTOGRAM");
    for (unsigned i = 0; i < 256; ++i)
        if (direction_hist[i] != 0) printf("direction,%u,%u\n", i, direction_hist[i]);
    puts("HORIZONTAL_OFFSET_HISTOGRAM");
    for (unsigned i = 0; i < 256; ++i)
        if (horizontal_offset_hist[i] != 0)
            printf("horizontal_offset,%u,%u\n", i, horizontal_offset_hist[i]);
    puts("PART_WIDTH_HISTOGRAM");
    for (unsigned i = 0; i < 256; ++i)
        if (part_width_hist[i] != 0)
            printf("part_width,%u,%u\n", i, part_width_hist[i]);
    puts("COLOR_HISTOGRAM");
    for (unsigned i = 0; i < 256; ++i)
        if (color_hist[i] != 0) printf("color,%u,%u\n", i, color_hist[i]);

    free(data);
    return invalid == 0 && first.entry_count == 512u && first.data_type == 3u &&
           expected_size == file_size ? 0 : 1;
}
