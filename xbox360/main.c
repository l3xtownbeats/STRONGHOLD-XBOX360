// Native Xbox 360 Stronghold asset probe and first SHBE/MAP renderer.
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
#elif defined(STRONGHOLD_XENIA_PROFILE)
#include "StrongholdXeniaProfile_shaders.h"
#else
#include "StrongholdXbox360_shaders.h"
#endif
#include "asset_probe.h"
#include "baked_atlas_pages.h"
#include "camera.h"
#include "../game/campaign_text.h"
#include "../game/main_menu_text.h"
#include "display_fit.h"
#include "crash_handler.h"
#include "frame_profile.h"
#include "monotonic_clock.h"
#include "map_decode.h"
#include "map_gpu.h"
#include "map_preview_mesh.h"
#include "map_directory.h"
#include "map_tiles.h"
#include "localization_runtime.h"
#include "platform_file.h"
#include "resource_budget.h"
#include "rts_input.h"
#include "rts_xam_adapter.h"
#include "rts_world.h"
#include "shbe_decode.h"
#include "xenos_draw.h"
#if defined(STRONGHOLD_XENIA_PROFILE)
#include "xenia_headless_present.h"
static StrongholdXeniaPresent xenia_present_state;
#endif
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/xam.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/splash.h"
#include "xsdk/text.h"
#include "xsdk/texture.h"
#if defined(STRONGHOLD_XENIA_PROFILE)
#include "xsdk/thread.h"
#endif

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
    MAX_MAP_FILE_BYTES = 8 * 1024 * 1024,
    MAX_MAP_SECTION_BYTES = 8 * 1024 * 1024,
    MAX_BAKED_IMAGE_FILE_BYTES = 8 * 1024 * 1024,
#if defined(STRONGHOLD_XENIA_PROFILE)
    XENIA_PROFILE_FRAME_INTERVAL_US = 16667,
    XENIA_PROFILE_GPU_SAMPLE_INTERVAL_US = 5000000
#endif
};

typedef struct {
    XsdkTexture texture;
    XsdkSamplerState sampler;
    uint32_t width;
    uint32_t height;
    uint32_t budget_bytes;
    char path[256];
    bool loaded;
} StrongholdImage;

static StrongholdTextureBudget runtime_texture_budget;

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

static const char *const startup_baked_images[] = {
    "game:/data/bake/sh1-background-720p.shbe",
    "game:/data/bake/startup-screen-hd.shbe",
    "game:/data/bake/frontend-background-720p.shbe",
    "game:/data/bake/frontend-main.shbe",
    "game:/data/bake/frontend-loading-hd.shbe",
    "game:/data/bake/frontend-main-alt-hd.shbe",
    "game:/data/bake/interface-buttons-extra-atlas.shbe",
    "game:/data/bake/victory-military-small-hd.shbe",
    "game:/data/bake/victory-banquet-hd.shbe",
    "game:/data/bake/de-campaign-map-1080p.shbe",
    "game:/data/bake/de-siege-trail-map-1080p.shbe",
    "game:/data/bake/de-siege-trail-map2-1080p.shbe",
    "game:/data/bake/de-victory-military-small-1080p.shbe",
    "game:/data/bake/de-victory-banquet-1080p.shbe",
    "game:/data/bake/de-firefly-logo-1080p.shbe",
    "game:/data/bake/de-stronghold-sh-logo-720p.shbe",
    "game:/data/bake/startup-screen.shbe",
    "game:/data/bake/logo1.shbe"
};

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

typedef struct {
    uint16_t section;
    uint32_t record;
    bool valid;
} StrongholdLocalizationCursor;

static bool localization_cursor_select_section(
    const StrongholdRuntimeLocalization *localization,
    StrongholdLocalizationCursor *cursor,
    uint16_t start_section,
    int32_t direction)
{
    if (localization == NULL || !localization->ready || cursor == NULL ||
        (direction != 1 && direction != -1))
        return false;

    char candidate_text[160];
    const uint32_t section_count = STRONGHOLD_TEX_FILE_SECTION_COUNT;
    start_section = (uint16_t)(start_section % section_count);
    for (uint32_t step = 0u; step < section_count; ++step) {
        uint32_t candidate = 0u;
        if (direction > 0) {
            candidate = (uint32_t)start_section + step;
            if (candidate >= section_count)
                candidate -= section_count;
        } else if ((uint32_t)start_section >= step) {
            candidate = (uint32_t)start_section - step;
        } else {
            candidate = section_count - (step - (uint32_t)start_section);
        }

        uint32_t record = 0u;
        if (!stronghold_localization_find_russian_tex_utf8(
                &localization->localization,
                (uint16_t)candidate, 0u, 1,
                candidate_text, sizeof(candidate_text), &record))
            continue;

        cursor->section = (uint16_t)candidate;
        cursor->record = record;
        cursor->valid = true;
        return true;
    }
    cursor->valid = false;
    return false;
}

static bool localization_cursor_step_section(
    const StrongholdRuntimeLocalization *localization,
    StrongholdLocalizationCursor *cursor,
    int32_t direction)
{
    if (cursor == NULL || !cursor->valid ||
        (direction != 1 && direction != -1))
        return false;

    uint32_t start = cursor->section;
    if (direction > 0) {
        ++start;
        if (start >= STRONGHOLD_TEX_FILE_SECTION_COUNT)
            start = 0u;
    } else {
        start = start == 0u
            ? STRONGHOLD_TEX_FILE_SECTION_COUNT - 1u
            : start - 1u;
    }
    return localization_cursor_select_section(
        localization, cursor, (uint16_t)start, direction);
}

static bool localization_cursor_step_record(
    const StrongholdRuntimeLocalization *localization,
    StrongholdLocalizationCursor *cursor,
    int32_t direction)
{
    if (localization == NULL || !localization->ready ||
        cursor == NULL || !cursor->valid ||
        (direction != 1 && direction != -1))
        return false;

    const StrongholdTexSectionRange range =
        localization->localization.tex.sections[cursor->section];
    if (range.record_count == 0u)
        return false;

    uint32_t start = cursor->record;
    if (direction > 0) {
        ++start;
        if (start >= range.record_count)
            start = 0u;
    } else {
        start = start == 0u ? range.record_count - 1u : start - 1u;
    }

    char candidate_text[160];
    uint32_t record = 0u;
    if (!stronghold_localization_find_russian_tex_utf8(
            &localization->localization, cursor->section,
            start, direction, candidate_text, sizeof(candidate_text), &record))
        return false;

    cursor->record = record;
    return true;
}

typedef struct {
    uint32_t record;
    bool valid;
} StrongholdMlbCursor;

static bool mlb_cursor_select(
    const StrongholdRuntimeLocalization *localization,
    StrongholdMlbCursor *cursor,
    uint32_t start_record,
    int32_t direction)
{
    if (localization == NULL || !localization->ready || cursor == NULL ||
        (direction != 1 && direction != -1))
        return false;

    uint32_t record = 0u;
    char preview[160];
    if (!stronghold_localization_find_russian_mlb_utf8(
            &localization->localization, start_record, direction,
            preview, sizeof(preview), &record)) {
        cursor->valid = false;
        return false;
    }
    cursor->record = record;
    cursor->valid = true;
    return true;
}

static bool mlb_cursor_step(
    const StrongholdRuntimeLocalization *localization,
    StrongholdMlbCursor *cursor,
    uint32_t stride,
    int32_t direction)
{
    if (localization == NULL || !localization->ready || cursor == NULL ||
        !cursor->valid || (direction != 1 && direction != -1))
        return false;

    const uint32_t count = localization->localization.mlb.record_count;
    if (count == 0u)
        return false;
    stride %= count;
    uint32_t start = cursor->record;
    if (direction > 0) {
        start += stride;
        if (start >= count)
            start -= count;
    } else if (start >= stride) {
        start -= stride;
    } else {
        start = count - (stride - start);
    }
    return mlb_cursor_select(localization, cursor, start, direction);
}

static void append_preview_ellipsis(
    char *text,
    size_t capacity,
    bool truncated)
{
    static const char ellipsis[] = "\xE2\x80\xA6";
    if (text == NULL || !truncated || capacity < sizeof(ellipsis))
        return;
    const size_t used = strlen(text);
    if (used <= capacity && sizeof(ellipsis) <= capacity - used)
        memcpy(text + used, ellipsis, sizeof(ellipsis));
}

