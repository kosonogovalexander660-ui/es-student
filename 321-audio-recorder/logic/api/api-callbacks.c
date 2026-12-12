#include "api/api-commands.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include "stream-task/stream-task.h"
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
    if (platform_adc_busy())
    {
        puts("error: adc busy");
        return;
    }

    (void)command;
    printf("voltage: %.3f V\n", (double)platform_voltage_read());
}

static void get_temp(const command_t *command)
{
    if (platform_adc_busy())
    {
        puts("error: adc busy");
        return;
    }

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
    if (platform_adc_busy())
    {
        puts("error: adc busy");
        return;
    }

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

static void timer_blink_start(const command_t *command)
{
    uint32_t period;
    if (command->argc != 1 || !parse_uint32(command->argv[0], &period))
    {
        puts("error: usage timer_blink_start <period_ms>");
    }
    else if (!platform_blink_start(period))
    {
        puts("error: period_ms must be 10..60000");
    }
    else
    {
        printf("timer_blink: started, period %" PRIu32 " ms\n", period);
    }
}

static void timer_blink_stop(const command_t *command)
{
    (void)command;
    printf("timer_blink: stopped, %" PRIu32 " toggles\n", platform_blink_stop());
}

static bool adc_experiment_available(void)
{
    return !platform_adc_busy() && telemetry_task_get_state() == TELEMETRY_STATE_IDLE;
}

static void cap_start(const command_t *command)
{
    uint32_t count;
    uint32_t period;
    if (command->argc != 2 || !parse_uint32(command->argv[0], &count) || !parse_uint32(command->argv[1], &period))
    {
        puts("error: usage cap_start <N> <period_us>");
    }
    else if (count < 1 || count > PLATFORM_CAPTURE_MAX || period < 10 || period > INT32_MAX)
    {
        puts("error: N must be 1..2000, period_us at least 10");
    }
    else if (!adc_experiment_available() || !platform_capture_start(count, period))
    {
        puts("error: adc busy");
    }
    else
    {
        printf("capture: started, %" PRIu32 " samples, period %" PRIu32 " us\n", count, period);
    }
}

static void cap_dump(const command_t *command)
{
    (void)command;
    if (!platform_capture_done())
    {
        puts("error: no capture");
        return;
    }
    platform_capture_t cap;
    platform_capture_get(&cap);
    uint32_t min_interval = cap.count > 1 ? UINT32_MAX : 0;
    uint32_t max_interval = 0;
    for (uint32_t i = 1; i < cap.count; ++i)
    {
        uint32_t interval = cap.times_us[i] - cap.times_us[i - 1];
        min_interval = interval < min_interval ? interval : min_interval;
        max_interval = interval > max_interval ? interval : max_interval;
    }
    double load = 100.0 * cap.handler_us / ((double)cap.period_us * cap.count);
    printf("capture: %" PRIu32 " samples, period %" PRIu32 " us, interval %" PRIu32 "..%" PRIu32 " us, handler %.1f %%\n",
           cap.count, cap.period_us, min_interval, max_interval, load);
    for (uint32_t i = 0; i < cap.count; ++i)
    {
        if (i % 16 == 0)
        {
            printf("cap:");
        }
        printf(" %u", (unsigned)cap.samples[i]);
        if (i % 16 == 15 || i + 1 == cap.count)
        {
            putchar('\n');
        }
    }
}

static void dma_cap(const command_t *command)
{
    uint32_t count;
    if (command->argc != 1 || !parse_uint32(command->argv[0], &count))
    {
        puts("error: usage dma_cap <N>");
    }
    else if (count == 0 || count > PLATFORM_BLOCK_MAX)
    {
        puts("error: N must be 1..8192");
    }
    else if (!adc_experiment_available() || !block_task_start(count, BLOCK_DMA_CAP, 0))
    {
        puts("error: adc busy");
    }
}

static void mic_bias(const command_t *command)
{
    (void)command;
    if (!adc_experiment_available() || !block_task_start(4410, BLOCK_MIC_BIAS, 100))
    {
        puts("error: adc busy");
    }
}

static void mic_level(const command_t *command)
{
    uint32_t window_ms = 100;
    if (command->argc > 1 || (command->argc == 1 && !parse_uint32(command->argv[0], &window_ms)))
    {
        puts("error: usage mic_level [<ms>]");
    }
    else if (window_ms < 1 || window_ms > 185)
    {
        puts("error: ms must be 1..185");
    }
    else
    {
        uint32_t count = (window_ms * PLATFORM_SAMPLE_RATE_HZ) / 1000u;
        if (!adc_experiment_available() || !block_task_start(count, BLOCK_MIC_LEVEL, window_ms))
        {
            puts("error: adc busy");
        }
    }
}

void api_print_block(block_request_t request, const platform_block_t *block, uint32_t window_ms)
{
    uint32_t sum = 0;
    uint16_t minimum = UINT16_MAX;
    uint16_t maximum = 0;
    for (uint32_t i = 0; i < block->count; ++i)
    {
        uint16_t sample = block->samples[i];
        sum += sample;
        minimum = sample < minimum ? sample : minimum;
        maximum = sample > maximum ? sample : maximum;
    }

    double mean = (double)sum / block->count;
    if (request == BLOCK_DMA_CAP)
    {
        uint32_t expected = ((uint64_t)block->count * 1000000u + PLATFORM_SAMPLE_RATE_HZ / 2u) / PLATFORM_SAMPLE_RATE_HZ;
        printf("dma_cap: %" PRIu32 " samples in %" PRIu32 " us, expected %" PRIu32 " us, min %u max %u mean %.1f\n",
               block->count, block->elapsed_us, expected, (unsigned)minimum, (unsigned)maximum, mean);
    }
    else if (request == BLOCK_MIC_BIAS)
    {
        printf("mic: bias %.3f V\n", mean * 3.3 / 4096.0);
    }
    else
    {
        double energy = 0.0;
        for (uint32_t i = 0; i < block->count; ++i)
        {
            double deviation = block->samples[i] - mean;
            energy += deviation * deviation;
        }
        double peak = fmax(mean - minimum, maximum - mean);
        printf("mic: level %.1f mV rms, peak %.1f mV, %" PRIu32 " ms\n",
               sqrt(energy / block->count) * (3300.0 / 4096.0), peak * (3300.0 / 4096.0), window_ms);
    }
}

static void stream_start(const command_t *command)
{
    uint32_t bits = 16;
    if (command->argc > 1 || (command->argc == 1 && !parse_uint32(command->argv[0], &bits)) ||
        (bits != 8 && bits != 16))
    {
        puts("error: usage stream_start [8|16]");
    }
    else if (!adc_experiment_available() || !stream_task_start((uint8_t)bits))
    {
        puts("error: adc busy");
    }
    else
    {
        platform_blink_start(250);
        printf("stream: started, 44100 Hz, %" PRIu32 " bit\n", bits);
    }
}

static void stream_stop(const command_t *command)
{
    (void)command;
    stream_stats_t stats = stream_task_stop();
    platform_blink_stop();
    printf("stream: stopped, %" PRIu32 " frames, %" PRIu32 " samples, %" PRIu32 " overruns\n",
           stats.frames, stats.samples, stats.overruns);
}

static void generate_tone(const command_t *command)
{
    uint32_t hz;
    if (command->argc != 1 || !parse_uint32(command->argv[0], &hz))
    {
        puts("error: usage generate_tone <Hz>");
    }
    else if (!platform_tone_set(hz))
    {
        puts("error: Hz must be 0 or 20..20000");
    }
    else if (hz == 0)
    {
        puts("tone: off");
    }
    else
    {
        printf("tone: %" PRIu32 " Hz\n", hz);
    }
}

static void wdt_enable(const command_t *command)
{
    uint32_t timeout_ms;
    if (command->argc != 1 || !parse_uint32(command->argv[0], &timeout_ms))
    {
        puts("error: usage wdt_enable <timeout_ms>");
    }
    else if (!platform_watchdog_enable(timeout_ms))
    {
        puts("error: timeout_ms must be 1..8388");
    }
    else
    {
        printf("wdt: enabled, timeout %" PRIu32 " ms\n", timeout_ms);
    }
}

static void hang(const command_t *command)
{
    (void)command;
    if (!platform_watchdog_active())
    {
        puts("error: watchdog is disabled");
        return;
    }
    puts("hang: superloop stopped");
    fflush(stdout);
    while (true)
    {
        // Намеренно оставляем сторожевой таймер без обновления.
    }
}

static void reset_reason(const command_t *command)
{
    (void)command;
    uint32_t restarts;
    bool watchdog = platform_watchdog_caused_reset(&restarts);
    printf("reset: %s, restarts %" PRIu32 "\n", watchdog ? "watchdog" : "other", restarts);
}

const api_command_t api_commands[] = {
    {"timer_blink_start", "<period_ms> start timer LED", timer_blink_start},
    {"timer_blink_stop", "stop timer LED", timer_blink_stop},
    {"cap_start", "<N> <period_us> start timer capture", cap_start},
    {"cap_dump", "print timer capture", cap_dump},
    {"dma_cap", "<N> capture a block with DMA", dma_cap},
    {"stream_start", "[8|16] start binary stream", stream_start},
    {"stream_stop", "stop binary stream", stream_stop},
    {"generate_tone", "<Hz> set PWM frequency", generate_tone},
    {"wdt_enable", "<timeout_ms> enable watchdog", wdt_enable},
    {"hang", "wait for watchdog reset", hang},
    {"reset_reason", "show reset reason", reset_reason},
    {"mic_bias", "measure microphone bias", mic_bias},
    {"mic_level", "[<ms>] measure microphone level", mic_level},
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
