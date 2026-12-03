// Native Xbox 360 Stronghold asset probe and first TGX/GM1 renderer.
// This is an incremental port milestone: it reads the original data files and
// displays a decoded Stronghold image through Xenos. Campaign/game logic is not
// yet integrated.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(STRONGHOLD_K2_DEMO_ONLY)
#include "StrongholdK2_shaders.h"
#elif defined(STRONGHOLD_K3_MAP_ONLY)
#include "StrongholdK3_shaders.h"
#else
#include "StrongholdXbox360_shaders.h"
#endif
#include "asset_probe.h"
#include "camera.h"
#include "frame_profile.h"
#include "gm1_decode.h"
#include "map_decode.h"
#include "map_directory.h"
#include "map_tiles.h"
#include "platform_file.h"
#include "tgx_decode.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/splash.h"
#include "xsdk/text.h"
#include "xsdk/texture.h"

enum {
    SPLASH_MS = 600,
    BUFFERS = 2,
    SWAP_INTERVAL = 1,
    BEGIN_TIMEOUT_MS = 5000,
    FENCE_TIMEOUT_MS = 1000,
    CLEAR_ARGB = 0xFF101820,
    TEXT_ARGB = 0xFFFFFFFF,
    QUAD_VERTICES = 6,
    QUAD_FLOATS = 4,
    QUAD_VERTEX_BYTES = QUAD_VERTICES * QUAD_FLOATS * 4,
    MAX_TGX_FILE_BYTES = 8 * 1024 * 1024,
    MAX_GM1_FILE_BYTES = 8 * 1024 * 1024,
    MAX_MAP_FILE_BYTES = 8 * 1024 * 1024,
    MAX_MAP_SECTION_BYTES = 8 * 1024 * 1024,
    MAX_TGX_PIXELS = 8 * 1024 * 1024
};

typedef struct {
    XsdkTexture texture;
    XsdkSamplerState sampler;
    uint32_t width;
    uint32_t height;
    char path[256];
    bool loaded;
} StrongholdImage;

typedef struct {
    XsdkShader vertex;
    XsdkShader pixel;
    volatile uint32_t *vertices;
    bool ready;
} TgxRenderer;

static const XsdkVertexElement vertex_layout[] = {
    { .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 0 },
    { .usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 8 }
};

static const char *const startup_images[] = {
    "game:/data/gfx/logo1.tgx",
    "game:/data/gfx/startup screen.tgx",
    "game:/data/gfx/frontend_main.tgx"
};

static const char *const startup_gm1_images[] = {
    "game:/data/gm/icons_front_end.gm1",
    "game:/data/gm/interface_buttons.gm1",
    "game:/data/gm/icons_front_end_combat.gm1"
};

static uint32_t read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

// Axial dead-zone plus a soft response curve. Values are returned in
// thousandths so camera movement remains deterministic without libm.
static int32_t shape_stick_axis(int16_t raw)
{
    const int32_t dead_zone = 7849;
    int32_t value = raw;
    const int32_t sign = value < 0 ? -1 : 1;
    if (value < 0)
        value = -value;
    if (value <= dead_zone)
        return 0;

    const int32_t range = 32767 - dead_zone;
    const int32_t scaled = ((value - dead_zone) * 1000) / range;
    const int32_t squared = (scaled * scaled) / 1000;
    const int32_t cubed = (squared * scaled) / 1000;
    // 35% linear response keeps fine positioning usable; 65% cubic
    // response suppresses accidental drift around the dead-zone edge.
    return sign * ((35 * scaled + 65 * cubed) / 100);
}

static const char *asset_status(bool found, bool valid)
{
    if (!found)
        return "MISSING";
    return valid ? "VALID" : "INVALID";
}

static void build_overlay(
    char *buffer,
    size_t buffer_size,
    const StrongholdAssetProbe *assets,
    const StrongholdImage *image)
{
    (void)snprintf(
        buffer,
        buffer_size,
        "STRONGHOLD / XBOX 360\n"
        "NATIVE XEX2 - FREEBOOT / RGH / JTAG\n"
        "DATA: %s  FOLDERS: %u/6\n"
        "MLB: %s (%u entries)\n"
        "TEX: %s (%u strings)\n"
        "IMAGE: %s (%ux%u)\n"
        "РУССКИЙ ТЕКСТ: ЖЯ\n"
#if defined(STRONGHOLD_K2_DEMO_ONLY)
        "K2 GM1 DEMO — TEST ARRANGEMENT, NOT A MAP\n"
        "L STICK / D-PAD: PAN  LT: SPEED  LB+R STICK: ZOOM  A: CENTER  BACK: EXIT",
#elif defined(STRONGHOLD_K3_MAP_ONLY)
        "K3 MAP PREVIEW — REAL MAP PREVIEW ONLY; GAMEPLAY LAYERS NOT INTERPRETED\n"
        "BACK: EXIT",
#else
        "Y: TERRAIN  X: MAP PREVIEW  B: STARTUP ART\n"
        "L STICK / D-PAD: PAN  LT: SLOW  RT: FAST  A: CENTER  BACK: EXIT",
#endif
        assets->ready ? "READY" : "CHECK DATA",
        (unsigned)assets->core_dirs_found,
        asset_status(assets->mlb_found, assets->mlb_valid),
        (unsigned)assets->mlb_entries,
        asset_status(assets->tex_found, assets->tex_valid),
        (unsigned)assets->tex_strings,
        image->loaded ? "RENDERED" : "NOT FOUND",
        (unsigned)image->width,
        (unsigned)image->height);
}

