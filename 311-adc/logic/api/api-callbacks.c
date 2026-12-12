#include "api/api-commands.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include "button-task/button-task.h"
#include "device/device.h"
#include "platform/platform.h"
#include "firmware.h"
#include "led-task/led-task.h"
#include "pi-task/pi-task.h"
#include "profiling/profiling.h"
#include "systime/systime.h"

static bool parse_uint32(const char *text, uint32_t *value)
{
    if (*text == '\0')
    {
        return false;
    }
    for (const char *digit = text; *digit; ++digit)
    {
        if (*digit < '0' || *digit > '9')
        {
            return false;
        }
    }
    errno = 0;
    unsigned long parsed = strtoul(text, NULL, 10);
    if (errno == ERANGE || parsed > UINT32_MAX)
    {
        return false;
    }
    *value = (uint32_t)parsed;
    return true;
}

static void info(const command_t *command)
{
    (void)command;
    device_info_t device;
    device_get_info(&device);
    printf("name: %s\nversion: %s\nproject: %s\nrepo: %s\n",
           FIRMWARE_NAME, FIRMWARE_VERSION, FIRMWARE_PROJECT, FIRMWARE_REPO);
    printf("board: %s\nserial: %s\n", device.board, device.serial);
    printf("chip: manufacturer 0x%03" PRIx32 ", part 0x%04" PRIx32 ", revision %" PRIu32 "\n",
           device.manufacturer, device.part, device.revision);
    printf("pico-sdk: %s\n", device.sdk_version);
}

static void uptime(const command_t *command)
{
    (void)command;
    printf("uptime: %" PRIu64 " ms\n", systime_ms());
}

static void led_status(void)
{
    static const char *const names[] = { "off", "on", "blink" };
    printf("led: %s, period %" PRIu32 " ms\n", names[led_task_get_state()], led_task_get_period_ms());
}

static void led_enable(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_ON);
    led_status();
}

static void led_disable(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_OFF);
    led_status();
}

static void led_blink(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_BLINK);
    led_status();
}

static void led_period(const command_t *command)
{
    uint32_t period;
    if (command->argc != 1 || !parse_uint32(command->argv[0], &period))
    {
        puts("error: usage led_period <period_ms>");
        return;
    }
    if (!led_task_set_period_ms(period))
    {
        puts("error: period_ms must be greater than 0");
        return;
    }
    led_status();
}

static void button(const command_t *command)
{
    (void)command;
    printf("button: %s, presses %" PRIu32 "\n",
           button_task_is_pressed() ? "pressed" : "released", button_task_get_press_count());
}

static void pi_start(const command_t *command)
{
    uint32_t terms = 1000000u;
    if (command->argc > 1 || (command->argc == 1 && !parse_uint32(command->argv[0], &terms)))
    {
        puts("error: usage pi_start [<terms>]");
    }
    else if (terms == 0)
    {
        puts("error: terms must be greater than 0");
    }
    else if (!pi_task_start(terms))
    {
        puts("error: pi is busy");
    }
    else
    {
        printf("pi: started, %" PRIu32 " terms\n", terms);
    }
}

static void pi(const command_t *command)
{
    (void)command;
    pi_result_t result = pi_task_get_result();
    switch (result.state)
    {
        case PI_NOT_STARTED:
            puts("pi: not started");
            break;
        case PI_RUNNING:
            puts("pi: running");
            break;
        case PI_READY:
            printf("pi: %.9f in %" PRIu64 " ms\n", result.value, result.elapsed_ms);
            break;
    }
}

static void profiling(const command_t *command)
{
    (void)command;
#if PROFILING_ENABLED
    profiling_result_t result;
    for (unsigned i = 0; profiling_get(i, &result); ++i)
    {
        printf("%-8s count %" PRIu64 " mean %.2f us max %" PRIu32 " us\n",
               result.name, result.count, result.mean_us, result.max_us);
    }
#else
    puts("profiling is disabled in this build");
#endif
}

static void profiling_reset_command(const command_t *command)
{
    (void)command;
    profiling_reset();
    puts("profiling reset");
}

#define TELEMETRY_DEFAULT_PERIOD_MS 100

static void get_voltage(const command_t *command)
{
    (void)command;
    printf("voltage: %.3f V\n", (double)platform_voltage_read());
}

static void get_temp(const command_t *command)
{
    (void)command;
    printf("temp: %.1f C\n", (double)platform_temp_read());
}

void api_print_telemetry(const telemetry_record_t *record)
{
    printf("tm: %" PRIu64 " %.3f %.1f\n", record->time_us,
           (double)record->voltage_v, (double)record->temp_c);
}

static void tm_start(const command_t *command)
{
    uint32_t period_ms = TELEMETRY_DEFAULT_PERIOD_MS;
    if (command->argc > 1 || (command->argc == 1 && !parse_uint32(command->argv[0], &period_ms)))
    {
        puts("error: usage tm_start [<period_ms>]");
    }
    else if (!telemetry_task_start(period_ms))
    {
        puts("error: period_ms must be at least 10");
    }
    else
    {
        printf("telemetry: started, period %" PRIu32 " ms\n", period_ms);
    }
}

static void tm_stop(const command_t *command)
{
    (void)command;
    telemetry_task_stop();
    puts("telemetry: stopped");
}

static void charge_on(const command_t *command)
{
    (void)command;
    platform_charge_set(true);
    puts("charge: on");
}

static void charge_off(const command_t *command)
{
    (void)command;
    platform_charge_set(false);
    puts("charge: off");
}

const api_command_t api_commands[] = {
    {"get_voltage", "read voltage on GP26", get_voltage},
    {"get_temp", "read die temperature", get_temp},
    {"tm_start", "[<period_ms>] start telemetry", tm_start},
    {"tm_stop", "stop telemetry", tm_stop},
    {"charge_on", "charge the RC circuit", charge_on},
    {"charge_off", "discharge the RC circuit", charge_off},
    {"info", "show firmware and board information", info},
    {"uptime", "show time since reset", uptime},
    {"led_enable", "turn the LED on", led_enable},
    {"led_disable", "turn the LED off", led_disable},
    {"led_blink", "make the LED blink", led_blink},
    {"led_period", "<period_ms> set blink period", led_period},
    {"button", "show button state and press count", button},
    {"pi_start", "[<terms>] start calculating pi", pi_start},
    {"pi", "show the latest pi result", pi},
    {"profiling", "show stopwatch statistics", profiling},
    {"profiling_reset", "reset stopwatch statistics", profiling_reset_command},
};

const size_t api_command_count = sizeof(api_commands) / sizeof(api_commands[0]);
