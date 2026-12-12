#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "platform/platform.h"

typedef enum {
    BLOCK_DMA_CAP,
    BLOCK_MIC_BIAS,
    BLOCK_MIC_LEVEL,
} block_request_t;

typedef void (*block_task_callback_t)(block_request_t request, const platform_block_t *block, uint32_t window_ms);

void block_task_init(block_task_callback_t on_block);
bool block_task_start(uint32_t count, block_request_t request, uint32_t window_ms);
void block_task_handle(void);