static bool upload_rgba_image(
    const char *path,
    const char *format_name,
    uint32_t width,
    uint32_t height,
    uint8_t *rgba,
    size_t rgba_bytes,
    StrongholdImage *image)
{
    if (width == 0 || height == 0 ||
        width > XSDK_TEXTURE_MAX_SIZE || height > XSDK_TEXTURE_MAX_SIZE ||
        (size_t)width > SIZE_MAX / (size_t)height)
        return false;

    const size_t pixels = (size_t)width * (size_t)height;
    if (pixels > SIZE_MAX / 4u || rgba_bytes != pixels * 4u)
        return false;

    // Composite alpha over the same opaque colour used to clear the Xenos
    // target. This keeps transparent TGX/GM1 pixels visually consistent
    // without requiring a blend-state transition in the first renderer pass.
    const uint32_t background_red = (CLEAR_ARGB >> 16) & 0xFFu;
    const uint32_t background_green = (CLEAR_ARGB >> 8) & 0xFFu;
    const uint32_t background_blue = CLEAR_ARGB & 0xFFu;
    for (size_t i = 0; i < rgba_bytes; i += 4) {
        const uint32_t alpha = rgba[i + 3];
        const uint32_t inverse_alpha = 255u - alpha;
        rgba[i + 0] = (uint8_t)(((uint32_t)rgba[i + 0] * alpha +
                                 background_red * inverse_alpha + 127u) / 255u);
        rgba[i + 1] = (uint8_t)(((uint32_t)rgba[i + 1] * alpha +
                                 background_green * inverse_alpha + 127u) / 255u);
        rgba[i + 2] = (uint8_t)(((uint32_t)rgba[i + 2] * alpha +
                                 background_blue * inverse_alpha + 127u) / 255u);
        rgba[i + 3] = 0xFFu;
    }

    const NTSTATUS status = xsdk_texture_create(
        &image->texture, XSDK_FORMAT_R8G8B8A8, width, height, 1, true);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("%s: xsdk_texture_create(%ux%u) failed: 0x%08X",
                       format_name, (unsigned)width, (unsigned)height, (unsigned)status);
        return false;
    }

    xsdk_texture_upload(&image->texture, 0, rgba, width * 4u);
    xsdk_gpu_invalidate(image->texture.address, image->texture.size_bytes);

    const XsdkSampler sampler = {
        .mag_filter = XSDK_FILTER_LINEAR,
        .min_filter = XSDK_FILTER_LINEAR,
        .mip_filter = XSDK_FILTER_POINT,
        .address_u = XSDK_ADDRESS_CLAMP,
        .address_v = XSDK_ADDRESS_CLAMP
    };
    xsdk_texture_sampler_state(&image->sampler, &sampler);

    image->width = width;
    image->height = height;
    (void)snprintf(image->path, sizeof(image->path), "%s", path);
    image->loaded = true;

    xsdk_log_write("%s: decoded and uploaded %s (%ux%u, %u bytes RGBA)",
                   format_name, path, (unsigned)width, (unsigned)height, (unsigned)rgba_bytes);
    return true;
}

static uint8_t *read_asset_file(const char *path, size_t max_bytes, size_t *size_out)
{
    return stronghold_platform_read_file(path, max_bytes, size_out);
}

static bool load_tgx_file(const char *path, StrongholdImage *image)
{
    size_t file_size = 0u;
    uint8_t *file_data =
        read_asset_file(path, MAX_TGX_FILE_BYTES, &file_size);
    uint8_t *rgba = NULL;
    size_t rgba_bytes = 0u;
    uint32_t width = 0u;
    uint32_t height = 0u;
    bool ok = file_data != NULL && file_size >= 8u;

    if (ok) {
        width = read_u32_le(file_data);
        height = read_u32_le(file_data + 4u);
        if (width == 0u || height == 0u ||
            width > XSDK_TEXTURE_MAX_SIZE || height > XSDK_TEXTURE_MAX_SIZE ||
            (size_t)width > SIZE_MAX / (size_t)height) {
            ok = false;
        } else {
            const size_t pixels = (size_t)width * (size_t)height;
            if (pixels > MAX_TGX_PIXELS || pixels > SIZE_MAX / 4u)
                ok = false;
            else
                rgba_bytes = pixels * 4u;
        }
    }

    if (ok) {
        rgba = (uint8_t *)malloc(rgba_bytes);
        if (rgba == NULL)
            ok = false;
    }

    if (ok && !stronghold_tgx_decode_file(
            file_data, file_size, NULL, 0u, &width, &height, rgba, rgba_bytes))
        ok = false;

    free(file_data);

    if (!ok) {
        free(rgba);
        xsdk_log_write("tgx: rejected %s (invalid header, dimensions, or RLE stream)", path);
        return false;
    }

    const bool uploaded = upload_rgba_image(
        path, "tgx", width, height, rgba, rgba_bytes, image);
    free(rgba);
    return uploaded;
}

static bool load_gm1_file(const char *path, StrongholdImage *image)
{
    size_t file_size = 0;
    uint8_t *file_data = read_asset_file(path, MAX_GM1_FILE_BYTES, &file_size);
    if (file_data == NULL)
        return false;

    StrongholdGm1Image decoded = { 0 };
    const bool decoded_ok = stronghold_gm1_decode_image(file_data, file_size, 0, &decoded);
    free(file_data);
    if (!decoded_ok) {
        xsdk_log_write("gm1: unable to decode first image in %s", path);
        return false;
    }

    const bool uploaded = upload_rgba_image(
        path, "gm1", decoded.width, decoded.height, decoded.rgba, decoded.rgba_bytes, image);
    stronghold_gm1_image_free(&decoded);
    return uploaded;
}

