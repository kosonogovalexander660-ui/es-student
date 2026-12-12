#include "stream-task/stream-task.h"

#include "platform/platform.h"

#define STREAM_SYNC_WORD 0x5aa5u

typedef struct {
    uint16_t sync;
    uint16_t index;
    uint16_t count;
    uint8_t data[PLATFORM_STREAM_BYTES];
} stream_frame_t;

_Static_assert(sizeof(stream_frame_t) == 1030, "Stream frame must match protocol A");

static stream_task_callback_t callback;
static bool running;
static stream_frame_t frame;
static stream_stats_t stats;

void stream_task_init(stream_task_callback_t on_frame)
{
    callback = on_frame;
}

bool stream_task_start(uint8_t bits)
{
    if (running || !platform_stream_start(bits))
    {
        return false;
    }
    stats = (stream_stats_t){0};
    frame.sync = STREAM_SYNC_WORD;
    frame.count = bits == 8 ? 1024 : 512;
    running = true;
    return true;
}

void stream_task_handle(void)
{
    if (running && platform_stream_read(frame.data, &frame.index))
    {
        callback(&frame, sizeof(frame));
        ++stats.frames;
        stats.samples += frame.count;
    }
}

stream_stats_t stream_task_stop(void)
{
    if (running)
    {
        platform_stream_stop();
        running = false;
        stats.overruns = platform_stream_overruns();
    }
    return stats;
}
