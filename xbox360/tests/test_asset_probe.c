#include "asset_probe.h"
#include "gm1_decode.h"
#include "map_decode.h"
#include "tgx_decode.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static bool write_u16_le(FILE *file, uint16_t value)
{
    return fputc((int)(value & 0xFFu), file) != EOF &&
           fputc((int)((value >> 8) & 0xFFu), file) != EOF;
}

static bool write_u32_le(FILE *file, uint32_t value)
{
    return write_u16_le(file, (uint16_t)(value & 0xFFFFu)) &&
           write_u16_le(file, (uint16_t)(value >> 16));
}

static bool make_directory(const char *path)
{
    if (path == NULL)
        return false;
    if (mkdir(path, 0777) == 0)
        return true;

    /* Host fixtures can be re-run in a reused workspace. Accept an existing
     * directory regardless of errno state, but never accept a file/symlink. */
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

static bool write_mlb(void)
{
    static const uint16_t sample[] = {
        0x041F, 0x0440, 0x0438, 0x0432, 0x0435, 0x0442,
        0x0020, 0x043C, 0x0438, 0x0440
    };
    FILE *file = fopen("game:/GameData/stronghold.mlb", "wb");
    if (file == NULL)
        return false;

    /* Header is a capacity (3), but this fixture contains two records. */
    bool ok = write_u16_le(file, 1000);
    for (unsigned i = 0; ok && i < 3; ++i)
        ok = write_u32_le(file, 0);
    ok = ok && write_u16_le(file, 0);
    ok = ok && write_u32_le(file, (uint32_t)(sizeof(sample) / sizeof(sample[0])));
    for (size_t i = 0; ok && i < sizeof(sample) / sizeof(sample[0]); ++i)
        ok = write_u16_le(file, sample[i]);

    /* A real empty record still has its 18-byte header and zero text units. */
    for (unsigned i = 0; ok && i < 3; ++i)
        ok = write_u32_le(file, 0);
    ok = ok && write_u16_le(file, 0);
    ok = ok && write_u32_le(file, 0u);

    /* Match the original HD file's short zero tail after its final record. */
    for (unsigned i = 0; ok && i < 16u; ++i)
        ok = fputc(0, file) != EOF;

    if (fclose(file) != 0)
        ok = false;
    return ok;
}

static bool write_tex(void)
{
    static const char sample[] = "MAIN MENU";
    FILE *file = fopen("game:/GameData/sh.tex", "wb");
    if (file == NULL)
        return false;

    bool ok = true;
    for (unsigned i = 0; ok && i < 250; ++i)
        ok = write_u32_le(file, i == 0 ? 0u : 11u);

    for (size_t i = 0; ok && i < sizeof(sample) - 1; ++i)
        ok = write_u16_le(file, (uint8_t)sample[i]);
    ok = ok && write_u16_le(file, 0);
    ok = ok && write_u16_le(file, 0);

    if (fclose(file) != 0)
        ok = false;
    return ok;
}


static bool test_tgx_decoder(void)
{
    // 4x2 TGX: two literal pixels, two repeated pixels, then a line break;
    // second row: one transparent pixel followed by three literal pixels.
    static const uint8_t file_data[] = {
        4, 0, 0, 0, 2, 0, 0, 0,
        0x01, 0x00, 0x7C, 0xE0, 0x03,
        0x41, 0x1F, 0x00,
        0x80,
        0x20,
        0x02, 0xFF, 0x7F, 0x00, 0x00, 0x00, 0x7C
    };
    static const uint8_t expected[] = {
        248, 0, 0, 255,       0, 248, 0, 255,
        0, 0, 248, 255,       0, 0, 248, 255,
        0, 0, 0, 0,           248, 248, 248, 255,
        0, 0, 0, 255,         248, 0, 0, 255
    };
    uint8_t rgba[sizeof(expected)];
    uint32_t width = 0;
    uint32_t height = 0;

    if (!stronghold_tgx_decode_file(
            file_data, sizeof(file_data), NULL, 0,
            &width, &height, rgba, sizeof(rgba)))
        return false;
    if (width != 4 || height != 2 || memcmp(rgba, expected, sizeof(expected)) != 0)
        return false;

    // Palette mode uses the selected 256-entry bank and one-byte indices.
    uint16_t palette[10 * 256] = { 0 };
    palette[2 * 256 + 7] = 0x7C00;
    palette[2 * 256 + 8] = 0x03E0;
    static const uint8_t paletted[] = { 0x01, 7, 8, 0x40, 7 };
    static const uint8_t palette_expected[] = {
        248, 0, 0, 255, 0, 248, 0, 255, 248, 0, 0, 255
    };
    uint8_t palette_rgba[sizeof(palette_expected)];

    if (!stronghold_tgx_decode_rle(
            paletted, sizeof(paletted), 3, 1, palette, 2,
            palette_rgba, sizeof(palette_rgba)))
        return false;
    if (memcmp(palette_rgba, palette_expected, sizeof(palette_expected)) != 0)
        return false;

    // Sourcehold uses linear canvas addressing: a run can cross a row boundary.
    static const uint8_t spilling_run[] = { 0x01, 0x00, 0x7C, 0xE0, 0x03 };
    static const uint8_t spilling_expected[] = {
        0, 0, 0, 0, 248, 0, 0, 255,
        0, 248, 0, 255, 0, 0, 0, 0
    };
    uint8_t spilling_rgba[sizeof(spilling_expected)];
    if (!stronghold_tgx_decode_rle_offset(
            spilling_run, sizeof(spilling_run), 2, 2, 1, 0,
            NULL, 0, spilling_rgba, sizeof(spilling_rgba)))
        return false;
    if (memcmp(spilling_rgba, spilling_expected, sizeof(spilling_expected)) != 0)
        return false;

    // Malformed/short colour streams fail closed. Runs extending beyond the
    // canvas follow the pinned Sourcehold/MIT oracle: consume the full stream,
    // clip out-of-canvas writes, and preserve the visible pixel.
    static const uint8_t bad_flag[] = { 0x60 };
    static const uint8_t truncated_pixel[] = { 0x00, 0x7C };
    static const uint8_t overlong_run[] = { 0x01, 0x00, 0x7C, 0x00, 0x7C };
    if (stronghold_tgx_decode_rle(bad_flag, sizeof(bad_flag), 1, 1, NULL, 0, rgba, sizeof(rgba)))
        return false;
    if (stronghold_tgx_decode_rle(truncated_pixel, sizeof(truncated_pixel), 1, 1, NULL, 0, rgba, sizeof(rgba)))
        return false;
    if (!stronghold_tgx_decode_rle(overlong_run, sizeof(overlong_run), 1, 1, NULL, 0, rgba, sizeof(rgba)))
        return false;
    if (memcmp(rgba, (const uint8_t[]){ 248, 0, 0, 255 }, 4) != 0)
        return false;

    return true;
}


enum {
    GM1_TEST_HEADER_BYTES = 88,
    GM1_TEST_PALETTE_BYTES = 5120,
    GM1_TEST_ARRAY_BYTES = 8,
    GM1_TEST_IMAGE_HEADER_BYTES = 16,
    GM1_TEST_DATA_OFFSET = GM1_TEST_HEADER_BYTES + GM1_TEST_PALETTE_BYTES +
                          GM1_TEST_ARRAY_BYTES + GM1_TEST_IMAGE_HEADER_BYTES,
    GM1_TEST_FILE_BYTES = GM1_TEST_DATA_OFFSET + 8
};

static void set_u16_le(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)(value & 0xFFu);
    bytes[1] = (uint8_t)(value >> 8);
}