static bool load_first_map_preview(StrongholdImage *image);

static void load_startup_image(StrongholdImage *image)
{
    for (size_t i = 0; i < sizeof(startup_images) / sizeof(startup_images[0]); ++i) {
        if (load_tgx_file(startup_images[i], image))
            return;
    }

    for (size_t i = 0; i < sizeof(startup_gm1_images) / sizeof(startup_gm1_images[0]); ++i) {
        if (load_gm1_file(startup_gm1_images[i], image))
            return;
    }

    xsdk_log_write("assets: no TGX or GM1 startup artwork found");
}



#ifndef STRONGHOLD_K3_MAP_ONLY
static void inspect_map_tile_layer(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t section_id,
    uint8_t element_width)
{
    const StrongholdMapSectionInfo *entry = NULL;
    for (uint32_t i = 0; i < directory->section_count; ++i) {
        if (directory->sections[i].id == section_id) {
            entry = &directory->sections[i];
            break;
        }
    }
    if (entry == NULL) {
        xsdk_log_write("map: tile layer %u absent", (unsigned)section_id);
        return;
    }
    if (entry->uncompressed_size > MAX_MAP_SECTION_BYTES) {
        xsdk_log_write(
            "map: tile layer %u exceeds %u-byte decode cap",
            (unsigned)section_id, (unsigned)MAX_MAP_SECTION_BYTES);
        return;
    }

    uint8_t *decoded = (uint8_t *)malloc((size_t)entry->uncompressed_size);
    if (decoded == NULL) {
        xsdk_log_write("map: tile layer %u allocation failed", (unsigned)section_id);
        return;
    }

    size_t decoded_size = 0u;
    bool crc_matches = false;
    const bool decoded_ok = stronghold_map_directory_decode_section(
        file_data, file_size, directory_offset, directory, section_id,
        decoded, (size_t)entry->uncompressed_size, &decoded_size, &crc_matches);

    StrongholdMapTileLayer layer = { 0 };
    if (decoded_ok &&
        stronghold_map_tile_layer_init(decoded, decoded_size, element_width, &layer)) {
        uint32_t sample_value = 0u;
        StrongholdMapTilePosition sample_position;
        const bool sample_ok =
            stronghold_map_tile_layer_get(&layer, 39999u, &sample_value) &&
            stronghold_map_tile_position(39999u, &sample_position);
        xsdk_log_write(
            "map: layer %u valid (%u entries, %u-byte values), centre sample %s value=%u tile=%u,%u",
            (unsigned)section_id,
            (unsigned)layer.element_count,
            (unsigned)layer.element_width,
            sample_ok ? "OK" : "FAIL",
            (unsigned)sample_value,
            sample_ok ? (unsigned)sample_position.tile_x : 0u,
            sample_ok ? (unsigned)sample_position.tile_y : 0u);
        if (entry->compression != 0u && !crc_matches)
            xsdk_log_write("map: layer %u CRC status invalid", (unsigned)section_id);
    } else {
        xsdk_log_write(
            "map: layer %u decoded=%s but tile stream size/layout is not 80,400 x %u bytes",
            (unsigned)section_id,
            decoded_ok ? "yes" : "no",
            (unsigned)element_width);
    }
    free(decoded);
}

#endif /* !STRONGHOLD_K3_MAP_ONLY */

static bool load_map_preview(const char *path, StrongholdImage *image)
{
    size_t file_size = 0;
    uint8_t *file_data = read_asset_file(path, MAX_MAP_FILE_BYTES, &file_size);
    if (file_data == NULL)
        return false;

#ifndef STRONGHOLD_K3_MAP_ONLY
    /*
     * Keep preview rendering as a fallback, but also walk the real container
     * and validate the typed tile layers before attempting any world rendering.
     */
    StrongholdMapContainer container = { 0 };
    if (stronghold_map_container_parse(file_data, file_size, &container)) {
        static const struct {
            uint32_t section_id;
            uint8_t element_width;
        } tile_layers[] = {
            { 1001u, 2u }, /* render/cache tile data */
            { 1002u, 2u }, /* terrain metadata / keep, stockpile and resource IDs */
            { 1003u, 4u }, /* building and non-buildable terrain flags */
            { 1004u, 2u }, /* tree and rock identifiers */
            { 1005u, 1u }, /* elevation and stair data */
            { 1006u, 1u }, /* tile movement-direction flags */
            { 1008u, 2u }  /* texture-variation values */
        };

        xsdk_log_write(
            "map: container valid (%u sections, %u directory slots, offset %u)",
            (unsigned)container.directory.section_count,
            (unsigned)container.directory.slot_count,
            (unsigned)container.directory_offset);
        for (size_t i = 0; i < sizeof(tile_layers) / sizeof(tile_layers[0]); ++i) {
            inspect_map_tile_layer(
                file_data,
                file_size,
                container.directory_offset,
                &container.directory,
                tile_layers[i].section_id,
                tile_layers[i].element_width);
        }
    } else {
        xsdk_log_write("map: gameplay directory not validated; preview-only fallback");
    }

#endif /* !STRONGHOLD_K3_MAP_ONLY */

    StrongholdMapPreview preview = { 0 };
    const bool decoded_ok = stronghold_map_decode_preview(file_data, file_size, &preview);
    if (!decoded_ok) {
        free(file_data);
        xsdk_log_write("map: unable to decode preview in %s", path);
        return false;
    }

    xsdk_log_write(
        "map: preview %s is %ux%u; CRC %s (expected %08X, got %08X)",
        path,
        (unsigned)preview.width,
        (unsigned)preview.height,
        preview.crc_matches ? "valid" : "mismatch",
        (unsigned)preview.expected_crc32,
        (unsigned)preview.actual_crc32);

    const bool uploaded = upload_rgba_image(
        path, "map", preview.width, preview.height, preview.rgba, preview.rgba_bytes, image);
    stronghold_map_preview_free(&preview);
    free(file_data);
    return uploaded;
}

