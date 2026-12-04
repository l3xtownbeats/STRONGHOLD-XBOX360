#ifndef STRONGHOLD_RTS_FRAME_TRACE_H
#define STRONGHOLD_RTS_FRAME_TRACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_RTS_TRACE_CAPACITY = 32,
    STRONGHOLD_RTS_TRACE_LINE_CAPACITY = 256
};

typedef struct {
    char lines[STRONGHOLD_RTS_TRACE_CAPACITY]
              [STRONGHOLD_RTS_TRACE_LINE_CAPACITY];
    uint32_t head;
    uint32_t count;
    uint32_t dropped;
} StrongholdRtsFrameTraceRing;

/* The ring is fixed-size, allocation-free, and single-thread-owned. */
void stronghold_rts_frame_trace_init(StrongholdRtsFrameTraceRing *ring);

/* A full ring drops the newest record and increments dropped. */
bool stronghold_rts_frame_trace_push(
    StrongholdRtsFrameTraceRing *ring,
    const char *line);

/* Return false from the sink to stop draining and retain the current record. */
typedef bool (*StrongholdRtsFrameTraceSink)(
    void *context,
    const char *line);

size_t stronghold_rts_frame_trace_drain(
    StrongholdRtsFrameTraceRing *ring,
    StrongholdRtsFrameTraceSink sink,
    void *context,
    size_t max_records);

#endif