static void set_u32_le(uint8_t *bytes, uint32_t value)
{
    set_u16_le(bytes, (uint16_t)(value & 0xFFFFu));
    set_u16_le(bytes + 2, (uint16_t)(value >> 16));
}

static void init_gm1_fixture(uint8_t *file_data, uint32_t type, uint32_t data_size)
{
    memset(file_data, 0, GM1_TEST_FILE_BYTES);
    set_u32_le(file_data + 12, 1);          // one image
    set_u32_le(file_data + 20, type);       // GM1 type
    set_u32_le(file_data + 80, data_size);  // declared data size
    set_u32_le(file_data + 88 + GM1_TEST_PALETTE_BYTES, 0); // entry offset
    set_u32_le(file_data + 92 + GM1_TEST_PALETTE_BYTES, data_size);

    uint8_t *header = file_data + 96 + GM1_TEST_PALETTE_BYTES;
    set_u16_le(header + 0, 2);  // width
    set_u16_le(header + 2, 1);  // height
    header[9] = 1;              // parts
    header[15] = 12;            // palette bank 2 for animation
}

static bool test_gm1_entry_metadata(void)
{
    uint8_t fixture[GM1_TEST_FILE_BYTES];
    init_gm1_fixture(fixture, 3u, 5u);
    uint8_t *header = fixture + 96u + GM1_TEST_PALETTE_BYTES;
    set_u16_le(header + 0u, 30u);
    set_u16_le(header + 2u, 16u);
    set_u16_le(header + 4u, 0xFFFEu);
    set_u16_le(header + 6u, 7u);
    header[8] = 2u;
    header[9] = 4u;
    set_u16_le(header + 10u, 11u);
    header[12] = 3u;
    header[13] = 5u;
    header[14] = 6u;
    header[15] = 7u;

    StrongholdGm1EntryInfo info = { 0 };
    if (!stronghold_gm1_get_entry_info(
            fixture, sizeof(fixture), 0u, &info))
        return false;
    if (info.data_type != 3u || info.entry_count != 1u ||
        info.entry_offset != 0u || info.entry_size != 5u ||
        info.width != 30u || info.height != 16u ||
        info.offset_x != 0xFFFEu || info.offset_y != 7u ||
        info.part != 2u || info.parts != 4u ||
        info.tile_offset_y != 11u || info.direction != 3u ||
        info.horizontal_offset != 5u || info.part_width != 6u ||
        info.color != 7u)
        return false;
    return !stronghold_gm1_get_entry_info(
        fixture, sizeof(fixture), 1u, &info);
}