static bool try_map_preview_path(const char *path, void *context)
{
    return load_map_preview(path, (StrongholdImage *)context);
}

static bool load_first_map_preview(StrongholdImage *image)
{
    return stronghold_platform_visit_maps(try_map_preview_path, image);
}

static uint64_t gpu_time_us(void)
{
    return stronghold_frame_ticks_to_us(xsdk_gpu_clock());
}

static uint32_t camera_view_extent(
    uint32_t screen_extent, uint32_t image_extent, int32_t zoom_q16)
{
    if (screen_extent == 0u || image_extent == 0u || zoom_q16 <= 0)
        return 1u;
    const uint64_t extent =
        ((uint64_t)screen_extent << 16) / (uint32_t)zoom_q16;
    if (extent == 0u)
        return 1u;
    return extent > image_extent ? image_extent : (uint32_t)extent;
}

#if !defined(STRONGHOLD_K2_DEMO_ONLY)
static bool load_first_map_preview_profiled(StrongholdImage *image)
{
    const uint64_t start_us = gpu_time_us();
    const bool loaded = load_first_map_preview(image);
    const uint64_t elapsed_us = gpu_time_us() - start_us;
    xsdk_log_write("PERF_MAP_LOAD elapsed_us=%llu loaded=%u",
                   (unsigned long long)elapsed_us, (unsigned)loaded);
    return loaded;
}
#endif


enum {
    TILE_DEMO_CANVAS_WIDTH = 2560,
    TILE_DEMO_CANVAS_HEIGHT = 1024,
    TILE_DEMO_COLUMNS = 40,
    TILE_DEMO_ROWS = 40,
    TILE_DEMO_SCALE = 2
};

static bool load_tile_demo_canvas(StrongholdImage *image)
{
    size_t file_size = 0;
    uint8_t *file_data = read_asset_file(
        "game:/data/gm/tile_land8.gm1", MAX_GM1_FILE_BYTES, &file_size);
    if (file_data == NULL)
        return false;

    StrongholdGm1Tileset tileset = { 0 };
    const bool decoded = stronghold_gm1_decode_tiles(file_data, file_size, &tileset);
    free(file_data);
    if (!decoded || tileset.tile_count == 0) {
        stronghold_gm1_tileset_free(&tileset);
        xsdk_log_write("tile demo: unable to decode gm/tile_land8.gm1");
        return false;
    }

    const size_t canvas_pixels =
        (size_t)TILE_DEMO_CANVAS_WIDTH * TILE_DEMO_CANVAS_HEIGHT;
    if (canvas_pixels > SIZE_MAX / 4u) {
        stronghold_gm1_tileset_free(&tileset);
        return false;
    }

    const size_t canvas_bytes = canvas_pixels * 4u;
    uint8_t *canvas = (uint8_t *)malloc(canvas_bytes);
    if (canvas == NULL) {
        stronghold_gm1_tileset_free(&tileset);
        return false;
    }

    for (size_t i = 0; i < canvas_pixels; ++i) {
        canvas[i * 4u + 0] = (uint8_t)((CLEAR_ARGB >> 16) & 0xFFu);
        canvas[i * 4u + 1] = (uint8_t)((CLEAR_ARGB >> 8) & 0xFFu);
        canvas[i * 4u + 2] = (uint8_t)(CLEAR_ARGB & 0xFFu);
        canvas[i * 4u + 3] = 255;
    }

    const uint32_t board_width =
        STRONGHOLD_GM1_TILE_WIDTH * TILE_DEMO_COLUMNS + STRONGHOLD_GM1_TILE_WIDTH / 2u;
    const uint32_t board_height =
        STRONGHOLD_GM1_TILE_HEIGHT + (TILE_DEMO_ROWS - 1u) *
        (STRONGHOLD_GM1_TILE_HEIGHT / 2u);
    // Zoom around the map centre. The 40x40 field is wider than one screen,
    // like the real isometric map; the centred viewport shows a moving slice.
    const int32_t origin_x =
        ((int32_t)TILE_DEMO_CANVAS_WIDTH - (int32_t)board_width * TILE_DEMO_SCALE) / 2;
    const int32_t origin_y =
        ((int32_t)TILE_DEMO_CANVAS_HEIGHT - (int32_t)board_height * TILE_DEMO_SCALE) / 2;

    // Deterministic tile selection keeps the visual regression reproducible.
    uint32_t random_state = 0x53485254u;
    const uint32_t land_tile_count =
        tileset.tile_count < 9u ? tileset.tile_count : 9u;
    for (uint32_t row = 0; row < TILE_DEMO_ROWS; ++row) {
        for (uint32_t column = 0; column < TILE_DEMO_COLUMNS; ++column) {
            random_state = random_state * 1664525u + 1013904223u;
            // Sourcehold's original random-map path selects land tile IDs 0..8.
            const uint32_t tile_index = random_state % land_tile_count;
            const uint8_t *tile =
                tileset.rgba + (size_t)tile_index * STRONGHOLD_GM1_TILE_RGBA_BYTES;

            const int32_t tile_x = origin_x +
                ((int32_t)column * STRONGHOLD_GM1_TILE_WIDTH +
                 ((row & 1u) == 0 ? STRONGHOLD_GM1_TILE_WIDTH / 2 : 0)) *
                TILE_DEMO_SCALE;
            const int32_t tile_y = origin_y +
                (int32_t)row * (STRONGHOLD_GM1_TILE_HEIGHT / 2) * TILE_DEMO_SCALE;

            for (uint32_t y = 0; y < STRONGHOLD_GM1_TILE_HEIGHT; ++y) {
                for (uint32_t x = 0; x < STRONGHOLD_GM1_TILE_WIDTH; ++x) {
                    const size_t source = ((size_t)y * STRONGHOLD_GM1_TILE_WIDTH + x) * 4u;
                    if (tile[source + 3] == 0)
                        continue;

                    for (uint32_t scale_y = 0; scale_y < TILE_DEMO_SCALE; ++scale_y) {
                        for (uint32_t scale_x = 0; scale_x < TILE_DEMO_SCALE; ++scale_x) {
                            const int32_t destination_x = tile_x +
                                (int32_t)x * TILE_DEMO_SCALE + (int32_t)scale_x;
                            const int32_t destination_y = tile_y +
                                (int32_t)y * TILE_DEMO_SCALE + (int32_t)scale_y;
                            if (destination_x < 0 || destination_y < 0 ||
                                destination_x >= TILE_DEMO_CANVAS_WIDTH ||
                                destination_y >= TILE_DEMO_CANVAS_HEIGHT)
                                continue;

                            const size_t destination =
                                ((size_t)destination_y * TILE_DEMO_CANVAS_WIDTH +
                                 (size_t)destination_x) * 4u;
                            memcpy(canvas + destination, tile + source, 4u);
                        }
                    }
                }
            }
        }
    }

    const bool uploaded = upload_rgba_image(
        "game:/data/gm/tile_land8.gm1",
        "GM1 tile demo",
        TILE_DEMO_CANVAS_WIDTH,
        TILE_DEMO_CANVAS_HEIGHT,
        canvas,
        canvas_bytes,
        image);

    free(canvas);
    xsdk_log_write(
        "tile demo: %s, %u source diamonds arranged as %ux%u isometric grid",
        uploaded ? "ready" : "upload failed",
        (unsigned)tileset.tile_count,
        (unsigned)TILE_DEMO_COLUMNS,
        (unsigned)TILE_DEMO_ROWS);
    stronghold_gm1_tileset_free(&tileset);
    return uploaded;
}

