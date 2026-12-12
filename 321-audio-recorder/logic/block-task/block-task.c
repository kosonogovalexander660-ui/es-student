#include "block-task/block-task.h"

static block_task_callback_t callback;
static bool running;
static block_request_t pending_request;
static uint32_t pending_window_ms;

void block_task_init(block_task_callback_t on_block)
{
    callback = on_block;
    running = false;
}

bool block_task_start(uint32_t count, block_request_t request, uint32_t window_ms)
{
    if (running || !platform_block_start(count))
    {
        return false;
    }
    pending_request = request;
    pending_window_ms = window_ms;
    running = true;
    return true;
}

void block_task_handle(void)
{
    if (running && platform_block_done())
    {
        platform_block_t block;
        platform_block_get(&block);
        running = false;
        callback(pending_request, &block, pending_window_ms);
    }
}
