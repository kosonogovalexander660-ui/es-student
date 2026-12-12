#pragma once

#include "stdio-text-protocol/stdio-text-protocol.h"
#include "telemetry-task/telemetry-task.h"
#include "block-task/block-task.h"

void api_handle(const command_t *command);
void api_print_telemetry(const telemetry_record_t *record);
void api_print_block(block_request_t request, const platform_block_t *block, uint32_t window_ms);