static bool init_tgx_renderer(TgxRenderer *renderer)
{
    NTSTATUS status = xsdk_shader_load(
        &renderer->vertex, tgx_vert.container, tgx_vert.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_load(
            &renderer->pixel, tgx_frag.container, tgx_frag.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_set_vertex_layout(
            &renderer->vertex,
            vertex_layout,
            (uint32_t)(sizeof(vertex_layout) / sizeof(vertex_layout[0])),
            (const uint32_t[]){ QUAD_FLOATS * 4u });

    if (!NT_SUCCESS(status)) {
        xsdk_log_write("tgx: shader setup failed: 0x%08X", (unsigned)status);
        return false;
    }

    renderer->vertices = xsdk_gpu_alloc(QUAD_VERTEX_BYTES);
    if (renderer->vertices == NULL) {
        xsdk_log_write("tgx: vertex buffer allocation failed");
        return false;
    }

    renderer->ready = true;
    return true;
}

static void write_quad_vertices(
    volatile uint32_t *gpu_vertices,
    uint32_t image_width,
    uint32_t image_height,
    uint32_t screen_width,
    uint32_t screen_height)
{
    const float image_aspect = (float)image_width / (float)image_height;
    const float screen_aspect = (float)screen_width / (float)screen_height;
    float half_width = 1.0f;
    float half_height = 1.0f;

    if (image_aspect > screen_aspect)
        half_height = screen_aspect / image_aspect;
    else
        half_width = image_aspect / screen_aspect;

    // Position x/y, then u/v; row zero of the TGX is mapped to the top of the quad.
    const float vertices[QUAD_VERTICES][QUAD_FLOATS] = {
        { -half_width,  half_height, 0.0f, 0.0f },
        {  half_width,  half_height, 1.0f, 0.0f },
        { -half_width, -half_height, 0.0f, 1.0f },
        { -half_width, -half_height, 0.0f, 1.0f },
        {  half_width,  half_height, 1.0f, 0.0f },
        {  half_width, -half_height, 1.0f, 1.0f }
    };
    uint32_t words[QUAD_VERTEX_BYTES / 4u];
    memcpy(words, vertices, sizeof(vertices));

    for (uint32_t i = 0; i < QUAD_VERTEX_BYTES / 4u; ++i)
        gpu_vertices[i] = words[i];

    xsdk_gpu_invalidate(xsdk_gpu_address(gpu_vertices), QUAD_VERTEX_BYTES);
}


static void write_quad_vertices_full(volatile uint32_t *gpu_vertices)
{
    const float vertices[QUAD_VERTICES][QUAD_FLOATS] = {
        { -1.0f,  1.0f, 0.0f, 0.0f },
        {  1.0f,  1.0f, 1.0f, 0.0f },
        { -1.0f, -1.0f, 0.0f, 1.0f },
        { -1.0f, -1.0f, 0.0f, 1.0f },
        {  1.0f,  1.0f, 1.0f, 0.0f },
        {  1.0f, -1.0f, 1.0f, 1.0f }
    };
    uint32_t words[QUAD_VERTEX_BYTES / 4u];
    memcpy(words, vertices, sizeof(vertices));

    for (uint32_t i = 0; i < QUAD_VERTEX_BYTES / 4u; ++i)
        gpu_vertices[i] = words[i];

    xsdk_gpu_invalidate(xsdk_gpu_address(gpu_vertices), QUAD_VERTEX_BYTES);
}

static void draw_frame(
    const TgxRenderer *renderer,
    const StrongholdImage *image,
    uint32_t address,
    uint32_t width,
    uint32_t height,
    const char *overlay,
    const float uv_rect[4],
    uint32_t clear_argb)
{
    xsdk_gpu_set_target(width, height);

    if (image->loaded && renderer->ready) {
        xsdk_gpu_set_shaders(&renderer->vertex, &renderer->pixel);
        xsdk_built_shader_set_literals(&tgx_vert);
        xsdk_built_shader_set_literals(&tgx_frag);
        xsdk_gpu_set_vertex_constants(TGX_VERT_PUSH, uv_rect, TGX_VERT_PUSH_REGISTERS);
        xsdk_gpu_set_texture(TGX_FRAG_SAMPLER_0_0, &image->texture, &image->sampler);
        xsdk_gpu_set_vertices(0, xsdk_gpu_address(renderer->vertices), QUAD_VERTEX_BYTES);
        xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, QUAD_VERTICES);
    }

    // One colour per frame: this also exercises XSDK's Cyrillic-capable text atlas.
    xsdk_text_draw(24, 24, 1, TEXT_ARGB, overlay);
    xsdk_gpu_resolve(address, width, height, clear_argb);
}

static void release_renderer(TgxRenderer *renderer)
{
    if (renderer->vertices != NULL) {
        xsdk_gpu_free(renderer->vertices);
        renderer->vertices = NULL;
    }
    if (renderer->pixel.microcode != NULL)
        xsdk_shader_free(&renderer->pixel);
    if (renderer->vertex.microcode != NULL)
        xsdk_shader_free(&renderer->vertex);
    renderer->ready = false;
}

static void release_image(StrongholdImage *image)
{
    if (image->loaded) {
        xsdk_texture_free(&image->texture);
        image->loaded = false;
    }
}

int main(void)
{
    xsdk_log_write("Stronghold Xbox 360 port: native XEX2 / Xenos renderer / XAM input.");

    NTSTATUS status = xsdk_splash_show(SPLASH_MS);
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: splash returned 0x%08X", (unsigned)status);

    status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
        return 1;
    }

    const uint64_t startup_start_us = gpu_time_us();

    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_text_open failed: 0x%08X", (unsigned)status);
        (void)xsdk_gpu_close();
        return 1;
    }

    const StrongholdAssetProbe assets = stronghold_asset_probe();
    StrongholdImage image = { 0 };
    StrongholdImage map_preview_image = { 0 };
    StrongholdImage tile_demo_image = { 0 };
    TgxRenderer renderer = { 0 };