static bool test_gm1_decoder(void)
{
    uint8_t fixture[GM1_TEST_FILE_BYTES];
    StrongholdGm1Image image = { 0 };
    static const uint8_t tgx_entry[] = { 0x01, 0x00, 0x7C, 0xE0, 0x03 };
    static const uint8_t expected[] = {
        248, 0, 0, 255,
        0, 248, 0, 255
    };

    // TYPE_INTERFACE: TGX-compressed, non-paletted image.
    init_gm1_fixture(fixture, 1, (uint32_t)sizeof(tgx_entry));
    memcpy(fixture + GM1_TEST_DATA_OFFSET, tgx_entry, sizeof(tgx_entry));
    if (!stronghold_gm1_decode_image(fixture, sizeof(fixture), 0, &image))
        return false;
    const bool interface_ok =
        image.width == 2 && image.height == 1 &&
        image.rgba_bytes == sizeof(expected) &&
        memcmp(image.rgba, expected, sizeof(expected)) == 0;
    stronghold_gm1_image_free(&image);
    if (!interface_ok)
        return false;

    // TYPE_ANIMATION: the image header selects palette bank color % 10.
    static const uint8_t paletted_entry[] = { 0x01, 7, 8 };
    init_gm1_fixture(fixture, 2, (uint32_t)sizeof(paletted_entry));
    set_u16_le(fixture + 88 + 2u * (2u * 256u + 7u), 0x7C00);
    set_u16_le(fixture + 88 + 2u * (2u * 256u + 8u), 0x03E0);
    memcpy(fixture + GM1_TEST_DATA_OFFSET, paletted_entry, sizeof(paletted_entry));
    if (!stronghold_gm1_decode_image(fixture, sizeof(fixture), 0, &image))
        return false;
    const bool animation_ok =
        image.width == 2 && image.height == 1 &&
        image.rgba_bytes == sizeof(expected) &&
        memcmp(image.rgba, expected, sizeof(expected)) == 0;
    stronghold_gm1_image_free(&image);
    if (!animation_ok)
        return false;

    // TYPE_MISC1: RGB555 stores height-7 rows; the remaining canvas rows
    // are transparent. Use an 8-row canvas so exactly one packed row is present.
    static const uint8_t raw_entry[] = { 0x00, 0xFC, 0xE0, 0x83 };
    static const uint8_t raw_expected[2u * 8u * 4u] = {
        248, 0, 0, 255,
        0, 248, 0, 255
    };
    init_gm1_fixture(fixture, 5, (uint32_t)sizeof(raw_entry));
    set_u16_le(fixture + 96u + GM1_TEST_PALETTE_BYTES + 2u, 8u);
    memcpy(fixture + GM1_TEST_DATA_OFFSET, raw_entry, sizeof(raw_entry));
    if (!stronghold_gm1_decode_image(fixture, sizeof(fixture), 0, &image))
        return false;
    const bool raw_ok =
        image.width == 2 && image.height == 8 &&
        image.rgba_bytes == sizeof(raw_expected) &&
        memcmp(image.rgba, raw_expected, sizeof(raw_expected)) == 0;
    stronghold_gm1_image_free(&image);
    if (!raw_ok)
        return false;

    // Tile sets need collection-aware atlas metadata; malformed offsets and indexes fail closed.
    init_gm1_fixture(fixture, 3, 5);
    if (stronghold_gm1_decode_image(fixture, sizeof(fixture), 0, &image))
        return false;

    init_gm1_fixture(fixture, 1, 5);
    set_u32_le(fixture + 88 + GM1_TEST_PALETTE_BYTES, 0xFFFFFFFFu);
    if (stronghold_gm1_decode_image(fixture, sizeof(fixture), 0, &image))
        return false;
    if (stronghold_gm1_decode_image(fixture, sizeof(fixture), 1, &image))
        return false;

    return true;
}


