#ifndef STRONGHOLD_RTS_BUILD_PREVIEW_H
#define STRONGHOLD_RTS_BUILD_PREVIEW_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "pad_commands.h"
typedef enum {
 STRONGHOLD_BUILD_VALIDATION_UNAVAILABLE=0, STRONGHOLD_BUILD_VALIDATION_OK,
 STRONGHOLD_BUILD_VALIDATION_WATER, STRONGHOLD_BUILD_VALIDATION_SLOPE,
 STRONGHOLD_BUILD_VALIDATION_OCCUPIED, STRONGHOLD_BUILD_VALIDATION_ENEMY_ZONE,
 STRONGHOLD_BUILD_VALIDATION_OUT_OF_MAP
} StrongholdBuildValidation;
typedef enum {
 STRONGHOLD_BUILD_HINT_HIDDEN=0, STRONGHOLD_BUILD_HINT_GREEN,
 STRONGHOLD_BUILD_HINT_RED, STRONGHOLD_BUILD_HINT_YELLOW
} StrongholdBuildHintColor;
enum { STRONGHOLD_BUILD_CONFIRM_DWELL_MS=300, STRONGHOLD_BUILD_PREVIEW_MAX_DELTA_MS=100 };
typedef struct {
 bool initialized;
 int32_t tile_x, tile_y;
 StrongholdBuildCategory category;
 StrongholdTemplateKind template_kind;
 uint32_t stable_ms;
} StrongholdBuildPreviewState;
typedef struct {
 bool visible, confirm_accepted, confirm_blocked;
 StrongholdPadContext context;
 StrongholdBuildCategory category;
 StrongholdTemplateKind template_kind;
 StrongholdBuildHintColor color;
 StrongholdBuildValidation validation;
 uint32_t stable_ms;
 uint64_t frame_number;
 int32_t tile_x, tile_y;
 const char *reason_ru;
} StrongholdBuildPreviewOutput;
void stronghold_build_preview_init(StrongholdBuildPreviewState *state);
/* Host supplies verified map validation. This module does not infer terrain,
 * occupancy, sectors, costs or original engine APIs. Confirmation is gated,
 * never auto-places a building. frame_delta_ms is clamped to 100 ms. */
void stronghold_build_preview_update(
 StrongholdBuildPreviewState *state, const StrongholdPadCommandOutput *commands,
 uint64_t frame_number, int32_t tile_x, int32_t tile_y, uint32_t frame_delta_ms,
 StrongholdBuildValidation validation, StrongholdBuildPreviewOutput *output);
/* Deterministic per-frame record; caller forwards it to the platform logger. */
bool stronghold_build_preview_format_log(
 const StrongholdBuildPreviewOutput *output, char *buffer, size_t buffer_size);
#endif