#if defined(STRONGHOLD_K2_DEMO_ONLY)
    // Keep references to fallback loaders so their shared decoder code remains
    // warning-clean; K2 deliberately boots directly into the GM1 tile view.
    if (false) {
        load_startup_image(&image);
        (void)load_first_map_preview(&map_preview_image);
    }
    (void)load_tile_demo_canvas(&tile_demo_image);
    xsdk_log_write(
        "K2: standalone GM1/Xenos demo; source=%s; synthetic tile arrangement, not a decoded MAP",
        tile_demo_image.loaded ? tile_demo_image.path : "(GM1 not found)");
#elif defined(STRONGHOLD_K3_MAP_ONLY)
    // K3 is limited to the independently decoded MAP preview. Gameplay layers
    // remain uninterpreted until G2 establishes their Stronghold semantics.
    if (false) {
        load_startup_image(&image);
        (void)load_tile_demo_canvas(&tile_demo_image);
    }
    (void)load_first_map_preview_profiled(&map_preview_image);
    xsdk_log_write("K3: preview-only; source=%s; no gameplay layer semantics",
                   map_preview_image.loaded ? map_preview_image.path : "(no MAP preview)");
#else
    load_startup_image(&image);
    (void)load_first_map_preview_profiled(&map_preview_image);
    (void)load_tile_demo_canvas(&tile_demo_image);
#endif
    if ((image.loaded || map_preview_image.loaded || tile_demo_image.loaded) &&
        !init_tgx_renderer(&renderer)) {
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&tile_demo_image);
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_present_open failed: 0x%08X", (unsigned)status);
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&tile_demo_image);
        xsdk_text_close();
        (void)xsdk_gpu_close();
        return 1;
    }

    xsdk_log_write("PERF_STARTUP elapsed_us=%llu",
                   (unsigned long long)(gpu_time_us() - startup_start_us));

#if defined(STRONGHOLD_K2_DEMO_ONLY)
    bool show_map_preview = false;
    bool show_tile_demo = tile_demo_image.loaded;
#elif defined(STRONGHOLD_K3_MAP_ONLY)
    bool show_map_preview = map_preview_image.loaded;
    bool show_tile_demo = false;
#else
    bool show_map_preview = !image.loaded && map_preview_image.loaded;
    bool show_tile_demo =
        !image.loaded && !map_preview_image.loaded && tile_demo_image.loaded;