static void build_overlay(
    char *buffer,
    size_t buffer_size,
    const StrongholdAssetProbe *assets,
    const StrongholdRuntimeLocalization *localization,
    const StrongholdLocalizationCursor *cursor,
    const StrongholdMlbCursor *mlb_cursor,
    bool browsing_mlb,
    StrongholdMainMenuItem focused_menu_item,
    const StrongholdImage *image)
{
    char main_menu_label_text[STRONGHOLD_MAIN_MENU_ITEM_COUNT][64];
    const char *main_menu_labels[STRONGHOLD_MAIN_MENU_ITEM_COUNT];
    for (unsigned item = 0u;
         item < (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT;
         ++item) {
        (void)snprintf(main_menu_label_text[item],
                       sizeof(main_menu_label_text[item]), "НЕТ");
        main_menu_labels[item] = main_menu_label_text[item];
    }
    char building_text[96] = "НЕТ";
    char unit_text[96] = "НЕТ";
    char mlb_text[96] = "НЕТ";
    char campaign_brief[96] = "НЕТ";
    char campaign_objectives[96] = "НЕТ";
    char campaign_hint[96] = "НЕТ";
    char selected_text[160] = "НЕТ";
    char selected_location[32] = "SH.TEX";
    if (browsing_mlb && mlb_cursor != NULL && mlb_cursor->valid) {
        (void)snprintf(selected_location, sizeof(selected_location),
                       "MLB #%u", (unsigned)mlb_cursor->record);
    } else if (cursor != NULL && cursor->valid) {
        (void)snprintf(selected_location, sizeof(selected_location),
                       "TEX %u/%u", (unsigned)cursor->section,
                       (unsigned)cursor->record);
    }
    const bool russian_ready = localization != NULL && localization->ready;
    if (russian_ready) {
        /*
         * Resolve each original front-end command from its semantic HD TEX
         * key. Do not substitute a generic first-Russian-string sample.
         */
        for (unsigned item = 0u;
             item < (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT;
             ++item) {
            if (!stronghold_main_menu_text_get_utf8(
                    &localization->localization,
                    (StrongholdMainMenuItem)item,
                    main_menu_label_text[item],
                    sizeof(main_menu_label_text[item]), NULL)) {
                (void)snprintf(main_menu_label_text[item],
                               sizeof(main_menu_label_text[item]), "НЕТ");
            }
        }
        (void)stronghold_localization_get_first_russian_tex_utf8(
            &localization->localization, STRONGHOLD_TEX_BUILDINGS,
            building_text, sizeof(building_text), NULL);
        (void)stronghold_localization_get_first_russian_tex_utf8(
            &localization->localization, STRONGHOLD_TEX_UNIT_TYPES,
            unit_text, sizeof(unit_text), NULL);
        (void)stronghold_localization_get_first_russian_mlb_utf8(
            &localization->localization,
            mlb_text, sizeof(mlb_text), NULL);
        bool brief_truncated = false;
        bool objectives_truncated = false;
        bool hint_truncated = false;
        if (stronghold_campaign_text_get_preview_utf8(
                &localization->localization, STRONGHOLD_CAMPAIGN_MILITARY,
                1u, STRONGHOLD_CAMPAIGN_TEXT_BRIEF,
                campaign_brief, sizeof(campaign_brief) - 4u, NULL,
                &brief_truncated)) {
            append_preview_ellipsis(
                campaign_brief, sizeof(campaign_brief), brief_truncated);
        }
        if (stronghold_campaign_text_get_preview_utf8(
                &localization->localization, STRONGHOLD_CAMPAIGN_MILITARY,
                1u, STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES,
                campaign_objectives, sizeof(campaign_objectives) - 4u, NULL,
                &objectives_truncated)) {
            append_preview_ellipsis(
                campaign_objectives, sizeof(campaign_objectives), objectives_truncated);
        }
        if (stronghold_campaign_text_get_preview_utf8(
                &localization->localization, STRONGHOLD_CAMPAIGN_MILITARY,
                1u, STRONGHOLD_CAMPAIGN_TEXT_HINTS,
                campaign_hint, sizeof(campaign_hint) - 4u, NULL,
                &hint_truncated)) {
            append_preview_ellipsis(
                campaign_hint, sizeof(campaign_hint), hint_truncated);
        }
        bool complete = false;
        if (browsing_mlb && mlb_cursor != NULL && mlb_cursor->valid) {
            complete = stronghold_localization_get_mlb_utf8(
                &localization->localization, mlb_cursor->record,
                selected_text, sizeof(selected_text) - 4u, NULL);
        } else if (cursor != NULL && cursor->valid) {
            complete = stronghold_localization_get_tex_utf8(
                &localization->localization, cursor->section, cursor->record,
                selected_text, sizeof(selected_text) - 4u, NULL);
        }
        if (selected_text[0] == '\0') {
            (void)snprintf(selected_text, sizeof(selected_text), "НЕТ");
        } else if (!complete) {
            const size_t used = strlen(selected_text);
            if (used + sizeof("\xE2\x80\xA6") <= sizeof(selected_text)) {
                memcpy(selected_text + used, "\xE2\x80\xA6", sizeof("\xE2\x80\xA6"));
            }
        }
    }

    const unsigned tex_ru = russian_ready
        ? (unsigned)localization->audit.tex_cyrillic_records : 0u;
    const unsigned tex_total = russian_ready
        ? (unsigned)localization->audit.tex_nonempty_records : 0u;
    const unsigned mlb_ru = russian_ready
        ? (unsigned)localization->audit.mlb_cyrillic_records : 0u;
    const unsigned mlb_total = russian_ready
        ? (unsigned)localization->audit.mlb_nonempty_records : 0u;

    (void)snprintf(
        buffer,
        buffer_size,
        "ЦИТАДЕЛЬ / XBOX 360\n"
        "РУССКАЯ ЛОКАЛИЗАЦИЯ — ПРОВЕРКА\n"
        "ДАННЫЕ: %s  ПАПКИ: %u/6\n"
        "TEX: %u/%u РУССКИХ СТРОК\n"
        "MLB: %u/%u РУССКИХ СТРОК\n"
        "ФРАГМЕНТ MLB: %s\n"
        "ТЕКСТ %s: %s\n"
        "КАМП.1 БРИФ: %s\n"
        "ЦЕЛЬ: %s\n"
        "ПОДСКАЗКА: %s\n"
        "МЕНЮ ВЫХОД: %s  ТИТРЫ: %s\n"
        "ОБУЧЕНИЕ: %s  БОЙ: %s\n"
        "ЭКОНОМИКА: %s  РЕДАКТОР: %s\n"
        "ЗАГРУЗКА: %s  НАСТРОЙКИ: %s\n"
        "ФОКУС МЕНЮ: [%u] %s\n"
        "ЗДАНИЯ: %s\n"
        "ЮНИТЫ: %s\n"
        "ЭКРАН: %s (%ux%u)\n"
#if defined(STRONGHOLD_K2_DEMO_ONLY)
        "АТЛАС: ПРОКРУТКА  LB+D-PAD: СТРАНИЦА\n"
        "LT: СКОРОСТЬ  A: ЦЕНТР  BACK: ВЫХОД",
#elif defined(STRONGHOLD_K3_MAP_ONLY)
        "ПРОСМОТР КАРТЫ — ИГРОВЫЕ СЛОИ НЕ ИНТЕРПРЕТИРУЮТСЯ\n"
        "BACK: ВЫХОД",
#else
        "Y: АТЛАС GM1  X: КАРТА  B: СЛЕДУЮЩИЙ ЭКРАН\n"
        "RB+Y: SH.TEX / MLB  RB+D-PAD: НАВИГАЦИЯ\n"
        "LB+ВВЕРХ/ВНИЗ: ФОКУС МЕНЮ  LB+A: ЗАПРОС ВЫБОРА\n"
        "LB+B: ПРЕДЫДУЩИЙ ЭКРАН\n"
        "LT/RT: СКОРОСТЬ  A: ЦЕНТР  BACK: ВЫХОД",
#endif
        russian_ready ? "ГОТОВО" : "НЕТ ДАННЫХ",
        (unsigned)assets->core_dirs_found,
        tex_ru, tex_total, mlb_ru, mlb_total,
        mlb_text, selected_location, selected_text,
        campaign_brief, campaign_objectives, campaign_hint,
        main_menu_labels[STRONGHOLD_MAIN_MENU_EXIT],
        main_menu_labels[STRONGHOLD_MAIN_MENU_CREDITS],
        main_menu_labels[STRONGHOLD_MAIN_MENU_TUTORIAL],
        main_menu_labels[STRONGHOLD_MAIN_MENU_COMBAT],
        main_menu_labels[STRONGHOLD_MAIN_MENU_ECONOMY],
        main_menu_labels[STRONGHOLD_MAIN_MENU_MAP_EDITOR],
        main_menu_labels[STRONGHOLD_MAIN_MENU_LOAD_GAME],
        main_menu_labels[STRONGHOLD_MAIN_MENU_SETTINGS],
        (unsigned)focused_menu_item,
        main_menu_labels[(unsigned)focused_menu_item],
        building_text, unit_text,
        image->loaded ? "ОТОБРАЖАЕТСЯ" : "НЕТ ФАЙЛА",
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
    // target. This keeps transparent baked RGBA pixels visually consistent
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

    /*
     * Initialise first: XSDK computes the exact tiled texture layout without
     * allocating memory. Its GPU allocator rounds every allocation to 64 KiB
     * large pages, so reserve that physical footprint before calling it.
     */
    memset(&image->texture, 0, sizeof(image->texture));
    const NTSTATUS status = xsdk_texture_init(
        &image->texture, XSDK_FORMAT_R8G8B8A8, width, height, 1, true);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("%s: xsdk_texture_init(%ux%u) failed: 0x%08X",
                       format_name, (unsigned)width, (unsigned)height, (unsigned)status);
        return false;
    }

    uint32_t allocation_bytes = 0u;
    if (!stronghold_texture_allocation_bytes(
            image->texture.size_bytes, &allocation_bytes)) {
        xsdk_log_write("%s: invalid Xenos texture allocation size=%u",
                       format_name, (unsigned)image->texture.size_bytes);
        memset(&image->texture, 0, sizeof(image->texture));
        return false;
    }
    if (!stronghold_texture_budget_reserve(
            &runtime_texture_budget, allocation_bytes)) {
        xsdk_log_write(
            "%s: texture budget exceeded layout=%u allocation=%u used=%u limit=%u; rejecting image",
            format_name, (unsigned)image->texture.size_bytes,
            (unsigned)allocation_bytes,
            (unsigned)runtime_texture_budget.used_bytes,
            (unsigned)STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
        memset(&image->texture, 0, sizeof(image->texture));
        return false;
    }
    image->budget_bytes = allocation_bytes;

    volatile uint32_t *texture_memory = xsdk_gpu_alloc(image->texture.size_bytes);
    if (texture_memory == NULL) {
        const bool released = stronghold_texture_budget_release(
            &runtime_texture_budget, image->budget_bytes);
        xsdk_log_write(
            "%s: xsdk_gpu_alloc(%u) failed; budget_release=%u used=%u",
            format_name, (unsigned)image->texture.size_bytes,
            (unsigned)released, (unsigned)runtime_texture_budget.used_bytes);
        image->budget_bytes = 0u;
        memset(&image->texture, 0, sizeof(image->texture));
        return false;
    }
    xsdk_texture_attach(&image->texture, texture_memory);

    xsdk_texture_upload(&image->texture, 0, rgba, width * 4u);
    xsdk_gpu_invalidate(image->texture.address, image->texture.size_bytes);

    /*
     * Xenos performs bilinear filtering in hardware. Use it only for full-screen
     * photographic backgrounds; keep game tiles, GM1 atlases, fonts and UI on
     * point sampling so original pixel edges and palette colours stay exact.
     */
    const bool smooth_background =
        strstr(path, "sh1-background-720p.shbe") != NULL ||
        strstr(path, "startup-screen-hd.shbe") != NULL ||
        strstr(path, "frontend-background-720p.shbe") != NULL;
    const XsdkSampler sampler = {
        .mag_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT,
        .min_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT,
        .mip_filter = XSDK_FILTER_POINT,
        .address_u = XSDK_ADDRESS_CLAMP,
        .address_v = XSDK_ADDRESS_CLAMP
    };
    xsdk_texture_sampler_state(&image->sampler, &sampler);

    image->width = width;
    image->height = height;
    (void)snprintf(image->path, sizeof(image->path), "%s", path);
    image->loaded = true;

    xsdk_log_write(
        "%s: uploaded %s (%ux%u rgba=%u gpu=%u budget_used=%u/%u)",
        format_name, path, (unsigned)width, (unsigned)height,
        (unsigned)rgba_bytes, (unsigned)image->budget_bytes,
        (unsigned)runtime_texture_budget.used_bytes,
        (unsigned)STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    return true;
}

#if defined(STRONGHOLD_XENIA_PROFILE)
static bool load_xenia_profile_fixture(StrongholdImage *image)
{
    enum { SIDE = 64u, PIXEL_BYTES = 4u };
    static uint8_t rgba[SIDE * SIDE * PIXEL_BYTES];
    for (uint32_t y = 0u; y < SIDE; ++y) {
        for (uint32_t x = 0u; x < SIDE; ++x) {
            const size_t offset = ((size_t)y * SIDE + x) * PIXEL_BYTES;
            const bool checker = (((x / 8u) ^ (y / 8u)) & 1u) != 0u;
            const bool diagonal = x == y || (x + y) == SIDE - 1u;
            rgba[offset + 0u] = diagonal ? 0xFFu : (checker ? 0x28u : 0xD8u);
            rgba[offset + 1u] = diagonal ? 0xFFu : (checker ? 0x50u : 0xB0u);
            rgba[offset + 2u] = diagonal ? 0xFFu : (checker ? 0xA0u : 0x38u);
            rgba[offset + 3u] = 0xFFu;
        }
    }
    return upload_rgba_image(
        "diagnostic:xenia-checkerboard",
        "Xenia diagnostic-only generated fixture",
        SIDE, SIDE, rgba, sizeof(rgba), image);
}
#endif


static uint8_t *read_asset_file(const char *path, size_t max_bytes, size_t *size_out)
{
    return stronghold_platform_read_file(path, max_bytes, size_out);
}

static bool load_shbe_image(
    const char *path,
    const char *format_name,
    StrongholdImage *image)
{
    size_t file_size = 0u;
    uint8_t *file_data = read_asset_file(
        path, MAX_BAKED_IMAGE_FILE_BYTES, &file_size);
    if (file_data == NULL)
        return false;

    StrongholdShbeImage baked = { 0 };
    if (!stronghold_shbe_decode_rgba8(file_data, file_size, &baked)) {
        xsdk_log_write("%s: rejected baked SHBE image %s", format_name, path);
        free(file_data);
        return false;
    }

    const bool uploaded = upload_rgba_image(
        path, format_name, baked.width, baked.height,
        baked.rgba, baked.rgba_bytes, image);
    free(file_data);
    return uploaded;
}

static bool load_first_map_preview(StrongholdImage *image);

static size_t startup_baked_image_count(void)
{
    return sizeof(startup_baked_images) / sizeof(startup_baked_images[0]);
}

static void load_startup_image(StrongholdImage *image, size_t *selected_index)
{
    const size_t count = startup_baked_image_count();
    for (size_t i = 0u; i < count; ++i) {
        if (load_shbe_image(startup_baked_images[i], "SHBE startup", image)) {
            if (selected_index != NULL)
                *selected_index = i;
            xsdk_log_write("HD_VISUAL_STARTUP_SELECTED index=%u path=%s",
                           (unsigned)i, image->path);
            return;
        }
    }
    xsdk_log_write("assets: no verified SHBE startup image found");
}

/* Replace one resident artwork texture only after the caller has waited for the GPU fence. */
static bool load_adjacent_startup_image(
    size_t current_index,
    bool forward,
    StrongholdImage *replacement,
    size_t *selected_index)
{
    const size_t count = startup_baked_image_count();
    if (replacement == NULL || selected_index == NULL || count < 2u ||
        current_index >= count)
        return false;

    for (size_t step = 1u; step < count; ++step) {
        const size_t candidate = forward
            ? (current_index + step) % count
            : (current_index + count - step) % count;
        if (load_shbe_image(startup_baked_images[candidate],
                            "SHBE HD visual", replacement)) {
            *selected_index = candidate;
            return true;
        }
    }
    return false;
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
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (layer.element_width == 1u) {
            StrongholdMapByteHistogram histogram;
            if (stronghold_map_tile_layer_histogram_u8(&layer, &histogram)) {
                xsdk_log_write(
                    "XENIA_MAP_U8_HIST section=%u count=%u min=%u max=%u "
                    "unique=%u zero=%u nonzero=%u value8=%u value255=%u",
                    (unsigned)section_id,
                    (unsigned)layer.element_count,
                    (unsigned)histogram.minimum,
                    (unsigned)histogram.maximum,
                    (unsigned)histogram.unique_count,
                    (unsigned)histogram.zero_count,
                    (unsigned)(layer.element_count - histogram.zero_count),
                    (unsigned)histogram.counts[8u],
                    (unsigned)histogram.counts[255u]);
            }
        }
#endif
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
    if (file_data == NULL) {
        xsdk_log_write("map: unable to open %s (limit=%u bytes)",
                       path, (unsigned)MAX_MAP_FILE_BYTES);
        return false;
    }

#ifndef STRONGHOLD_K3_MAP_ONLY
    /*
     * Keep preview rendering as a fallback, but also walk the real container
     * and validate candidate section payloads without assigning gameplay semantics.
     */
    StrongholdMapContainer container = { 0 };
    if (stronghold_map_container_parse(file_data, file_size, &container)) {
        static const struct {
            uint32_t section_id;
            uint8_t element_width;
        } tile_layers[] = {
            { 1001u, 2u }, /* candidate 2-byte stream; meaning pending G2 */
            { 1002u, 2u }, /* candidate 2-byte stream; meaning pending G2 */
            { 1003u, 4u }, /* candidate 4-byte stream; meaning pending G2 */
            { 1004u, 2u }, /* candidate 2-byte stream; meaning pending G2 */
            { 1005u, 1u }, /* candidate byte stream; semantic audit pending */
            { 1006u, 1u }, /* candidate byte stream; semantic audit pending */
            { 1008u, 2u }  /* candidate 2-byte stream; meaning pending */
#if defined(STRONGHOLD_XENIA_PROFILE)
            , { 1045u, 1u } /* candidate logical-height byte stream; verify on runtime MAP */
            , { 1049u, 1u } /* candidate building-type byte stream; verify on runtime MAP */
#endif
        };

        xsdk_log_write(
            "map: container valid (%u sections, %u directory slots, offset %u)",
            (unsigned)container.directory.section_count,
            (unsigned)container.directory.slot_count,
            (unsigned)container.directory_offset);
        uint16_t runtime_map_size = 0u;
        if (stronghold_map_directory_get_map_size(
                file_data, file_size, container.directory_offset,
                &container.directory, &runtime_map_size)) {
            xsdk_log_write(
                "map: section 1050 verified side=%u; centred origin candidate=%u (edge check pending)",
                (unsigned)runtime_map_size,
                (unsigned)((STRONGHOLD_MAP_TILE_SIDE - runtime_map_size) / 2u));
        } else {
            xsdk_log_write(
                "map: section 1050 absent/invalid; mission-sized RTS coordinates unavailable");
        }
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

static uint64_t runtime_time_us(void)
{
    static bool failure_logged;
    uint64_t now_us = 0u;
    if (!stronghold_monotonic_time_us(&now_us)) {
        if (!failure_logged)
            xsdk_log_write("runtime clock: CLOCK_MONOTONIC query failed; timing samples invalid");
        failure_logged = true;
        return 0u;
    }
    return now_us;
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
    const uint64_t start_us = runtime_time_us();
    const bool loaded = load_first_map_preview(image);
    const uint64_t elapsed_us = runtime_time_us() - start_us;
    xsdk_log_write("PERF_MAP_LOAD elapsed_us=%llu loaded=%u",
                   (unsigned long long)elapsed_us, (unsigned)loaded);
    return loaded;
}
#endif


static bool load_baked_tile_atlas_page(
    uint32_t page_index,
    StrongholdImage *image)
{
    char path[STRONGHOLD_BAKED_ATLAS_PATH_BYTES];
    if (!stronghold_baked_atlas_path(page_index, path, sizeof(path)))
        return false;
    return load_shbe_image(path, "GM1 baked atlas", image);
}

static bool load_baked_tile_atlas(StrongholdImage *image)
{
    return load_baked_tile_atlas_page(0u, image);
}

static bool baked_atlas_path_exists(const char *path, void *context)
{
    (void)context;
    return stronghold_platform_path_exists(path, false);
}

static void append_baked_atlas_page_label(
    char *overlay,
    size_t overlay_capacity,
    uint32_t page_index,
    uint32_t page_count)
{
    if (overlay == NULL || overlay_capacity == 0u || page_count <= 1u)
        return;

    const size_t used = strlen(overlay);
    if (used >= overlay_capacity)
        return;
    (void)snprintf(
        overlay + used,
        overlay_capacity - used,
        "\nATLAS PAGE %u/%u  LB + D-PAD: CHANGE PAGE",
        (unsigned)(page_index + 1u),
        (unsigned)page_count);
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
    StrongholdDisplayFit fit = { 0 };
    if (!stronghold_display_fit_compute(
            image_width, image_height, screen_width, screen_height, &fit))
        return;
    const float half_width = fit.half_width;
    const float half_height = fit.half_height;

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

static bool draw_map_preview_mesh(
    const TgxRenderer *renderer,
    const StrongholdImage *image,
    const StrongholdMapGpuMesh *mesh)
{
    if (renderer == NULL || image == NULL || mesh == NULL ||
        !renderer->ready || !image->loaded ||
        mesh->vertices == NULL || mesh->indices == NULL ||
        mesh->vertex_count != STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT ||
        mesh->index_count != STRONGHOLD_MAP_PREVIEW_INDEX_COUNT)
        return false;

    const float full_uv_rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    xsdk_gpu_set_shaders(&renderer->vertex, &renderer->pixel);
    xsdk_built_shader_set_literals(&tgx_vert);
    xsdk_built_shader_set_literals(&tgx_frag);
    xsdk_gpu_set_vertex_constants(
        TGX_VERT_PUSH, full_uv_rect, TGX_VERT_PUSH_REGISTERS);
    xsdk_gpu_set_texture(
        TGX_FRAG_SAMPLER_0_0, &image->texture, &image->sampler);
    xsdk_gpu_set_vertices(
        0u, mesh->vertex_address, mesh->vertex_count * 16u);
    return stronghold_xenos_draw_indexed(
        mesh->index_address, mesh->index_count, true);
}

#if !defined(STRONGHOLD_K2_DEMO_ONLY)
static bool init_map_preview_mesh(
    StrongholdMapGpuMesh *gpu,
    const StrongholdImage *image,
    uint32_t screen_width,
    uint32_t screen_height)
{
    if (gpu == NULL || image == NULL || !image->loaded ||
        image->width != STRONGHOLD_MAP_PREVIEW_SIDE ||
        image->height != STRONGHOLD_MAP_PREVIEW_SIDE)
        return false;

    StrongholdMapMeshVertex *vertices = (StrongholdMapMeshVertex *)malloc(
        (size_t)STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT * sizeof(*vertices));
    uint32_t *indices = (uint32_t *)malloc(
        (size_t)STRONGHOLD_MAP_PREVIEW_INDEX_COUNT * sizeof(*indices));
    if (vertices == NULL || indices == NULL) {
        free(indices);
        free(vertices);
        return false;
    }

    StrongholdMapPreviewMeshResult result = {0};
    bool ready = stronghold_map_preview_mesh_build(
        image->width, image->height, screen_width, screen_height,
        vertices, STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT,
        indices, STRONGHOLD_MAP_PREVIEW_INDEX_COUNT, &result);
    if (ready)
        ready = stronghold_map_gpu_create(
            gpu, result.vertex_count, result.index_count);
    if (ready)
        ready = stronghold_map_gpu_upload(
            gpu, vertices, result.vertex_count, indices, result.index_count,
            screen_width, screen_height);

    free(indices);
    free(vertices);
    if (!ready) {
        stronghold_map_gpu_destroy(gpu);
        return false;
    }

    xsdk_log_write(
        "MAP_MESH_READY tiles=%u vertices=%u indices=%u draws=4 "
        "half_tile_milli=%u,%u",
        (unsigned)result.tile_count,
        (unsigned)result.vertex_count,
        (unsigned)result.index_count,
        (unsigned)(result.half_tile_width * 1000.0f + 0.5f),
        (unsigned)(result.half_tile_height * 1000.0f + 0.5f));
    return true;
}
#endif

static const char *rts_mode_label(StrongholdRtsMode mode)
{
    switch (mode) {
    case STRONGHOLD_RTS_BUILD: return "СТРОЙКА";
    case STRONGHOLD_RTS_COMMAND: return "ОТРЯДЫ";
    case STRONGHOLD_RTS_IDLE:
    default: return "ОЖИДАНИЕ";
    }
}

static const char *rts_category_label(StrongholdRtsBuildCategory category)
{
    switch (category) {
    case STRONGHOLD_RTS_DEFENCE: return "ЗАЩИТА";
    case STRONGHOLD_RTS_FOOD: return "ЕДА";
    case STRONGHOLD_RTS_TROOPS: return "ВОЙСКА";
    case STRONGHOLD_RTS_SUPPORT: return "ПОДДЕРЖКА";
    default: return "—";
    }
}

static void build_rts_status_line(
    const StrongholdRtsInputState *state,
    char *buffer,
    size_t capacity)
{
    if (buffer == NULL || capacity == 0u)
        return;
    buffer[0] = '\0';
    if (state == NULL)
        return;

    StrongholdRtsWorldPoint focus;
    if (stronghold_rts_world_from_focus(state, &focus)) {
        (void)snprintf(buffer, capacity,
            "RTS: %s | %s | ГРУППА %u | СЕТКА %d,%d",
            rts_mode_label(state->mode),
            rts_category_label(state->category),
            (unsigned)state->selected_group + 1u,
            (int)focus.grid_x, (int)focus.grid_y);
    } else {
        (void)snprintf(buffer, capacity,
            "RTS: %s | %s | ГРУППА %u | ФОКУС НЕТ",
            rts_mode_label(state->mode),
            rts_category_label(state->category),
            (unsigned)state->selected_group + 1u);
    }
}

static void draw_frame(
    const TgxRenderer *renderer,
    const StrongholdImage *image,
    const StrongholdMapGpuMesh *map_mesh,
    bool draw_map_mesh,
    uint32_t address,
    uint32_t width,
    uint32_t height,
    const char *overlay,
    const char *rts_status,
    const float uv_rect[4],
    uint32_t clear_argb)
{
    xsdk_gpu_set_target(width, height);

    const bool map_drawn = draw_map_mesh &&
        draw_map_preview_mesh(renderer, image, map_mesh);
#if defined(STRONGHOLD_XENIA_PROFILE)
    static bool xenia_map_draw_logged;
    if (map_drawn && !xenia_map_draw_logged) {
        xsdk_log_write("XENIA_PROFILE_STAGE=MAP_MESH_DRAW_COMPLETE");
        xenia_map_draw_logged = true;
    }
#endif
    if (!map_drawn && image->loaded && renderer->ready) {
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
    if (rts_status != NULL && rts_status[0] != '\0') {
        const int32_t status_y =
            height > 40u ? (int32_t)(height - 40u) : 0;
        xsdk_text_draw(24, status_y, 1, TEXT_ARGB, rts_status);
    }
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
        if (!stronghold_texture_budget_release(
                &runtime_texture_budget, image->budget_bytes)) {
            xsdk_log_write(
                "texture budget accounting error: release=%u used=%u",
                (unsigned)image->budget_bytes,
                (unsigned)runtime_texture_budget.used_bytes);
        }
        image->budget_bytes = 0u;
        image->loaded = false;
    }
}


static HANDLE runtime_fault_log_handle;

static void runtime_log_line(const char *level, const char *operation, uint32_t status)
{
    char record[192];
    const char *safe_level = level != NULL ? level : "EVENT";
    const char *safe_operation = operation != NULL ? operation : "(null)";
    const int length = snprintf(record, sizeof(record),
        "STRONGHOLD %s operation=%s status=0x%08X\r\n",
        safe_level, safe_operation, (unsigned)status);
    if (length < 0 || (size_t)length >= sizeof(record)) {
        xsdk_log_write("runtime log: record formatting failed");
        return;
    }

    xsdk_log_write("%.*s", length - 2, record);
    if (runtime_fault_log_handle == 0u)
        return;

    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS write_status = NtWriteFile(
        runtime_fault_log_handle, 0u, NULL, NULL, &io_status,
        record, (uint32_t)length, NULL);
    if (!NT_SUCCESS(write_status) || io_status.information != (uint32_t)length) {
        xsdk_log_write(
            "runtime log: NtWriteFile failed status=0x%08X written=%u expected=%u",
            (unsigned)write_status,
            (unsigned)io_status.information,
            (unsigned)length);
    }
}

static bool runtime_fault_log_open(void)
{
    static const char path[] = "device:\\storage\\StrongholdXbox360.log";
    static const uint64_t allocation_size = 64u * 1024u;
    const size_t path_bytes = sizeof(path) - 1u;
    if (path_bytes > UINT16_MAX - 1u)
        return false;

    const ANSI_STRING name = {
        .length = (uint16_t)path_bytes,
        .maximum_length = (uint16_t)(path_bytes + 1u),
        .pointer = path
    };
    const OBJECT_ATTRIBUTES attributes = {
        .root_directory = OB_DOS_DEVICES,
        .name = &name,
        .attributes = 0u
    };
    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS status = NtCreateFile(
        &runtime_fault_log_handle,
        GENERIC_WRITE | SYNCHRONIZE,
        &attributes, &io_status, &allocation_size,
        FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OVERWRITE_IF,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    if (!NT_SUCCESS(status)) {
        runtime_fault_log_handle = 0u;
        xsdk_log_write("runtime log: NtCreateFile failed: 0x%08X", (unsigned)status);
        return false;
    }
    runtime_log_line("INFO", "TITLE_START", STATUS_SUCCESS);
    return true;
}

static bool runtime_fault_log_close(void)
{
    if (runtime_fault_log_handle == 0u)
        return true;
    const HANDLE handle = runtime_fault_log_handle;
    runtime_fault_log_handle = 0u;
    const NTSTATUS status = NtClose(handle);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("runtime log: NtClose failed: 0x%08X", (unsigned)status);
        return false;
    }
    return true;
}

static bool runtime_fault_log_write_record(const char *record, uint32_t length)
{
    if (runtime_fault_log_handle == 0u || record == NULL || length == 0u)
        return false;
    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS status = NtWriteFile(
        runtime_fault_log_handle, 0u, NULL, NULL, &io_status,
        record, length, NULL);
    return NT_SUCCESS(status) && io_status.information == length;
}

/* Exception path bypasses the normal logger and its critical section. */
static void runtime_crash_log_line(const char *operation, uint32_t value)
{
    char record[192];
    const int length = snprintf(
        record, sizeof(record),
        "STRONGHOLD CRASH operation=%s status=0x%08X\r\n",
        operation != NULL ? operation : "(null)", (unsigned)value);
    if (length <= 0 || (size_t)length >= sizeof(record))
        return;
    (void)runtime_fault_log_write_record(record, (uint32_t)length);
}

static int32_t runtime_unhandled_exception_filter(
    StrongholdExceptionPointers *exception_info)
{
    if (exception_info == NULL ||
        exception_info->exception_record == 0u ||
        exception_info->context_record == 0u) {
        runtime_crash_log_line("EXCEPTION_CONTEXT_INVALID", STATUS_UNSUCCESSFUL);
        return STRONGHOLD_EXCEPTION_CONTINUE_SEARCH;
    }

    const StrongholdExceptionRecord *record =
        (const StrongholdExceptionRecord *)(uintptr_t)exception_info->exception_record;
    const StrongholdPpcContextPrefix *context =
        (const StrongholdPpcContextPrefix *)(uintptr_t)exception_info->context_record;

    runtime_crash_log_line("UNHANDLED_EXCEPTION", record->exception_code);
    runtime_crash_log_line("EXCEPTION_ADDRESS", record->exception_address);
    runtime_crash_log_line("IAR", context->iar);
    runtime_crash_log_line("LR", context->lr);
    runtime_crash_log_line("SP", (uint32_t)context->gpr[1]);
    runtime_crash_log_line("GPR3", (uint32_t)context->gpr[3]);
    runtime_crash_log_line("GPR4", (uint32_t)context->gpr[4]);
    runtime_crash_log_line("GPR5", (uint32_t)context->gpr[5]);
    runtime_crash_log_line("GPR31", (uint32_t)context->gpr[31]);

    uint32_t parameter_count = record->number_parameters;
    if (parameter_count > 4u)
        parameter_count = 4u;
    for (uint32_t i = 0u; i < parameter_count; ++i) {
        char operation[32];
        const int length = snprintf(
            operation, sizeof(operation), "EXCEPTION_INFO_%u", (unsigned)i);
        if (length > 0 && (size_t)length < sizeof(operation))
            runtime_crash_log_line(operation, record->exception_information[i]);
    }

    if (runtime_fault_log_handle != 0u) {
        IO_STATUS_BLOCK io_status = { 0 };
        const NTSTATUS flush_status =
            NtFlushBuffersFile(runtime_fault_log_handle, &io_status);
        if (!NT_SUCCESS(flush_status))
            runtime_crash_log_line("CRASH_LOG_FLUSH_FAILED", (uint32_t)flush_status);
    }
    return STRONGHOLD_EXCEPTION_CONTINUE_SEARCH;
}

/* Title-owned memory telemetry: startup baseline plus periodic Xenia/soak samples. */
static bool runtime_memory_profile_sample(const char *phase)
{
    MM_QUERY_STATISTICS_RESULT memory = { .size = sizeof(memory) };
    const NTSTATUS status = MmQueryStatistics(&memory);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("PERF_MEMORY_QUERY_FAIL phase=%s status=0x%08X",
                       phase != NULL ? phase : "unknown", (unsigned)status);
        return false;
    }

    xsdk_log_write(
        "PERF_MEMORY_SAMPLE phase=%s title_physical_bytes=%llu title_heap_bytes=%llu "
        "xenos_texture_bytes=%u xenos_texture_peak_bytes=%u texture_budget_bytes=%u",
        phase != NULL ? phase : "unknown",
        (unsigned long long)memory.title.physical_pages * 4096u,
        (unsigned long long)memory.title.heap_pages * 4096u,
        (unsigned)runtime_texture_budget.used_bytes,
        (unsigned)runtime_texture_budget.peak_bytes,
        (unsigned)STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    return true;
}

int main(void)
{
    /*
     * Install the process-wide exception filter independently of storage.
     * device:/storage is only a best-effort crash-log sink, never a condition
     * for registering the handler or starting the title.
     */
    (void)SetUnhandledExceptionFilter(runtime_unhandled_exception_filter);
    const bool fault_log_ready = runtime_fault_log_open();
    if (fault_log_ready) {
        runtime_log_line("INFO", "CRASH_HANDLER_REGISTERED_XAM_7D4", STATUS_SUCCESS);
    } else {
        xsdk_log_write("crash handler registered; persistent crash log unavailable");
    }
    xsdk_log_write("Stronghold Xbox 360 port: native XEX2 / Xenos renderer / XAM input.");

#if defined(STRONGHOLD_XENIA_PROFILE)
    NTSTATUS status = STATUS_SUCCESS;
    xsdk_log_write("XENIA_PROFILE_MODE=OFFSCREEN_XENOS width=1280 height=720 display=none");
#else
    NTSTATUS status = xsdk_splash_show(SPLASH_MS);
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: splash returned 0x%08X", (unsigned)status);
#endif

    status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
        runtime_log_line("FATAL", "xsdk_gpu_open", (uint32_t)status);
        (void)runtime_fault_log_close();
        return 1;
    }

    uint64_t startup_start_us = 0u;
    if (!stronghold_monotonic_time_us(&startup_start_us)) {
        xsdk_log_write("FATAL: CLOCK_MONOTONIC unavailable");
        (void)xsdk_gpu_close();
        (void)runtime_fault_log_close();
        return 1;
    }
    xsdk_log_write("PERF_CLOCK source=CLOCK_MONOTONIC");

    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_text_open failed: 0x%08X", (unsigned)status);
        runtime_log_line("FATAL", "xsdk_text_open", (uint32_t)status);
        (void)xsdk_gpu_close();
        (void)runtime_fault_log_close();
        return 1;
    }

    const StrongholdAssetProbe assets = stronghold_asset_probe();
    StrongholdRuntimeLocalization localization_runtime = {0};
    const bool localization_ready =
        stronghold_runtime_localization_open(&localization_runtime);
    StrongholdLocalizationCursor localization_cursor = {0};
    StrongholdMlbCursor mlb_cursor = {0};
    bool browsing_mlb = false;
    StrongholdMainMenuItem main_menu_focus = STRONGHOLD_MAIN_MENU_EXIT;
    if (localization_ready) {
        (void)localization_cursor_select_section(
            &localization_runtime, &localization_cursor,
            STRONGHOLD_TEX_MAIN_MENU, 1);
        (void)mlb_cursor_select(&localization_runtime, &mlb_cursor, 0u, 1);
        xsdk_log_write(
            "RUSSIAN_LOCALIZATION_READY tex_encoding=%s tex_ru=%u/%u "
            "tex_sections_ru=%u/%u mlb_ru=%u/%u",
            localization_runtime.localization.tex.encoding ==
                STRONGHOLD_TEX_ENCODING_CP1251_WIDENED
                ? "CP1251_WIDENED" : "UTF16LE",
            (unsigned)localization_runtime.audit.tex_cyrillic_records,
            (unsigned)localization_runtime.audit.tex_nonempty_records,
            (unsigned)localization_runtime.audit.tex_sections_with_cyrillic,
            (unsigned)STRONGHOLD_TEX_FILE_SECTION_COUNT,
            (unsigned)localization_runtime.audit.mlb_cyrillic_records,
            (unsigned)localization_runtime.audit.mlb_nonempty_records);
    } else {
        xsdk_log_write(
            "RUSSIAN_LOCALIZATION_UNAVAILABLE: sh.tex/stronghold.mlb missing or invalid");
    }
    StrongholdImage image = { 0 };
    size_t startup_art_index = 0u;
    StrongholdImage map_preview_image = { 0 };
    StrongholdImage baked_atlas_image = { 0 };
    StrongholdMapGpuMesh map_preview_gpu = { 0 };
    bool map_preview_gpu_ready = false;
    TgxRenderer renderer = { 0 };

#if defined(STRONGHOLD_K2_DEMO_ONLY)
    // Keep references to fallback loaders so their shared decoder code remains
    // warning-clean; K2 deliberately boots directly into the GM1 tile view.
    if (false) {
        load_startup_image(&image, &startup_art_index);
        (void)load_first_map_preview(&map_preview_image);
    }
    (void)load_baked_tile_atlas(&baked_atlas_image);
    xsdk_log_write(
        "K2: standalone pre-baked GM1 atlas viewer; source=%s; no runtime GM1/TGX decoder",
        baked_atlas_image.loaded ? baked_atlas_image.path : "(SHBE atlas not found)");
#elif defined(STRONGHOLD_K3_MAP_ONLY)
    // K3 is limited to the independently decoded MAP preview. Gameplay layers
    // remain uninterpreted until G2 establishes their Stronghold semantics.
    if (false) {
        load_startup_image(&image, &startup_art_index);
        (void)load_baked_tile_atlas(&baked_atlas_image);
    }
    (void)load_first_map_preview_profiled(&map_preview_image);
    xsdk_log_write("K3: preview-only; source=%s; no gameplay layer semantics",
                   map_preview_image.loaded ? map_preview_image.path : "(no MAP preview)");
#elif defined(STRONGHOLD_XENIA_PROFILE)
    /*
     * Prefer an actual Stronghold MAP preview whenever the original data tree
     * is mounted. The generated checkerboard is a telemetry-only fallback and
     * is never reported as gameplay/map acceptance.
     */
    if (false) {
        load_startup_image(&image, &startup_art_index);
        (void)load_baked_tile_atlas(&baked_atlas_image);
    }
    bool original_map_ready =
        load_first_map_preview_profiled(&map_preview_image);
    if (!original_map_ready) {
        /*
         * Xenia's directory-query implementation may not enumerate GAME: maps
         * consistently. Keep retail enumeration unchanged, but make the
         * diagnostic profile try the pinned first campaign map by exact path.
         */
        xsdk_log_write(
            "XENIA_PROFILE_MAP_ENUMERATION=FAILED; trying mission0 direct path");
        original_map_ready = load_map_preview(
            "game:/data/maps/mission0.map", &map_preview_image);
        xsdk_log_write("XENIA_PROFILE_MAP_DIRECT_PATH status=%s",
                       original_map_ready ? "READY" : "FAILED");
    }
    if (original_map_ready) {
        xsdk_log_write("XENIA_PROFILE_FIXTURE=ORIGINAL_MAP_PREVIEW status=READY");
    } else {
        const bool fixture_ready = load_xenia_profile_fixture(&image);
        xsdk_log_write(
            "XENIA_PROFILE_FIXTURE=GENERATED_DIAGNOSTIC_ONLY status=%s",
            fixture_ready ? "READY" : "FAILED");
    }
#else
    load_startup_image(&image, &startup_art_index);
    (void)load_first_map_preview_profiled(&map_preview_image);
    (void)load_baked_tile_atlas(&baked_atlas_image);
#endif
    uint32_t baked_atlas_page_count = 1u;
    if (baked_atlas_image.loaded) {
        if (!stronghold_baked_atlas_count_pages(
                baked_atlas_path_exists, NULL, &baked_atlas_page_count)) {
            baked_atlas_page_count = 1u;
            xsdk_log_write("GM1 atlas: page sequence invalid or exceeds %u pages",
                           (unsigned)STRONGHOLD_BAKED_ATLAS_MAX_PAGES);
        } else {
            xsdk_log_write("GM1 atlas: discovered %u contiguous SHBE pages",
                           (unsigned)baked_atlas_page_count);
        }
    }
    uint32_t baked_atlas_page_index = 0u;

    if ((image.loaded || map_preview_image.loaded || baked_atlas_image.loaded) &&
        !init_tgx_renderer(&renderer)) {
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&baked_atlas_image);
    }
#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write(
        "XENIA_PROFILE_RENDERER=%s",
        renderer.ready && (image.loaded || map_preview_image.loaded)
            ? "TEXTURED_QUAD_READY" : "TEXTURED_QUAD_UNAVAILABLE");
#endif

    uint32_t width = 0;
    uint32_t height = 0;
#if defined(STRONGHOLD_XENIA_PROFILE)
    width = 1280u;
    height = 720u;
    status = stronghold_xenia_present_open(&xenia_present_state, width, height)
        ? STATUS_SUCCESS : STATUS_NO_MEMORY;
#else
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
#endif
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_present_open failed: 0x%08X", (unsigned)status);
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&baked_atlas_image);
        xsdk_text_close();
        (void)xsdk_gpu_close();
        runtime_log_line("FATAL", "xsdk_present_open", (uint32_t)status);
        (void)runtime_fault_log_close();
        return 1;
    }

#if !defined(STRONGHOLD_K2_DEMO_ONLY)
    if (map_preview_image.loaded) {
        const uint64_t map_mesh_start_us = runtime_time_us();
        map_preview_gpu_ready = init_map_preview_mesh(
            &map_preview_gpu, &map_preview_image, width, height);
        xsdk_log_write(
            "PERF_MAP_MESH_BUILD elapsed_us=%llu ready=%u",
            (unsigned long long)(runtime_time_us() - map_mesh_start_us),
            (unsigned)map_preview_gpu_ready);
        if (!map_preview_gpu_ready)
            xsdk_log_write("MAP_MESH_FALLBACK: rendering square preview texture");
    }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write(
        "DISPLAY_PROFILE render=%ux%u output=none mode=OFFSCREEN_XENOS",
        (unsigned)width, (unsigned)height);
#else
    VIDEO_MODE output_mode = { 0 };
    VdQueryVideoMode(&output_mode);
    const bool output_1080p =
        output_mode.display_width >= 1920u &&
        output_mode.display_height >= 1080u &&
        output_mode.is_interlaced == 0u;
    const char *const output_label = output_1080p ? "1080P_PROGRESSIVE" :
        (output_mode.display_height >= 1080u ? "1080I_OR_INTERLACED" :
         (output_mode.display_height >= 720u ? "720P_OR_HD" : "SD_OR_KERNEL"));
    xsdk_log_write(
        "DISPLAY_PROFILE render=%ux%u output=%ux%u mode=%s widescreen=%u "
        "path=XSDK_720P_XENOS_SCALER",
        (unsigned)width, (unsigned)height,
        (unsigned)output_mode.display_width, (unsigned)output_mode.display_height,
        output_label, (unsigned)output_mode.is_widescreen);
#endif
    xsdk_log_write("PERF_STARTUP elapsed_us=%llu",
                   (unsigned long long)(runtime_time_us() - startup_start_us));

#if defined(STRONGHOLD_K2_DEMO_ONLY)
    bool show_map_preview = false;
    bool show_baked_atlas = baked_atlas_image.loaded;
#elif defined(STRONGHOLD_K3_MAP_ONLY)
    bool show_map_preview = map_preview_image.loaded;
    bool show_baked_atlas = false;
#else
    bool show_map_preview = !image.loaded && map_preview_image.loaded;
    bool show_baked_atlas =
        !image.loaded && !map_preview_image.loaded && baked_atlas_image.loaded;
#endif
    StrongholdCamera camera_state = { 0 };
    stronghold_camera_zoom_reset(&camera_state);
    if (baked_atlas_image.loaded) {
        const int32_t max_camera_x =
            (int32_t)baked_atlas_image.width -
            (int32_t)camera_view_extent(width, baked_atlas_image.width, camera_state.zoom_q16);
        const int32_t max_camera_y =
            (int32_t)baked_atlas_image.height -
            (int32_t)camera_view_extent(height, baked_atlas_image.height, camera_state.zoom_q16);
        stronghold_camera_center(&camera_state, max_camera_x, max_camera_y);
    }

    const StrongholdImage *active_image = show_baked_atlas ? &baked_atlas_image :
        (show_map_preview ? &map_preview_image : &image);
    if (active_image->loaded && renderer.ready) {
        if (show_baked_atlas)
            write_quad_vertices_full(renderer.vertices);
        else
            write_quad_vertices(renderer.vertices, active_image->width, active_image->height, width, height);
    }

    char overlay[1536];
    build_overlay(overlay, sizeof(overlay), &assets, &localization_runtime, &localization_cursor, &mlb_cursor, browsing_mlb, main_menu_focus, active_image);
    if (show_baked_atlas)
        append_baked_atlas_page_label(
            overlay, sizeof(overlay), baked_atlas_page_index, baked_atlas_page_count);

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
        "K2: display=%ux%u; GM1 baked atlas=%s; Back=exit",
#elif defined(STRONGHOLD_K3_MAP_ONLY)
        "K3: display=%ux%u; MAP preview=%s; Back=exit",
#else
        "probe: display=%ux%u; active image=%s; Y=GM1-atlas X=map B=next-HD-art LB+B=previous; Back=exit",
#endif
        (unsigned)width,
        (unsigned)height,
        active_image->loaded ? active_image->path : "(not found)");

    StrongholdFrameProfile frame_profile;
    stronghold_frame_profile_init(&frame_profile, runtime_time_us());
    xsdk_log_write("XENIA_PROFILE_STAGE=FRAME_LOOP_READY");
    (void)runtime_memory_profile_sample("start");
    uint64_t last_memory_sample_us = runtime_time_us();
#if defined(STRONGHOLD_XENIA_PROFILE)
    uint64_t last_gpu_sample_us = last_memory_sample_us;
    uint64_t xenia_next_frame_deadline_us = last_memory_sample_us;
#endif
    bool input_seen = false;
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
    bool y_was_down = false;
    bool x_was_down = false;
    bool b_was_down = false;
#endif
    bool atlas_previous_was_down = false;
    bool atlas_next_was_down = false;
    bool localization_section_previous_was_down = false;
    bool localization_section_next_was_down = false;
    bool localization_record_previous_was_down = false;
    bool localization_record_next_was_down = false;
    bool localization_source_toggle_was_down = false;
    bool menu_focus_up_was_down = false;
    bool menu_focus_down_was_down = false;
    bool menu_confirm_was_down = false;
    bool a_was_down = false;
    /* Start XAM's Guide/dialog notifications before the first input frame. */
    bool system_ui_open = xsdk_system_ui_open();
    xsdk_log_write("XAM_SYSTEM_UI_LISTENER_READY open=%u", (unsigned)system_ui_open);
    bool running = true;
    bool runtime_fault = false;

    /*
     * XAM shadow feed: captures the final RTS mapping without stealing any
     * legacy diagnostic viewer buttons. Gameplay command dispatch is enabled
     * only when map semantics, blueprint catalog and live unit roster are bound.
     */
    StrongholdRtsInputState rts_input_state;
    stronghold_rts_input_init(
        &rts_input_state, 0, 0, 200 * 32 * 65536, 200 * 32 * 65536);
#if defined(STRONGHOLD_XENIA_PROFILE)
    bool xenia_first_begin_logged = false;
    bool xenia_first_draw_logged = false;
    bool xenia_first_end_logged = false;
#endif
    while (running) {
        uint32_t clear = CLEAR_ARGB;
        INPUT_STATE input = { 0 };

        /* Poll once, including while Guide/dialog owns the controller. */
        system_ui_open = xsdk_system_ui_open();
        const bool xam_input_available =
            XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
        const uint32_t rts_dt_us = 16667u;
        StrongholdRtsInputOutput rts_output = {0};
        if (xam_input_available) {
            StrongholdRtsPadSample rts_sample;
            stronghold_rts_xam_sample_build(
                &rts_sample,
                input.gamepad.buttons,
                input.gamepad.thumb_lx, input.gamepad.thumb_ly,
                input.gamepad.thumb_rx, input.gamepad.thumb_ry,
                input.gamepad.left_trigger, input.gamepad.right_trigger);
            stronghold_rts_input_update_context(
                &rts_input_state, &rts_sample, rts_dt_us,
                640 * 65536, 512 * 65536, !system_ui_open, &rts_output);
        } else {
            /* Require a released sample before accepting a new press. */
            rts_input_state.previous_buttons = 0xFFFFFFFFu;
        }

        /* Keep the diagnostic viewer's controls separate from system UI. */
        if (!system_ui_open && xam_input_available) {
            input_seen = true;
            if (rts_output.actions != 0u) {
                xsdk_log_write(
                    "RTS_XAM_SHADOW mode=%u category=%u group=%u actions=0x%08X "
                    "focus_grid=%d,%d order=%u dt_us=%u",
                    (unsigned)rts_input_state.mode,
                    (unsigned)rts_input_state.category,
                    (unsigned)rts_input_state.selected_group + 1u,
                    (unsigned)rts_output.actions,
                    (int)rts_output.focus_grid_x,
                    (int)rts_output.focus_grid_y,
                    (unsigned)rts_output.confirm_order_mode,
                    (unsigned)rts_dt_us);
            }
            if ((input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0)
                running = false;
            const bool localization_y_down =
                (input.gamepad.buttons & INPUT_GAMEPAD_Y) != 0;
            const bool right_shoulder_down =
                (input.gamepad.buttons & 0x0200u) != 0u;

#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY)
            const bool a_down = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
            const bool left_shoulder_down = false;
#else
            const bool y_down = (input.gamepad.buttons & INPUT_GAMEPAD_Y) != 0;
            const bool x_down = (input.gamepad.buttons & INPUT_GAMEPAD_X) != 0;
            const bool a_down = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
            const bool b_down = (input.gamepad.buttons & INPUT_GAMEPAD_B) != 0;
            const bool left_shoulder_down = (input.gamepad.buttons & 0x0100u) != 0u;
#endif
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY)
            const bool toggle_terrain = false;
            const bool toggle_map = false;
            const bool show_startup = false;
#else
            const bool toggle_terrain =
                y_down && !y_was_down && !right_shoulder_down &&
                baked_atlas_image.loaded;
            const bool toggle_map = x_down && !x_was_down && map_preview_image.loaded;
            const bool show_startup = b_down && !b_was_down && image.loaded;
#endif
            const bool recenter_camera =
                a_down && !a_was_down && !left_shoulder_down &&
                baked_atlas_image.loaded;
            const uint16_t atlas_buttons = input.gamepad.buttons;
            const uint16_t atlas_previous_mask = (uint16_t)(0x0100u | 0x0004u);
            const uint16_t atlas_next_mask = (uint16_t)(0x0100u | 0x0008u);
            const bool atlas_previous_down =
                (atlas_buttons & atlas_previous_mask) == atlas_previous_mask;
            const bool atlas_next_down =
                (atlas_buttons & atlas_next_mask) == atlas_next_mask;
            const bool atlas_previous_pressed =
                atlas_previous_down && !atlas_previous_was_down;
            const bool atlas_next_pressed =
                atlas_next_down && !atlas_next_was_down;
            const bool atlas_page_chord_down =
                show_baked_atlas && baked_atlas_page_count > 1u &&
                (atlas_previous_down || atlas_next_down);
            atlas_previous_was_down = atlas_previous_down;
            atlas_next_was_down = atlas_next_down;

            /*
             * RB + D-pad is reserved for the diagnostic Russian string browser.
             * LB + D-pad remains the GM1 atlas-page chord.
             */
            const bool localization_section_previous_down =
                (atlas_buttons & (uint16_t)(0x0200u | 0x0004u)) ==
                (uint16_t)(0x0200u | 0x0004u);
            const bool localization_section_next_down =
                (atlas_buttons & (uint16_t)(0x0200u | 0x0008u)) ==
                (uint16_t)(0x0200u | 0x0008u);
            const bool localization_record_previous_down =
                (atlas_buttons & (uint16_t)(0x0200u | 0x0001u)) ==
                (uint16_t)(0x0200u | 0x0001u);
            const bool localization_record_next_down =
                (atlas_buttons & (uint16_t)(0x0200u | 0x0002u)) ==
                (uint16_t)(0x0200u | 0x0002u);
            const bool localization_section_previous_pressed =
                localization_section_previous_down &&
                !localization_section_previous_was_down;
            const bool localization_section_next_pressed =
                localization_section_next_down &&
                !localization_section_next_was_down;
            const bool localization_record_previous_pressed =
                localization_record_previous_down &&
                !localization_record_previous_was_down;
            const bool localization_record_next_pressed =
                localization_record_next_down &&
                !localization_record_next_was_down;
            localization_section_previous_was_down =
                localization_section_previous_down;
            localization_section_next_was_down =
                localization_section_next_down;
            localization_record_previous_was_down =
                localization_record_previous_down;
            localization_record_next_was_down =
                localization_record_next_down;

            const bool localization_source_toggle_down =
                right_shoulder_down && localization_y_down;
            const bool localization_source_toggle_pressed =
                localization_source_toggle_down && !localization_source_toggle_was_down;
            localization_source_toggle_was_down = localization_source_toggle_down;

            /*
             * LB + D-pad Up/Down navigates the eight source-bound main-menu
             * labels. LB + A emits a selection request; actual screen handlers
             * are not fabricated before their implementation.
             */
            const bool menu_focus_up_down =
                left_shoulder_down && (atlas_buttons & 0x0001u) != 0u;
            const bool menu_focus_down_down =
                left_shoulder_down && (atlas_buttons & 0x0002u) != 0u;
            const bool menu_focus_up_pressed =
                menu_focus_up_down && !menu_focus_up_was_down;
            const bool menu_focus_down_pressed =
                menu_focus_down_down && !menu_focus_down_was_down;
            menu_focus_up_was_down = menu_focus_up_down;
            menu_focus_down_was_down = menu_focus_down_down;
            const bool menu_confirm_down = left_shoulder_down && a_down;
            const bool menu_confirm_pressed =
                menu_confirm_down && !menu_confirm_was_down;
            menu_confirm_was_down = menu_confirm_down;

            if (!show_baked_atlas && !browsing_mlb) {
                bool menu_focus_changed = false;
                if (menu_focus_up_pressed) {
                    main_menu_focus = stronghold_main_menu_focus_step(
                        main_menu_focus, -1);
                    menu_focus_changed = true;
                } else if (menu_focus_down_pressed) {
                    main_menu_focus = stronghold_main_menu_focus_step(
                        main_menu_focus, 1);
                    menu_focus_changed = true;
                }
                if (menu_confirm_pressed) {
                    xsdk_log_write("MAIN_MENU_ACTION_REQUESTED item=%u",
                                   (unsigned)main_menu_focus);
                }

                bool localization_changed = false;
                bool source_changed = false;
                if (localization_source_toggle_pressed && localization_ready) {
                    browsing_mlb = !browsing_mlb;
                    source_changed = true;
                    xsdk_log_write("HD_RUSSIAN_BROWSER_SOURCE=%s",
                                   browsing_mlb ? "MLB" : "SH_TEX");
                } else if (browsing_mlb) {
                    if (localization_section_previous_pressed) {
                        localization_changed = mlb_cursor_step(
                            &localization_runtime, &mlb_cursor, 16u, -1);
                    } else if (localization_section_next_pressed) {
                        localization_changed = mlb_cursor_step(
                            &localization_runtime, &mlb_cursor, 16u, 1);
                    } else if (localization_record_previous_pressed) {
                        localization_changed = mlb_cursor_step(
                            &localization_runtime, &mlb_cursor, 1u, -1);
                    } else if (localization_record_next_pressed) {
                        localization_changed = mlb_cursor_step(
                            &localization_runtime, &mlb_cursor, 1u, 1);
                    }
                } else if (localization_section_previous_pressed) {
                    localization_changed = localization_cursor_step_section(
                        &localization_runtime, &localization_cursor, -1);
                } else if (localization_section_next_pressed) {
                    localization_changed = localization_cursor_step_section(
                        &localization_runtime, &localization_cursor, 1);
                } else if (localization_record_previous_pressed) {
                    localization_changed = localization_cursor_step_record(
                        &localization_runtime, &localization_cursor, -1);
                } else if (localization_record_next_pressed) {
                    localization_changed = localization_cursor_step_record(
                        &localization_runtime, &localization_cursor, 1);
                }
                if (localization_changed || source_changed || menu_focus_changed) {
                    build_overlay(
                        overlay, sizeof(overlay), &assets,
                        &localization_runtime, &localization_cursor,
                        &mlb_cursor, browsing_mlb, main_menu_focus, active_image);
                    if (browsing_mlb && mlb_cursor.valid) {
                        xsdk_log_write("HD_RUSSIAN_MLB_CURSOR record=%u",
                                       (unsigned)mlb_cursor.record);
                    } else if (localization_cursor.valid) {
                        xsdk_log_write(
                            "HD_RUSSIAN_TEX_CURSOR section=%u record=%u",
                            (unsigned)localization_cursor.section,
                            (unsigned)localization_cursor.record);
                    }
                }
            }

            if (toggle_terrain || toggle_map || show_startup) {
                const NTSTATUS fence_status = xsdk_gpu_wait(
                    xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
                if (NT_SUCCESS(fence_status)) {
                    if (show_startup) {
                        StrongholdImage replacement = { 0 };
                        size_t replacement_index = startup_art_index;
                        if (load_adjacent_startup_image(
                                startup_art_index, !left_shoulder_down,
                                &replacement, &replacement_index)) {
                            release_image(&image);
                            image = replacement;
                            startup_art_index = replacement_index;
                            xsdk_log_write(
                                "HD_VISUAL_SELECTED index=%u path=%s",
                                (unsigned)startup_art_index, image.path);
                        } else {
                            release_image(&replacement);
                            xsdk_log_write(
                                "HD_VISUAL_CYCLE_NO_ALTERNATE current=%s",
                                image.loaded ? image.path : "(none)");
                        }
                        show_baked_atlas = false;
                        show_map_preview = false;
                    } else if (toggle_terrain) {
                        show_baked_atlas = !show_baked_atlas;
                        if (show_baked_atlas)
                            show_map_preview = false;
                        else if (!image.loaded && map_preview_image.loaded)
                            show_map_preview = true;
                    } else if (toggle_map) {
                        show_map_preview = !show_map_preview;
                        if (show_map_preview)
                            show_baked_atlas = false;
                        else if (!image.loaded && baked_atlas_image.loaded)
                            show_baked_atlas = true;
                    } else {
                        show_baked_atlas = false;
                        show_map_preview = false;
                    }

                    active_image = show_baked_atlas ? &baked_atlas_image :
                        (show_map_preview ? &map_preview_image : &image);
                    if (active_image->loaded && renderer.ready) {
                        if (show_baked_atlas)
                            write_quad_vertices_full(renderer.vertices);
                        else
                            write_quad_vertices(
                                renderer.vertices,
                                active_image->width,
                                active_image->height,
                                width,
                                height);
                    }
                    build_overlay(overlay, sizeof(overlay), &assets, &localization_runtime, &localization_cursor, &mlb_cursor, browsing_mlb, main_menu_focus, active_image);
                    if (show_baked_atlas)
                        append_baked_atlas_page_label(
                            overlay, sizeof(overlay), baked_atlas_page_index, baked_atlas_page_count);
                    xsdk_log_write(
                        "asset view: %s",
                        show_baked_atlas ? "GM1 ATLAS" :
                        (show_map_preview ? "MAP PREVIEW" : "STARTUP ART"));
                } else {
                    xsdk_log_write(
                        "asset view: GPU fence wait failed: 0x%08X",
                        (unsigned)fence_status);
                }
            }
            if (show_baked_atlas && baked_atlas_page_count > 1u &&
                (atlas_previous_pressed || atlas_next_pressed)) {
                const NTSTATUS page_fence = xsdk_gpu_wait(
                    xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
                if (!NT_SUCCESS(page_fence)) {
                    xsdk_log_write("GM1 atlas: page switch fence failed: 0x%08X",
                                   (unsigned)page_fence);
                } else {
                    const uint32_t next_page = atlas_next_pressed
                        ? (baked_atlas_page_index + 1u) % baked_atlas_page_count
                        : (baked_atlas_page_index + baked_atlas_page_count - 1u) %
                          baked_atlas_page_count;
                    StrongholdImage replacement = { 0 };
                    if (load_baked_tile_atlas_page(next_page, &replacement)) {
                        release_image(&baked_atlas_image);
                        baked_atlas_image = replacement;
                        baked_atlas_page_index = next_page;
                        active_image = &baked_atlas_image;

                        const uint32_t view_width = camera_view_extent(
                            width, baked_atlas_image.width, camera_state.zoom_q16);
                        const uint32_t view_height = camera_view_extent(
                            height, baked_atlas_image.height, camera_state.zoom_q16);
                        const int32_t max_x =
                            (int32_t)(baked_atlas_image.width - view_width);
                        const int32_t max_y =
                            (int32_t)(baked_atlas_image.height - view_height);
                        stronghold_camera_center(&camera_state, max_x, max_y);
                        if (renderer.ready)
                            write_quad_vertices_full(renderer.vertices);

                        build_overlay(overlay, sizeof(overlay), &assets, &localization_runtime, &localization_cursor, &mlb_cursor, browsing_mlb, main_menu_focus, active_image);
                        append_baked_atlas_page_label(
                            overlay, sizeof(overlay),
                            baked_atlas_page_index, baked_atlas_page_count);
                        xsdk_log_write("GM1 atlas: page %u/%u loaded from %s",
                                       (unsigned)(baked_atlas_page_index + 1u),
                                       (unsigned)baked_atlas_page_count,
                                       baked_atlas_image.path);
                    } else {
                        release_image(&replacement);
                        xsdk_log_write("GM1 atlas: failed to load SHBE page %u",
                                       (unsigned)next_page);
                    }
                }
            }

#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
            y_was_down = y_down;
            x_was_down = x_down;
            b_was_down = b_down;
#endif
            a_was_down = a_down;

            if (show_baked_atlas) {
                const uint16_t buttons = atlas_buttons;
                const int32_t zoom_axis = (buttons & 0x0100u) != 0u
                    ? -shape_stick_axis(input.gamepad.thumb_ry) : 0;
                stronghold_camera_zoom_step(&camera_state, zoom_axis, 512);

                const uint32_t view_width = camera_view_extent(
                    width, baked_atlas_image.width, camera_state.zoom_q16);
                const uint32_t view_height = camera_view_extent(
                    height, baked_atlas_image.height, camera_state.zoom_q16);
                const int32_t max_x = (int32_t)(baked_atlas_image.width - view_width);
                const int32_t max_y = (int32_t)(baked_atlas_image.height - view_height);
                if (recenter_camera)
                    stronghold_camera_center(&camera_state, max_x, max_y);

                // LT continuously accelerates camera pan from 4 to 30 pixels/frame.
                const int32_t speed = 4 +
                    ((int32_t)input.gamepad.left_trigger * 26) / 255;
                const int32_t stick_x = shape_stick_axis(input.gamepad.thumb_lx);
                const int32_t stick_y = shape_stick_axis(input.gamepad.thumb_ly);
                // XInput D-pad masks: up=1, down=2, left=4, right=8.
                const int32_t dpad_x = atlas_page_chord_down ? 0 :
                    (((buttons & 0x0008u) ? 1 : 0) - ((buttons & 0x0004u) ? 1 : 0));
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
#if defined(STRONGHOLD_XENIA_PROFILE)
        status = stronghold_xenia_present_begin(
            &xenia_present_state, &address, BEGIN_TIMEOUT_MS)
            ? STATUS_SUCCESS : STATUS_IO_TIMEOUT;
#else
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
#endif
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("probe: xsdk_present_begin failed: 0x%08X", (unsigned)status);
            runtime_log_line("FATAL", "xsdk_present_begin", (uint32_t)status);
            runtime_fault = true;
            break;
        }
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (!xenia_first_begin_logged) {
            xsdk_log_write("XENIA_PROFILE_STAGE=FIRST_BEGIN_OK");
            xenia_first_begin_logged = true;
        }
#endif

        float uv_rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        if (show_baked_atlas && baked_atlas_image.loaded) {
            const uint32_t view_width = camera_view_extent(
                width, baked_atlas_image.width, camera_state.zoom_q16);
            const uint32_t view_height = camera_view_extent(
                height, baked_atlas_image.height, camera_state.zoom_q16);
            uint32_t source_x = (uint32_t)camera_state.x;
            uint32_t source_y = (uint32_t)camera_state.y;
            const uint32_t max_x = baked_atlas_image.width - view_width;
            const uint32_t max_y = baked_atlas_image.height - view_height;
            if (source_x > max_x) source_x = max_x;
            if (source_y > max_y) source_y = max_y;
            uv_rect[0] = (float)source_x / (float)baked_atlas_image.width;
            uv_rect[1] = (float)source_y / (float)baked_atlas_image.height;
            uv_rect[2] = (float)(source_x + view_width) / (float)baked_atlas_image.width;
            uv_rect[3] = (float)(source_y + view_height) / (float)baked_atlas_image.height;
        }
        char rts_status[160];
        build_rts_status_line(&rts_input_state, rts_status, sizeof(rts_status));
        draw_frame(&renderer, active_image, &map_preview_gpu,
                   show_map_preview && map_preview_gpu_ready,
                   address, width, height, overlay, rts_status, uv_rect, clear);
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (!xenia_first_draw_logged) {
            xsdk_log_write("XENIA_PROFILE_STAGE=FIRST_DRAW_COMPLETE");
            xenia_first_draw_logged = true;
        }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (!stronghold_xenia_present_end(&xenia_present_state)) {
            xsdk_log_write("probe: Xenia offscreen present end failed");
            runtime_log_line("FATAL", "xenia_present_end", STATUS_UNSUCCESSFUL);
            runtime_fault = true;
            break;
        }
        if (!xenia_first_end_logged) {
            xsdk_log_write("XENIA_PROFILE_STAGE=FIRST_END_OK");
            xenia_first_end_logged = true;
        }
#else
        xsdk_present_end();
#endif

        uint64_t frame_now_us = runtime_time_us();
#if defined(STRONGHOLD_XENIA_PROFILE)
        /*
         * The offscreen Xenia probe has no VdSwap/vblank to pace frames. Keep
         * command production at 60 Hz; an unbounded diagnostic loop exhausts
         * XSDK's finite GPU stream and reaches its block-reuse fence.
         */
        xenia_next_frame_deadline_us += XENIA_PROFILE_FRAME_INTERVAL_US;
        while (frame_now_us < xenia_next_frame_deadline_us) {
            (void)xsdk_thread_sleep(1u);
            frame_now_us = runtime_time_us();
        }
        if (frame_now_us > xenia_next_frame_deadline_us +
                XENIA_PROFILE_FRAME_INTERVAL_US)
            xenia_next_frame_deadline_us = frame_now_us;

        if (frame_now_us >= last_gpu_sample_us &&
            frame_now_us - last_gpu_sample_us >= XENIA_PROFILE_GPU_SAMPLE_INTERVAL_US) {
            XsdkGpuStats gpu_stats = { 0 };
            xsdk_gpu_stats(&gpu_stats);
            xsdk_log_write(
                "XENIA_GPU_RING_SAMPLE dwords=%llu kicks=%u waits=%u waited_us=%llu",
                (unsigned long long)gpu_stats.dwords,
                (unsigned)gpu_stats.kicks,
                (unsigned)gpu_stats.waits,
                (unsigned long long)gpu_stats.waited_us);
            last_gpu_sample_us = frame_now_us;
        }
#endif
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

        /* 15-second cadence gives the 45-second Xenia canary multiple RSS observations. */
        if (frame_now_us >= last_memory_sample_us &&
            frame_now_us - last_memory_sample_us >= 15000000u) {
            (void)runtime_memory_profile_sample("periodic");
            last_memory_sample_us = frame_now_us;
        }
    }

#if defined(STRONGHOLD_XENIA_PROFILE)
    if (!stronghold_xenia_present_close(&xenia_present_state)) {
        xsdk_log_write("probe: Xenia offscreen present close/fence failed");
        runtime_log_line("FATAL", "xenia_present_close", STATUS_UNSUCCESSFUL);
        runtime_fault = true;
    }
#else
    xsdk_present_close();
#endif
    NTSTATUS fence_status = STATUS_SUCCESS;
    NTSTATUS gpu_close_status = STATUS_SUCCESS;
#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write("Xenia profile: skipping unsupported fence wait and GPU teardown; allocations live until process exit");
#else
    fence_status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
    if (!NT_SUCCESS(fence_status)) {
        xsdk_log_write("probe: final GPU fence wait failed: 0x%08X", (unsigned)fence_status);
        runtime_log_line("FATAL", "xsdk_gpu_wait_final", (uint32_t)fence_status);
        runtime_fault = true;
    }

    stronghold_map_gpu_destroy(&map_preview_gpu);
    release_renderer(&renderer);
    release_image(&image);
    release_image(&map_preview_image);
    release_image(&baked_atlas_image);
    xsdk_text_close();

    gpu_close_status = xsdk_gpu_close();
    if (!NT_SUCCESS(gpu_close_status)) {
        xsdk_log_write("probe: xsdk_gpu_close failed: 0x%08X", (unsigned)gpu_close_status);
        runtime_log_line("FATAL", "xsdk_gpu_close", (uint32_t)gpu_close_status);
        runtime_fault = true;
    }
#endif
    stronghold_runtime_localization_close(&localization_runtime);

    xsdk_log_write("probe: controller state %s; finished", input_seen ? "received" : "not received");
    runtime_log_line(runtime_fault ? "ERROR" : "INFO",
                     runtime_fault ? "TITLE_EXIT_WITH_ERRORS" : "TITLE_EXIT",
                     runtime_fault ? STATUS_UNSUCCESSFUL : STATUS_SUCCESS);
    const bool log_closed = runtime_fault_log_close();
    return (!runtime_fault && log_closed && NT_SUCCESS(fence_status) && NT_SUCCESS(gpu_close_status)) ? 0 : 1;
}