#pragma once

#include <stdbool.h>
#include <stddef.h>

#define COMMAND_MAX_ARGS 4

typedef struct {
    const char *name;
    size_t argc;
    const char *argv[COMMAND_MAX_ARGS];
    bool truncated;
} command_t;

void stdio_text_protocol_init(void);
const command_t *stdio_text_protocol_handle(void);