typedef struct {
    uint8_t bytes[8192];
    size_t bit_count;
} BlastFixture;

static bool blast_fixture_bits(BlastFixture *fixture, uint32_t value, unsigned count)
{
    if (count > 24 || fixture->bit_count + count > sizeof(fixture->bytes) * 8u)
        return false;

    for (unsigned i = 0; i < count; ++i) {
        if ((value >> i) & 1u)
            fixture->bytes[fixture->bit_count >> 3] |=
                (uint8_t)(1u << (fixture->bit_count & 7u));
        ++fixture->bit_count;
    }
    return true;
}

static uint32_t fixture_crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}


static bool test_gm1_tile_decoder(void)
{
    uint8_t fixture[GM1_TEST_DATA_OFFSET + 512];
    init_gm1_fixture(fixture, 3, 512);

    for (size_t i = 0; i < 256; ++i)
        set_u16_le(fixture + GM1_TEST_DATA_OFFSET + i * 2u, 0x7C00);

    StrongholdGm1Tileset tileset = { 0 };
    if (!stronghold_gm1_decode_tiles(fixture, sizeof(fixture), &tileset))
        return false;

    const size_t row0 = 0;
    const size_t row7 = 7u * STRONGHOLD_GM1_TILE_WIDTH * 4u;
    const size_t row15 = 15u * STRONGHOLD_GM1_TILE_WIDTH * 4u;
    const bool decoded_ok =
        tileset.tile_count == 1 &&
        tileset.rgba_bytes == STRONGHOLD_GM1_TILE_RGBA_BYTES &&
        // Diamond row 0 occupies x=14..15; the row midpoint spans all 30 pixels.
        tileset.rgba[row0 + 13u * 4u + 3u] == 0 &&
        tileset.rgba[row0 + 14u * 4u + 0u] == 248 &&
        tileset.rgba[row0 + 14u * 4u + 3u] == 255 &&
        tileset.rgba[row7 + 0u * 4u + 0u] == 248 &&
        tileset.rgba[row7 + 29u * 4u + 0u] == 248 &&
        // The last row returns to the narrow two-pixel tip.
        tileset.rgba[row15 + 13u * 4u + 3u] == 0 &&
        tileset.rgba[row15 + 14u * 4u + 0u] == 248;
    stronghold_gm1_tileset_free(&tileset);
    if (!decoded_ok)
        return false;

    // Truncated packed tile payloads and offsets outside the entry-data block fail closed.
    init_gm1_fixture(fixture, 3, 511);
    if (stronghold_gm1_decode_tiles(fixture, sizeof(fixture), &tileset))
        return false;

    init_gm1_fixture(fixture, 3, 512);
    set_u32_le(fixture + 88 + GM1_TEST_PALETTE_BYTES, 0xFFFFFFFFu);
    if (stronghold_gm1_decode_tiles(fixture, sizeof(fixture), &tileset))
        return false;

    return true;
}

