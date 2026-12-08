#include "mlb_reader.h"
#include "text_encoding.h"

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
        fprintf(stderr, "usage: campaign_mlb_probe <file.mlb>\n");
        return 2;
    }
    size_t size = 0;
    uint8_t *bytes = read_all(argv[1], &size);
    if (bytes == NULL) {
        fprintf(stderr, "MLB_READ_FAIL\n");
        return 1;
    }
    StrongholdMlbFile file = {0};
    StrongholdMlbStatus status = stronghold_mlb_open(bytes, size, &file);
    if (status != STRONGHOLD_MLB_OK) {
        printf("MLB_PARSE_FAIL status=%u bytes=%zu\n", (unsigned)status, size);
        free(bytes);
        return 1;
    }
    uint32_t cyrillic = 0, empty = 0, total_units = 0, max_units = 0;
    uint32_t utf8_ok = 0, utf8_bytes_total = 0;
    for (uint32_t i = 0; i < file.record_count; ++i) {
        StrongholdMlbRecord record = {0};
        const uint8_t *text = NULL;
        if (!stronghold_mlb_get_record(&file, i, &record, &text)) {
            printf("MLB_RECORD_FAIL index=%u\n", i);
            free(bytes);
            return 1;
        }
        total_units += record.utf16_code_units;
        if (record.utf16_code_units == 0u) ++empty;
        if (record.utf16_code_units > max_units) max_units = record.utf16_code_units;
        if (stronghold_utf16le_has_cyrillic(text, record.utf16_code_units)) ++cyrillic;
        char converted[16384];
        size_t written = 0;
        if (stronghold_utf16le_to_utf8(text, record.utf16_code_units,
                                       converted, sizeof(converted), &written)) {
            ++utf8_ok;
            utf8_bytes_total += (uint32_t)written;
        } else {
            printf("MLB_UTF8_CONVERSION_FAIL index=%u units=%u\n",
                   i, record.utf16_code_units);
            free(bytes);
            return 1;
        }
    }
    printf("MLB_CORPUS_PASS bytes=%zu header_word=%u records=%u populated=%u empty=%u cyrillic_records=%u utf16_units=%u max_record_units=%u utf8_records=%u utf8_bytes=%u padding=%u\n",
           size, file.header_word, file.record_count,
           file.record_count - empty, empty, cyrillic, total_units,
           max_units, utf8_ok, utf8_bytes_total, file.padding_bytes);
    free(bytes);
    return 0;
}
