#ifndef STRONGHOLD_XENIA_HEADLESS_PRESENT_H
#define STRONGHOLD_XENIA_HEADLESS_PRESENT_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    volatile uint32_t *buffer;
    uint32_t address;
    uint32_t width;
    uint32_t height;
    bool frame_open;
    bool open;
} StrongholdXeniaPresent;
bool stronghold_xenia_present_open(StrongholdXeniaPresent *,uint32_t,uint32_t);
bool stronghold_xenia_present_begin(StrongholdXeniaPresent *,uint32_t *,uint32_t);
bool stronghold_xenia_present_end(StrongholdXeniaPresent *);
bool stronghold_xenia_present_close(StrongholdXeniaPresent *);
#endif
