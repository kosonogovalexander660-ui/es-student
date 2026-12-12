#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef void (*stream_task_callback_t)(const void *data, uint32_t length);

typedef struct {
    uint32_t frames;
    uint32_t samples;
    uint32_t overruns;
} stream_stats_t;

void stream_task_init(stream_task_callback_t on_frame);
bool stream_task_start(uint8_t bits);
void stream_task_handle(void);
stream_stats_t stream_task_stop(void);
