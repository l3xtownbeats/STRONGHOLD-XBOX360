#include "sh_tex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIXTURE_SECTION_BYTES = 20 };

static void write_u16_le(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

static void write_u32_le(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static uint8_t *make_fixture(size_t *size_out)
{
    const size_t size = STRONGHOLD_SH_TEX_HEADER_BYTES +
        STRONGHOLD_SH_TEX_SECTION_COUNT * FIXTURE_SECTION_BYTES;
    uint8_t *bytes = (uint8_t *)calloc(size, 1u);
    if (bytes == NULL)
        return NULL;

    for (uint32_t i = 0u; i < STRONGHOLD_SH_TEX_OFFSET_COUNT; ++i)
        write_u32_le(bytes + (size_t)i * 4u, i * (FIXTURE_SECTION_BYTES / 2u));

    for (uint32_t i = 0u; i < STRONGHOLD_SH_TEX_SECTION_COUNT; ++i) {
        uint8_t *entry = bytes + STRONGHOLD_SH_TEX_HEADER_BYTES +
                         (size_t)i * FIXTURE_SECTION_BYTES;
        write_u16_le(entry, 'A');
    }
    write_u16_le(bytes + STRONGHOLD_SH_TEX_HEADER_BYTES +
                 5u * FIXTURE_SECTION_BYTES, 0x0416u);
    write_u16_le(bytes + STRONGHOLD_SH_TEX_HEADER_BYTES +
                 88u * FIXTURE_SECTION_BYTES, 0x0436u);
    write_u16_le(bytes + STRONGHOLD_SH_TEX_HEADER_BYTES +
                 7u * FIXTURE_SECTION_BYTES, 0xD83Du);
    write_u16_le(bytes + STRONGHOLD_SH_TEX_HEADER_BYTES +
                 7u * FIXTURE_SECTION_BYTES + 2u, 0xDE00u);

    *size_out = size;
    return bytes;
}

static bool test_fixture(void)
{
    size_t size = 0u;
    uint8_t *bytes = make_fixture(&size);
    if (bytes == NULL)
        return false;

    StrongholdShTex table = { 0 };
    if (!stronghold_sh_tex_init(&table, bytes, size)) {
        free(bytes);
        return false;
    }
    bool ok = table.total_string_count == STRONGHOLD_SH_TEX_SECTION_COUNT * 3u - 1u &&
        table.nonempty_string_count == STRONGHOLD_SH_TEX_SECTION_COUNT &&
        table.section_string_count[7] == 2u &&
        table.section_string_count[249] == 3u;

    char text[64];
    uint32_t points = 0u;
    ok = ok && stronghold_sh_tex_get_utf8(&table, 5u, 0u, text, sizeof(text), &points) &&
         strcmp(text, "Ж") == 0 && points == 1u;
    ok = ok && stronghold_sh_tex_get_utf8(&table, 88u, 0u, text, sizeof(text), &points) &&
         strcmp(text, "ж") == 0 && points == 1u;
    ok = ok && stronghold_sh_tex_get_utf8(&table, 7u, 0u, text, sizeof(text), &points) &&
         strcmp(text, "😀") == 0 && points == 1u;
    ok = ok && stronghold_sh_tex_get_utf8(&table, 5u, 1u, text, sizeof(text), &points) &&
         text[0] == '\0' && points == 0u;
    ok = ok && !stronghold_sh_tex_get_utf8(&table, 250u, 0u, text, sizeof(text), NULL);
    ok = ok && !stronghold_sh_tex_get_utf8(&table, 5u, 0u, text, 2u, NULL);
    stronghold_sh_tex_destroy(&table);
    free(bytes);
    if (!ok)
        return false;

    bytes = make_fixture(&size);
    if (bytes == NULL)
        return false;
    write_u32_le(bytes + 4u, 30u); /* offset 1 moves ahead of offset 2 */
    if (stronghold_sh_tex_init(&table, bytes, size)) {
        stronghold_sh_tex_destroy(&table);
        free(bytes);
        return false;
    }
    free(bytes);
    return true;
}

static bool test_original_sh_tex(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return false;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return false;
    }
    const long length = ftell(file);
    if (length <= 0 || (uint64_t)length > STRONGHOLD_SH_TEX_MAX_FILE_BYTES ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return false;
    }
    uint8_t *bytes = (uint8_t *)malloc((size_t)length);
    if (bytes == NULL) {
        fclose(file);
        return false;
    }
    const size_t read = fread(bytes, 1u, (size_t)length, file);
    const bool close_ok = fclose(file) == 0;
    if (read != (size_t)length || !close_ok) {
        free(bytes);
        return false;
    }

    StrongholdShTex table = { 0 };
    const bool initialized = stronghold_sh_tex_init(&table, bytes, (size_t)length);
    char settings[128], single_player[128], language[64], peasant[64], mission[512];
    const bool ok = initialized &&
        table.total_string_count == 3179u &&
        table.nonempty_string_count == 2928u &&
        table.section_string_count[249] == 1u &&
        stronghold_sh_tex_get_utf8(&table, 5u, 0u, settings, sizeof(settings), NULL) &&
        strcmp(settings, "Основные настройки") == 0 &&
        stronghold_sh_tex_get_utf8(&table, 5u, 1u, single_player, sizeof(single_player), NULL) &&
        strcmp(single_player, "Один игрок ") == 0 &&
        stronghold_sh_tex_get_utf8(&table, 6u, 0u, language, sizeof(language), NULL) &&
        strcmp(language, "Русский") == 0 &&
        stronghold_sh_tex_get_utf8(&table, 88u, 1u, peasant, sizeof(peasant), NULL) &&
        strcmp(peasant, "Крестьянин") == 0 &&
        stronghold_sh_tex_get_utf8(&table, 100u, 1u, mission, sizeof(mission), NULL) &&
        strncmp(mission, "Нам нужно, чтобы вы организовали", 31u) == 0;

    if (initialized)
        stronghold_sh_tex_destroy(&table);
    free(bytes);
    return ok;
}

int main(int argc, char **argv)
{
    if (!test_fixture()) {
        fputs("FAIL: SH.TEX synthetic bounds/UTF-16LE/UTF-8 tests\n", stderr);
        return 1;
    }
    if (argc == 2) {
        if (!test_original_sh_tex(argv[1])) {
            fputs("FAIL: original Stronghold 2001 sh.tex reference check\n", stderr);
            return 2;
        }
        puts("ORIGINAL_SH_TEX_PASS sections=250 strings=3179 nonempty=2928");
    } else if (argc != 1) {
        fputs("usage: test_sh_tex [original-sh.tex]\n", stderr);
        return 64;
    }
    puts("PASS: SH.TEX 250-section parser, UTF-16LE Cyrillic/surrogates, and UTF-8 bounds");
    return 0;
}
