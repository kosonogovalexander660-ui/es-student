#include "command.h"

#include <stdio.h>
#include <string.h>
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include "device.h"
#include "led.h"
#include "log.h"
#include "memory.h"

#define LINE_SIZE 32

static const uint BUTTON_PIN = 15;
static const uint DEBOUNCE_MS = 2;

static void led_enable(void)
{
    led_set(true);
    LOG_INF("led on\n");
}

static void led_disable(void)
{
    led_set(false);
    LOG_INF("led off\n");
}

static void ping(void)
{
    puts("pong");
}

const struct command_t commands[] = {
    {"enable", led_enable},
    {"disable", led_disable},
    {"info", device_info},
    {"version", log_version},
    {"ping", ping},
    {"mem_info", mem_info},
    {"fw_info", fw_info},
    {"dev_info", dev_info},
    {"boot_info", boot_info},
};

const uint command_count = sizeof(commands) / sizeof(commands[0]);

static void handle_command(const char *command)
{
    for (uint i = 0; i < command_count; ++i)
    {
        if (strcmp(command, commands[i].name) == 0 && commands[i].handler != NULL)
        {
            commands[i].handler();
            return;
        }
    }
    LOG_ERR("unknown command: %s\n", command);
}

static void read_line(void)
{
    static char line[LINE_SIZE];
    static size_t line_length;
    static bool overflow;
    int input = getchar_timeout_us(0);
    if (input < 0)
    {
        return;
    }
    if (input == '\r' || input == '\n')
    {
        if (overflow)
        {
            puts("\nerr command too long");
        }
        else if (line_length > 0)
        {
            putchar('\n');
            line[line_length] = '\0';
            LOG_DBG("got %s\n", line);
            handle_command(line);
        }
        line_length = 0;
        overflow = false;
        return;
    }
    if (input == '\b' || input == 127)
    {
        if (!overflow && line_length > 0)
        {
            --line_length;
            printf("\b \b");
        }
        return;
    }
    if (input >= 32 && input <= 126)
    {
        if (line_length + 1 < LINE_SIZE)
        {
            line[line_length++] = (char)input;
            putchar(input);
        }
        else
        {
            overflow = true;
        }
    }
}

static void poll_button(void)
{
    static bool stable = true;
    static bool candidate = true;
    static uint64_t changed_at;

    bool raw = gpio_get(BUTTON_PIN);
    uint64_t now = time_us_64();
    if (raw != candidate)
    {
        candidate = raw;
        changed_at = now;
    }
    else if (raw != stable && now - changed_at >= DEBOUNCE_MS * 1000u)
    {
        stable = raw;
        if (!stable)
        {
            led_toggle();
            LOG_INF("led %s\n", led_is_on() ? "on" : "off");
        }
    }
}

int main(void)
{
    led_init();
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    stdio_init_all();

    while (true)
    {
        poll_button();
        read_line();
    }
}
