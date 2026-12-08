#include "tex_reader.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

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
        fprintf(stderr, "usage: campaign_tex_probe <file.tex>\n");
        return 2;
    }
    size_t size = 0;
    uint8_t *bytes = read_all(argv[1], &size);
    if (bytes == NULL) {
        fprintf(stderr, "TEX_READ_FAIL\n");
        return 1;
    }
    StrongholdTexFile file = {0};
    StrongholdTexStatus status = stronghold_tex_open(bytes, size, &file);
    if (status != STRONGHOLD_TEX_OK) {
        printf("TEX_PARSE_FAIL status=%u bytes=%zu\n", (unsigned)status, size);
        free(bytes);
        return 1;
    }

    uint32_t sections = 0u, cyrillic = 0u, total_units = 0u;
    uint32_t utf8_records = 0u, utf8_bytes_total = 0u, max_record_units = 0u;
    for (uint16_t section = 0u; section < STRONGHOLD_TEX_FILE_SECTION_COUNT; ++section) {
        const StrongholdTexSectionRange range = file.sections[section];
        if (range.record_count != 0u) ++sections;
        for (uint32_t index = 0u; index < range.record_count; ++index) {
            StrongholdTexRecord record = {0};
            const uint8_t *text = NULL;
            if (!stronghold_tex_get_record(&file, section, index, &record, &text)) {
                printf("TEX_RECORD_FAIL section=%u index=%u\n", section, index);
                stronghold_tex_close(&file);
                free(bytes);
                return 1;
            }
            total_units += record.code_units;
            if (record.code_units > max_record_units) max_record_units = record.code_units;
            if (stronghold_tex_record_has_cyrillic(&file, &record, text)) ++cyrillic;
            char converted[16384];
            size_t written = 0u;
            if (!stronghold_tex_record_to_utf8(
                    &file, &record, text, converted, sizeof(converted), &written)) {
                printf("TEX_UTF8_CONVERSION_FAIL section=%u index=%u units=%u\n",
                       section, index, record.code_units);
                stronghold_tex_close(&file);
                free(bytes);
                return 1;
            }
            ++utf8_records;
            utf8_bytes_total += (uint32_t)written;
        }
    }

    printf("TEX_CORPUS_PASS bytes=%zu encoding=%s records=%u sections=%u "
           "cyrillic_records=%u utf16_units=%u max_record_units=%u "
           "utf8_records=%u utf8_bytes=%u\n",
           size,
           file.encoding == STRONGHOLD_TEX_ENCODING_CP1251_WIDENED
               ? "CP1251_WIDENED" : "UTF16LE",
           file.record_count, sections, cyrillic, total_units,
           max_record_units, utf8_records, utf8_bytes_total);
    stronghold_tex_close(&file);
    free(bytes);
    return 0;
}
