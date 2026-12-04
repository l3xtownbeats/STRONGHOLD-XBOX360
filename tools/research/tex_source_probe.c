#include "tex_reader.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: tex_source_probe <sh.tex>\n");
        return 2;
    }

    FILE *source = fopen(argv[1], "rb");
    if (source == NULL) {
        perror("fopen");
        return 2;
    }
    if (fseek(source, 0L, SEEK_END) != 0) {
        fclose(source);
        return 2;
    }
    const long length = ftell(source);
    if (length < 0L || fseek(source, 0L, SEEK_SET) != 0) {
        fclose(source);
        return 2;
    }

    const size_t byte_count = (size_t)length;
    uint8_t *bytes = byte_count == 0u ? NULL : (uint8_t *)malloc(byte_count);
    if (byte_count != 0u && bytes == NULL) {
        fclose(source);
        return 2;
    }
    const size_t received = byte_count == 0u
        ? 0u : fread(bytes, 1u, byte_count, source);
    const bool read_ok = received == byte_count && !ferror(source);
    fclose(source);
    if (!read_ok) {
        free(bytes);
        fprintf(stderr, "TEX_SOURCE_PROBE read_failed expected=%zu received=%zu\n",
                byte_count, received);
        return 2;
    }

    StrongholdTexFile tex = {0};
    const StrongholdTexStatus status =
        stronghold_tex_open(bytes, byte_count, &tex);
    printf("TEX_SOURCE_PROBE bytes=%zu status=%s(%u) sections=%u records=%u "
           "failed_section=%u failed_byte_offset=%u\n",
           byte_count, stronghold_tex_status_name(status), (unsigned)status,
           status == STRONGHOLD_TEX_OK
               ? (unsigned)STRONGHOLD_TEX_FILE_SECTION_COUNT : 0u,
           (unsigned)tex.record_count, (unsigned)tex.failure_section,
           (unsigned)tex.failure_byte_offset);
    if (status == STRONGHOLD_TEX_OK) {
        printf("TEX_SOURCE_PROBE_RUSSIAN encoding=%u\n",
               (unsigned)tex.encoding);
    }

    stronghold_tex_close(&tex);
    free(bytes);
    return status == STRONGHOLD_TEX_OK ? 0 : 1;
}