static bool test_map_preview_decoder(void)
{
    enum {
        UNCOMPRESSED_BYTES = 512 + 4,
        MAP_PREFIX_BYTES = 8,
        MAP_SECTION_HEADER_BYTES = 12,
        MAP_COMPRESSED_MAX = 8192
    };

    uint8_t uncompressed[UNCOMPRESSED_BYTES] = { 0 };
    set_u16_le(uncompressed + 2u * 1u, 0x7C00); // palette 1: red
    set_u16_le(uncompressed + 2u * 2u, 0x03E0); // palette 2: green
    set_u16_le(uncompressed + 2u * 3u, 0x001F); // palette 3: blue
    set_u16_le(uncompressed + 2u * 4u, 0x7FFF); // palette 4: white
    uncompressed[512] = 1;
    uncompressed[513] = 2;
    uncompressed[514] = 3;
    uncompressed[515] = 4;

    // Produce a valid, uncoded-literal PKWARE DCL stream. The final code is
    // the format's 519 length/end marker (symbol 15, with 8 extra one bits).
    BlastFixture compressed = { 0 };
    bool ok = blast_fixture_bits(&compressed, 0, 8); // uncoded literals
    ok = ok && blast_fixture_bits(&compressed, 4, 8); // 4 KiB dictionary
    for (size_t i = 0; ok && i < sizeof(uncompressed); ++i) {
        ok = blast_fixture_bits(&compressed, 0, 1);
        ok = ok && blast_fixture_bits(&compressed, uncompressed[i], 8);
    }
    ok = ok && blast_fixture_bits(&compressed, 1, 1);
    ok = ok && blast_fixture_bits(&compressed, 0, 7);
    ok = ok && blast_fixture_bits(&compressed, 255, 8);
    if (!ok) {
        fprintf(stderr, "MAP_FIXTURE_BUILD_FAIL bits=%zu capacity_bits=%zu\\n",
                compressed.bit_count, sizeof(compressed.bytes) * 8u);
        return false;
    }

    const size_t compressed_bytes = (compressed.bit_count + 7u) / 8u;
    if (compressed_bytes > MAP_COMPRESSED_MAX) {
        fprintf(stderr, "MAP_FIXTURE_SIZE_FAIL compressed=%zu max=%u\\n",
                compressed_bytes, (unsigned)MAP_COMPRESSED_MAX);
        return false;
    }
    fprintf(stderr, "MAP_FIXTURE_STREAM bits=%zu bytes=%zu head=%02X%02X%02X%02X tail=%02X%02X\\n",
            compressed.bit_count, compressed_bytes,
            compressed.bytes[0], compressed.bytes[1], compressed.bytes[2], compressed.bytes[3],
            compressed.bytes[compressed_bytes - 2u], compressed.bytes[compressed_bytes - 1u]);

    uint8_t map_file[MAP_PREFIX_BYTES + MAP_SECTION_HEADER_BYTES + MAP_COMPRESSED_MAX] = { 0 };
    memset(map_file, 0xFF, 4); // MAP magic
    set_u32_le(map_file + 4, 0); // reserved/unknown word
    set_u32_le(map_file + 8, UNCOMPRESSED_BYTES);
    set_u32_le(map_file + 12, (uint32_t)compressed_bytes);
    const uint32_t crc = fixture_crc32(uncompressed, sizeof(uncompressed));
    set_u32_le(map_file + 16, crc);
    memcpy(map_file + 20, compressed.bytes, compressed_bytes);

    StrongholdMapPreview preview = { 0 };
    if (!stronghold_map_decode_preview(map_file, 20 + compressed_bytes, &preview)) {
        fprintf(stderr, "MAP_FIXTURE_DECODE_FAIL compressed=%zu uncompressed=%u crc=%08X\\n",
                compressed_bytes, (unsigned)UNCOMPRESSED_BYTES, crc);
        return false;
    }
    fprintf(stderr, "MAP_FIXTURE_DECODE_OK dimensions=%ux%u bytes=%zu crc=%u/%08X\\n",
            (unsigned)preview.width, (unsigned)preview.height, preview.rgba_bytes,
            (unsigned)preview.crc_matches, (unsigned)preview.actual_crc32);

    static const uint8_t expected[] = {
        255, 0, 0, 255,
        0, 255, 0, 255,
        0, 0, 255, 255,
        255, 255, 255, 255
    };
    const bool decoded_ok =
        preview.width == 2 && preview.height == 2 &&
        preview.uncompressed_bytes == UNCOMPRESSED_BYTES &&
        preview.compressed_bytes == compressed_bytes &&
        preview.crc_matches && preview.actual_crc32 == crc &&
        preview.rgba_bytes == sizeof(expected) &&
        memcmp(preview.rgba, expected, sizeof(expected)) == 0;
    if (!decoded_ok) {
        fprintf(stderr,
                "MAP_FIXTURE_OUTPUT_FAIL dimensions=%ux%u bytes=%zu compressed=%u uncompressed=%u crc=%u expected_crc=%08X actual_crc=%08X rgba_match=%u\\n",
                (unsigned)preview.width, (unsigned)preview.height,
                preview.rgba_bytes, (unsigned)preview.compressed_bytes,
                (unsigned)preview.uncompressed_bytes,
                (unsigned)preview.crc_matches,
                (unsigned)preview.expected_crc32,
                (unsigned)preview.actual_crc32,
                (unsigned)(preview.rgba_bytes == sizeof(expected) &&
                    memcmp(preview.rgba, expected, sizeof(expected)) == 0));
    }
    stronghold_map_preview_free(&preview);
    if (!decoded_ok)
        return false;

    // A CRC mismatch is diagnostic, as in Sourcehold; malformed length/magic is rejected.
    set_u32_le(map_file + 16, crc ^ 1u);
    if (!stronghold_map_decode_preview(map_file, 20 + compressed_bytes, &preview)) {
        fputs("MAP_FIXTURE_CRC_MISMATCH_REJECTED_UNEXPECTEDLY\\n", stderr);
        return false;
    }
    const bool mismatch_reported = !preview.crc_matches;
    stronghold_map_preview_free(&preview);
    if (!mismatch_reported) {
        fputs("MAP_FIXTURE_CRC_MISMATCH_NOT_REPORTED\\n", stderr);
        return false;
    }

    map_file[0] = 0;
    if (stronghold_map_decode_preview(map_file, 20 + compressed_bytes, &preview))
        return false;

    map_file[0] = 0xFF;
    set_u32_le(map_file + 12, MAP_COMPRESSED_MAX + 1);
    if (stronghold_map_decode_preview(map_file, 20 + compressed_bytes, &preview))
        return false;

    return true;
}

