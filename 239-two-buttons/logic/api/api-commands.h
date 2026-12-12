#pragma once

#include "api/api.h"

typedef struct {
    const char *name;
    const char *help;
    void (*callback)(const command_t *command);
} api_command_t;

extern const api_command_t api_commands[];
extern const size_t api_command_count;
