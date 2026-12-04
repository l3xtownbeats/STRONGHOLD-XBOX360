#ifndef STRONGHOLD_XENIA_HEADLESS_PRESENT_H
#define STRONGHOLD_XENIA_HEADLESS_PRESENT_H

#include <stdbool.h>
#include <stdint.h>

enum { STRONGHOLD_XENIA_PRESENT_BUFFER_COUNT = 2u };

typedef struct {
    volatile uint32_t *buffers[STRONGHOLD_XENIA_PRESENT_BUFFER_COUNT];
    uint32_t addresses[STRONGHOLD_XENIA_PRESENT_BUFFER_COUNT];
    uint32_t fences[STRONGHOLD_XENIA_PRESENT_BUFFER_COUNT];
    bool fence_pending[STRONGHOLD_XENIA_PRESENT_BUFFER_COUNT];
    uint32_t width;
    uint32_t height;
    uint32_t next_frame;
    uint32_t active_index;
    bool frame_open;
    bool open;
} StrongholdXeniaPresent;

bool stronghold_xenia_present_open(
    StrongholdXeniaPresent *present,
    uint32_t width,
    uint32_t height);
bool stronghold_xenia_present_begin(
    StrongholdXeniaPresent *present,
    uint32_t *address,
    uint32_t timeout_ms);
bool stronghold_xenia_present_end(StrongholdXeniaPresent *present);
bool stronghold_xenia_present_close(StrongholdXeniaPresent *present);

#endif
