#include "rts_frame_trace.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char lines[STRONGHOLD_RTS_TRACE_CAPACITY]
              [STRONGHOLD_RTS_TRACE_LINE_CAPACITY];
    size_t count;
    bool accept;
} SinkCapture;

static bool capture_sink(void *context, const char *line)
{
    SinkCapture *capture = (SinkCapture *)context;
    if (capture == NULL || line == NULL || !capture->accept)
        return false;
    if (capture->count >= STRONGHOLD_RTS_TRACE_CAPACITY)
        return false;
    (void)snprintf(capture->lines[capture->count],
                   STRONGHOLD_RTS_TRACE_LINE_CAPACITY, "%s", line);
    ++capture->count;
    return true;
}

static void test_fifo_order_and_partial_drain(void)
{
    StrongholdRtsFrameTraceRing ring;
    stronghold_rts_frame_trace_init(&ring);
    assert(stronghold_rts_frame_trace_push(&ring, "frame=1"));
    assert(stronghold_rts_frame_trace_push(&ring, "frame=2"));
    assert(ring.count == 2u);

    SinkCapture capture = {.accept = true};
    assert(stronghold_rts_frame_trace_drain(
        &ring, capture_sink, &capture, 1u) == 1u);
    assert(ring.count == 1u && capture.count == 1u);
    assert(strcmp(capture.lines[0], "frame=1") == 0);

    assert(stronghold_rts_frame_trace_drain(
        &ring, capture_sink, &capture, 32u) == 1u);
    assert(ring.count == 0u && capture.count == 2u);
    assert(strcmp(capture.lines[1], "frame=2") == 0);
}

static void test_full_ring_drops_newest_and_counts(void)
{
    StrongholdRtsFrameTraceRing ring;
    stronghold_rts_frame_trace_init(&ring);
    char line[STRONGHOLD_RTS_TRACE_LINE_CAPACITY];
    for (unsigned i = 0u; i < STRONGHOLD_RTS_TRACE_CAPACITY; ++i) {
        (void)snprintf(line, sizeof(line), "frame=%u", i);
        assert(stronghold_rts_frame_trace_push(&ring, line));
    }
    assert(ring.count == STRONGHOLD_RTS_TRACE_CAPACITY);
    assert(!stronghold_rts_frame_trace_push(&ring, "frame=overflow"));
    assert(ring.dropped == 1u);
    assert(ring.count == STRONGHOLD_RTS_TRACE_CAPACITY);

    SinkCapture capture = {.accept = true};
    assert(stronghold_rts_frame_trace_drain(
        &ring, capture_sink, &capture, STRONGHOLD_RTS_TRACE_CAPACITY) ==
        STRONGHOLD_RTS_TRACE_CAPACITY);
    assert(strcmp(capture.lines[0], "frame=0") == 0);
    assert(strcmp(capture.lines[31], "frame=31") == 0);
}

static void test_sink_backpressure_retains_record(void)
{
    StrongholdRtsFrameTraceRing ring;
    stronghold_rts_frame_trace_init(&ring);
    assert(stronghold_rts_frame_trace_push(&ring, "frame=retry"));

    SinkCapture capture = {.accept = false};
    assert(stronghold_rts_frame_trace_drain(
        &ring, capture_sink, &capture, 1u) == 0u);
    assert(ring.count == 1u);

    capture.accept = true;
    assert(stronghold_rts_frame_trace_drain(
        &ring, capture_sink, &capture, 1u) == 1u);
    assert(ring.count == 0u);
    assert(capture.count == 1u);
    assert(strcmp(capture.lines[0], "frame=retry") == 0);
}

static void test_invalid_and_oversized_lines(void)
{
    StrongholdRtsFrameTraceRing ring;
    stronghold_rts_frame_trace_init(&ring);
    char line[STRONGHOLD_RTS_TRACE_LINE_CAPACITY + 1u];
    memset(line, 'x', sizeof(line));
    line[sizeof(line) - 1u] = '\0';
    assert(!stronghold_rts_frame_trace_push(&ring, ""));
    assert(!stronghold_rts_frame_trace_push(&ring, line));
    assert(!stronghold_rts_frame_trace_push(&ring, NULL));
    assert(!stronghold_rts_frame_trace_push(NULL, "frame=1"));
    assert(ring.count == 0u);
}

int main(void)
{
    test_fifo_order_and_partial_drain();
    test_full_ring_drops_newest_and_counts();
    test_sink_backpressure_retains_record();
    test_invalid_and_oversized_lines();
    puts("RTS frame trace ring tests: PASS");
    return 0;
}
