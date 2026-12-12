#include "stdio-text-protocol/stdio-text-protocol.h"

#include <stdio.h>
#include "pico/stdlib.h"

#define FRAME_MAX_LENGTH 63

static char frame[FRAME_MAX_LENGTH + 1];
static size_t length;
static bool overflow;
static command_t command;

void stdio_text_protocol_init(void)
{
    length = 0;
    overflow = false;
}

static const command_t *parse_frame(void)
{
    if (length == 0 && !overflow)
    {
        return NULL;
    }

    putchar('\n');
    frame[length] = '\0';
    command = (command_t){ .truncated = overflow };
    length = 0;
    overflow = false;
    char *cursor = frame;
    while (*cursor != '\0')
    {
        if (*cursor == ' ')
        {
            ++cursor;
            continue;
        }
        char *token = cursor;
        while (*cursor != '\0' && *cursor != ' ')
        {
            ++cursor;
        }
        if (*cursor != '\0')
        {
            *cursor++ = '\0';
        }
        if (command.name == NULL)
        {
            command.name = token;
        }
        else if (command.argc < COMMAND_MAX_ARGS)
        {
            command.argv[command.argc++] = token;
        }
        else
        {
            command.truncated = true;
            break;
        }
    }
    return command.name != NULL || command.truncated ? &command : NULL;
}

const command_t *stdio_text_protocol_handle(void)
{
    int input = getchar_timeout_us(0);
    if (input < 0)
    {
        return NULL;
    }
    if (input == '\r' || input == '\n')
    {
        return parse_frame();
    }
    if (input == '\b' || input == 127)
    {
        if (length > 0)
        {
            --length;
            overflow = false;
            printf("\b \b");
        }
    }
    else if (input >= 32 && input <= 126)
    {
        if (length < FRAME_MAX_LENGTH)
        {
            frame[length++] = (char)input;
            putchar(input);
        }
        else
        {
            overflow = true;
        }
    }
    return NULL;
}