int main(void)
{
    // The verified HD 1.11 source has no fx directory. Core asset readiness
    // must not depend on a directory absent from the real installation.
    static const char *const dirs[] = {
        "gm", "gfx", "gfx8", "maps", "help"
    };

    if (!make_directory("game:") || !make_directory("game:/GameData")) {
        fputs("FAIL: cannot create fixture directory tree\n", stderr);
        return 1;
    }

    char path[96];
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i) {
        (void)snprintf(path, sizeof(path), "game:/GameData/%s", dirs[i]);
        if (!make_directory(path)) {
            fprintf(stderr, "FAIL: cannot create %s\n", path);
            return 1;
        }
    }

    if (!write_mlb() || !write_tex()) {
        fputs("FAIL: cannot write synthetic MLB/TEX fixtures\n", stderr);
        return 1;
    }

    const StrongholdAssetProbe probe = stronghold_asset_probe();
    const bool pass =
        probe.data_dir_found &&
        probe.ready &&
        probe.core_dirs_found == 5 &&
        probe.mlb_found && probe.mlb_valid &&
        probe.mlb_entries == 2 &&
        strcmp(probe.mlb_preview, "Привет мир") == 0 &&
        probe.tex_found && probe.tex_valid &&
        probe.tex_sections == 249 &&
        probe.tex_strings == 1 &&
        strcmp(probe.tex_preview, "MAIN MENU") == 0;

    if (!pass) {
        fprintf(stderr,
                "FAIL: data=%d ready=%d dirs=%u mlb=%d/%d entries=%u sample='%s' "
                "tex=%d/%d sections=%u strings=%u sample='%s'\n",
                probe.data_dir_found, probe.ready, (unsigned)probe.core_dirs_found,
                probe.mlb_found, probe.mlb_valid, (unsigned)probe.mlb_entries,
                probe.mlb_preview, probe.tex_found, probe.tex_valid,
                (unsigned)probe.tex_sections, (unsigned)probe.tex_strings,
                probe.tex_preview);
        return 1;
    }

    if (!test_tgx_decoder()) {
        fputs("FAIL: TGX little-endian header, RLE, palette, or bounds validation\n", stderr);
        return 1;
    }

    if (!test_gm1_entry_metadata()) {
        fprintf(stderr, "GM1 entry metadata test failed\\n");
        return 1;
    }
    if (!test_gm1_decoder()) {
        fputs("FAIL: GM1 interface, animation palette, RGB555, or bounds validation\n", stderr);
        return 1;
    }

    if (!test_gm1_tile_decoder()) {
        fputs("FAIL: GM1 packed isometric tile diamond decoding or bounds validation\n", stderr);
        return 1;
    }

    if (!test_map_preview_decoder()) {
        fputs("FAIL: MAP PKWARE-DCL decompression, palette preview, CRC, or bounds validation\n", stderr);
        return 1;
    }

    puts("PASS: MLB/TEX, TGX RLE, GM1 sprites and diamond tiles, and MAP PKWARE-DCL preview decoding");
    return 0;
}