#endif
    StrongholdCamera camera_state = { 0 };
    stronghold_camera_zoom_reset(&camera_state);
    if (tile_demo_image.loaded) {
        const int32_t max_camera_x =
            (int32_t)tile_demo_image.width -
            (int32_t)camera_view_extent(width, tile_demo_image.width, camera_state.zoom_q16);
        const int32_t max_camera_y =
            (int32_t)tile_demo_image.height -
            (int32_t)camera_view_extent(height, tile_demo_image.height, camera_state.zoom_q16);
        stronghold_camera_center(&camera_state, max_camera_x, max_camera_y);
    }

    const StrongholdImage *active_image = show_tile_demo ? &tile_demo_image :
        (show_map_preview ? &map_preview_image : &image);
    if (active_image->loaded && renderer.ready) {
        if (show_tile_demo)
            write_quad_vertices_full(renderer.vertices);
        else
            write_quad_vertices(renderer.vertices, active_image->width, active_image->height, width, height);
    }

    char overlay[512];
    build_overlay(overlay, sizeof(overlay), &assets, active_image);

    xsdk_log_write(
        "assets: data=%s core-folders=%u/6",
        assets.data_dir_found ? "found" : "missing",
        (unsigned)assets.core_dirs_found);
    xsdk_log_write(
        "assets: stronghold.mlb=%s entries=%u sample=%s",
        asset_status(assets.mlb_found, assets.mlb_valid),
        (unsigned)assets.mlb_entries,
        assets.mlb_preview[0] != '\0' ? assets.mlb_preview : "(none)");
    xsdk_log_write(
        "assets: sh.tex=%s sections=%u strings=%u sample=%s",
        asset_status(assets.tex_found, assets.tex_valid),
        (unsigned)assets.tex_sections,
        (unsigned)assets.tex_strings,
        assets.tex_preview[0] != '\0' ? assets.tex_preview : "(none)");

    xsdk_log_write(
#if defined(STRONGHOLD_K2_DEMO_ONLY)
        "K2: display=%ux%u; GM1 tile demo=%s; Back=exit",
#elif defined(STRONGHOLD_K3_MAP_ONLY)
        "K3: display=%ux%u; MAP preview=%s; Back=exit",
#else
        "probe: display=%ux%u; active image=%s; Y=terrain X=map; Back=exit",
#endif
        (unsigned)width,
        (unsigned)height,
        active_image->loaded ? active_image->path : "(not found)");

    StrongholdFrameProfile frame_profile;
    stronghold_frame_profile_init(&frame_profile, gpu_time_us());
    uint64_t last_memory_sample_us = gpu_time_us();
    bool input_seen = false;
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
    bool y_was_down = false;
    bool x_was_down = false;
    bool b_was_down = false;
