#include "rts_frame_trace.h"

#include <string.h>

void stronghold_rts_frame_trace_init(StrongholdRtsFrameTraceRing *ring)
{
    if (ring == NULL)
        return;
    *ring = (StrongholdRtsFrameTraceRing){0};
}

bool stronghold_rts_frame_trace_push(
    StrongholdRtsFrameTraceRing *ring,
    const char *line)
{
    if (ring == NULL || line == NULL ||
        ring->head >= STRONGHOLD_RTS_TRACE_CAPACITY ||
        ring->count > STRONGHOLD_RTS_TRACE_CAPACITY)
        return false;

    size_t length = 0u;
    while (length < STRONGHOLD_RTS_TRACE_LINE_CAPACITY &&
           line[length] != '\0')
        ++length;
    if (length == 0u ||
        length >= STRONGHOLD_RTS_TRACE_LINE_CAPACITY)
        return false;

    if (ring->count == STRONGHOLD_RTS_TRACE_CAPACITY) {
        if (ring->dropped != UINT32_MAX)
            ++ring->dropped;
        return false;
    }

    uint32_t tail = ring->head + ring->count;
    if (tail >= STRONGHOLD_RTS_TRACE_CAPACITY)
        tail -= STRONGHOLD_RTS_TRACE_CAPACITY;
    memcpy(ring->lines[tail], line, length + 1u);
    ++ring->count;
    return true;
}

size_t stronghold_rts_frame_trace_drain(
    StrongholdRtsFrameTraceRing *ring,
    StrongholdRtsFrameTraceSink sink,
    void *context,
    size_t max_records)
{
    if (ring == NULL || sink == NULL ||
        ring->head >= STRONGHOLD_RTS_TRACE_CAPACITY ||
        ring->count > STRONGHOLD_RTS_TRACE_CAPACITY)
        return 0u;

    size_t drained = 0u;
    while (ring->count != 0u && drained < max_records) {
        const char *line = ring->lines[ring->head];
        if (!sink(context, line))
            break;

        ring->lines[ring->head][0] = '\0';
        ring->head = ring->head == STRONGHOLD_RTS_TRACE_CAPACITY - 1u
            ? 0u : ring->head + 1u;
        --ring->count;
        ++drained;
    }
    return drained;
}
