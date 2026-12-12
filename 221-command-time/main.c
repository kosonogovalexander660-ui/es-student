#include "command.h"

#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "clock.h"
#include "device.h"
#include "led.h"
#include "log.h"
#include "memory.h"
#include "profiling.h"

#define LINE_SIZE 32

const uint BLINK_HALF_PERIOD_MS = 500;
// При оценке 600 тактов на член и 125 МГц миллион членов займёт около 4,8 с.
const uint CALC_PI_TERMS = 1000000;

static void uptime(void)
{
    printf("uptime: %llu ms\n", (unsigned long long)(time_us_64() / 1000));
}

static double calc_pi(uint terms)
{
    double sum = 0.0;
    for (uint i = 0; i < terms; ++i)
    {
        double term = 1.0 / (2.0 * i + 1.0);
        sum += (i & 1u) ? -term : term;
    }
    return 4.0 * sum;
}

static void calc_pi_command(void)
{
    uint64_t started = time_us_64();
    volatile double pi_result = calc_pi(CALC_PI_TERMS);
    uint64_t spent_us = time_us_64() - started;
    printf("pi: %.8f\n", pi_result);
    printf("time: %llu ms\n", (unsigned long long)(spent_us / 1000));
}

static void main_time_exec(void)
{
    printf("iteration avg %.2f us, max %u us\n", (double)profiling_avg_us(), (unsigned)profiling_max_us());
}

static void main_time_reset(void)
{
    profiling_reset_max();
    puts("max reset");
}

static void ping(void)
{
    puts("pong");
}

const struct command_t commands[] = {
    {"info", device_info},
    {"version", log_version},
    {"ping", ping},
    {"mem_info", mem_info},
    {"fw_info", fw_info},
    {"dev_info", dev_info},
    {"boot_info", boot_info},
    {"clk_info", clk_info},
    {"uptime", uptime},
    {"calc_pi", calc_pi_command},
    {"main_time_exec", main_time_exec},
    {"main_time_reset", main_time_reset},
    {"clk_sys_low", clk_sys_low},
    {"clk_sys_default", clk_sys_default},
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

int main(void)
{
    led_init();
    stdio_init_all();

    uint64_t last_blink = time_us_64();
    uint64_t period_us = BLINK_HALF_PERIOD_MS * 1000u;
    profiling_init();
    while (true)
    {
        profiling_iteration();
        uint64_t now = time_us_64();
        uint64_t elapsed = now - last_blink;
        if (elapsed >= period_us)
        {
            uint64_t periods = elapsed / period_us;
            last_blink += periods * period_us;
            if (periods & 1u)
            {
                led_toggle();
            }
        }
        read_line();
    }
}