#endif
    bool a_was_down = false;
    bool running = true;
    while (running) {
        uint32_t clear = CLEAR_ARGB;
        INPUT_STATE input = { 0 };

        if (XamInputGetState(0, 0, &input) == ERROR_SUCCESS) {
            input_seen = true;
            if ((input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0)
                running = false;

#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY)
            const bool a_down = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
#else
            const bool y_down = (input.gamepad.buttons & INPUT_GAMEPAD_Y) != 0;
            const bool x_down = (input.gamepad.buttons & INPUT_GAMEPAD_X) != 0;
            const bool a_down = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
            const bool b_down = (input.gamepad.buttons & INPUT_GAMEPAD_B) != 0;
#endif
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY)
            const bool toggle_terrain = false;
            const bool toggle_map = false;
            const bool show_startup = false;
#else
            const bool toggle_terrain = y_down && !y_was_down && tile_demo_image.loaded;
            const bool toggle_map = x_down && !x_was_down && map_preview_image.loaded;
            const bool show_startup = b_down && !b_was_down && image.loaded;
#endif
            const bool recenter_camera = a_down && !a_was_down && tile_demo_image.loaded;

            if (toggle_terrain || toggle_map || show_startup) {
                const NTSTATUS fence_status = xsdk_gpu_wait(
                    xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
                if (NT_SUCCESS(fence_status)) {
                    if (toggle_terrain) {
                        show_tile_demo = !show_tile_demo;
                        if (show_tile_demo)
                            show_map_preview = false;
                        else if (!image.loaded && map_preview_image.loaded)
                            show_map_preview = true;
                    } else if (toggle_map) {
                        show_map_preview = !show_map_preview;
                        if (show_map_preview)
                            show_tile_demo = false;
                        else if (!image.loaded && tile_demo_image.loaded)
                            show_tile_demo = true;
                    } else {
                        show_tile_demo = false;
                        show_map_preview = false;
                    }

                    active_image = show_tile_demo ? &tile_demo_image :
                        (show_map_preview ? &map_preview_image : &image);
                    if (active_image->loaded && renderer.ready) {
                        if (show_tile_demo)
                            write_quad_vertices_full(renderer.vertices);
                        else
                            write_quad_vertices(
                                renderer.vertices,
                                active_image->width,
                                active_image->height,
                                width,
                                height);
                    }
                    build_overlay(overlay, sizeof(overlay), &assets, active_image);
                    xsdk_log_write(
                        "asset view: %s",
                        show_tile_demo ? "GM1 TERRAIN" :
                        (show_map_preview ? "MAP PREVIEW" : "STARTUP ART"));
                } else {
                    xsdk_log_write(
                        "asset view: GPU fence wait failed: 0x%08X",
                        (unsigned)fence_status);
                }
            }
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
            y_was_down = y_down;
            x_was_down = x_down;
            b_was_down = b_down;
#endif
            a_was_down = a_down;

            if (show_tile_demo) {
                const uint16_t buttons = input.gamepad.buttons;
                const int32_t zoom_axis = (buttons & 0x0100u) != 0u
                    ? -shape_stick_axis(input.gamepad.thumb_ry) : 0;
                stronghold_camera_zoom_step(&camera_state, zoom_axis, 512);

                const uint32_t view_width = camera_view_extent(
                    width, tile_demo_image.width, camera_state.zoom_q16);
                const uint32_t view_height = camera_view_extent(
                    height, tile_demo_image.height, camera_state.zoom_q16);
                const int32_t max_x = (int32_t)(tile_demo_image.width - view_width);
                const int32_t max_y = (int32_t)(tile_demo_image.height - view_height);
                if (recenter_camera)
                    stronghold_camera_center(&camera_state, max_x, max_y);

                // LT continuously accelerates camera pan from 4 to 30 pixels/frame.
                const int32_t speed = 4 +
                    ((int32_t)input.gamepad.left_trigger * 26) / 255;
                const int32_t stick_x = shape_stick_axis(input.gamepad.thumb_lx);
                const int32_t stick_y = shape_stick_axis(input.gamepad.thumb_ly);
                // XInput D-pad masks: up=1, down=2, left=4, right=8.
                const int32_t dpad_x =
                    ((buttons & 0x0008u) ? 1 : 0) - ((buttons & 0x0004u) ? 1 : 0);
                const int32_t dpad_y =
                    ((buttons & 0x0002u) ? 1 : 0) - ((buttons & 0x0001u) ? 1 : 0);
                const int32_t dpad_scale = (dpad_x && dpad_y) ? 707 : 1000;
                int32_t axis_x = stick_x + dpad_x * 600 * dpad_scale / 1000;
                int32_t axis_y = -stick_y + dpad_y * 600 * dpad_scale / 1000;
                if (axis_x < -1000) axis_x = -1000;
                if (axis_x > 1000) axis_x = 1000;
                if (axis_y < -1000) axis_y = -1000;
                if (axis_y > 1000) axis_y = 1000;
                stronghold_camera_step(
                    &camera_state, axis_x, axis_y, speed, max_x, max_y);
            }
        }

        if (!running)
            break;

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("probe: xsdk_present_begin failed: 0x%08X", (unsigned)status);
            break;
        }

        float uv_rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        if (show_tile_demo && tile_demo_image.loaded) {
            const uint32_t view_width = camera_view_extent(
                width, tile_demo_image.width, camera_state.zoom_q16);
            const uint32_t view_height = camera_view_extent(
                height, tile_demo_image.height, camera_state.zoom_q16);
            uint32_t source_x = (uint32_t)camera_state.x;
            uint32_t source_y = (uint32_t)camera_state.y;
            const uint32_t max_x = tile_demo_image.width - view_width;
            const uint32_t max_y = tile_demo_image.height - view_height;
            if (source_x > max_x) source_x = max_x;
            if (source_y > max_y) source_y = max_y;
            uv_rect[0] = (float)source_x / (float)tile_demo_image.width;
            uv_rect[1] = (float)source_y / (float)tile_demo_image.height;
            uv_rect[2] = (float)(source_x + view_width) / (float)tile_demo_image.width;
            uv_rect[3] = (float)(source_y + view_height) / (float)tile_demo_image.height;
        }
        draw_frame(&renderer, active_image, address, width, height, overlay, uv_rect, clear);
        xsdk_present_end();

        const uint64_t frame_now_us = gpu_time_us();
        StrongholdFrameReport frame_report;
        if (stronghold_frame_profile_record(&frame_profile, frame_now_us, &frame_report)) {
            xsdk_log_write(
                "PERF_FRAME_WINDOW frames=%u elapsed_us=%llu fps_milli=%llu "
                "avg_frame_us=%u max_frame_us=%u freezes_gt_50ms=%u",
                (unsigned)frame_report.frames,
                (unsigned long long)frame_report.elapsed_us,
                (unsigned long long)frame_report.fps_milli,
                (unsigned)frame_report.average_frame_us,
                (unsigned)frame_report.max_frame_us,
                (unsigned)frame_report.freezes_gt_50ms);
        }

        if (frame_now_us - last_memory_sample_us >= 300000000u) {
            MM_QUERY_STATISTICS_RESULT memory = { .size = sizeof(memory) };
            const NTSTATUS memory_status = MmQueryStatistics(&memory);
            if (NT_SUCCESS(memory_status)) {
                xsdk_log_write(
                    "PERF_MEMORY title_physical_bytes=%llu title_heap_bytes=%llu",
                    (unsigned long long)memory.title.physical_pages * 4096u,
                    (unsigned long long)memory.title.heap_pages * 4096u);
            } else {
                xsdk_log_write("PERF_MEMORY_QUERY_FAIL status=0x%08X",
                               (unsigned)memory_status);
            }
            last_memory_sample_us = frame_now_us;
        }
    }

    xsdk_present_close();
    const NTSTATUS fence_status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
    if (!NT_SUCCESS(fence_status))
        xsdk_log_write("probe: final GPU fence wait failed: 0x%08X", (unsigned)fence_status);

    release_renderer(&renderer);
    release_image(&image);
    release_image(&map_preview_image);
    release_image(&tile_demo_image);
    xsdk_text_close();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: xsdk_gpu_close failed: 0x%08X", (unsigned)status);

    xsdk_log_write("probe: controller state %s; finished", input_seen ? "received" : "not received");
    return NT_SUCCESS(fence_status) && NT_SUCCESS(status) ? 0 : 1;
}