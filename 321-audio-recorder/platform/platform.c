#include "platform/platform.h"

#include "pico/stdlib.h"
#include <string.h>
#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "hardware/watchdog.h"
#include "hardware/structs/watchdog.h"
#include "hardware/sync.h"
#include "pico/stdio.h"

static const uint LED_PIN = 25;
static const uint BUTTON_PIN = 15;

static const uint ADC_PIN = 26;
static const uint ADC_CHANNEL = 0;
static const uint TEMP_CHANNEL = 4;
static const uint CHARGE_PIN = 22;
static const float ADC_VOLTS_PER_CODE = 3.3f / 4096.0f;

#define ADC_CLOCK_HZ 48000000.0f
#define WATCHDOG_MAX_MS 8388u
#define RESTART_SCRATCH 0u

typedef enum {
    ADC_IDLE,
    ADC_TIMER,
    ADC_BLOCK,
    ADC_STREAM,
} adc_user_t;

static const uint TONE_PIN = 20;
static repeating_timer_t blink_timer;
static volatile bool blink_running;
static volatile bool blink_on;
static volatile uint32_t blink_toggles;

static volatile adc_user_t adc_user;
static repeating_timer_t capture_timer;
static uint16_t capture_samples[PLATFORM_CAPTURE_MAX];
static uint32_t capture_times[PLATFORM_CAPTURE_MAX];
static uint32_t capture_count;
static uint32_t capture_period_us;
static volatile uint32_t capture_index;
static volatile uint32_t capture_handler_us;
static volatile bool capture_ready;

static int block_channel;
static uint16_t block_samples[PLATFORM_BLOCK_MAX];
static uint32_t block_count;
static uint32_t block_start_us;
static volatile uint32_t block_end_us;
static volatile bool block_ready;

static int stream_channels[2];
static uint8_t stream_buffers[2][PLATFORM_STREAM_BYTES] __attribute__((aligned(4)));
static uint32_t stream_samples;
static volatile uint8_t stream_ready;
static volatile uint32_t stream_overruns;
static volatile uint16_t stream_sequence[2];
static uint16_t stream_next_index;

static bool watchdog_reset;
static uint32_t watchdog_restarts;
static bool watchdog_active;

static void on_dma(void);

void platform_init(void)
{
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    adc_init();
    adc_gpio_init(ADC_PIN);
    adc_set_temp_sensor_enabled(true);
    gpio_init(CHARGE_PIN);
    gpio_set_dir(CHARGE_PIN, GPIO_OUT);
    gpio_put(CHARGE_PIN, false);
    block_channel = dma_claim_unused_channel(true);
    stream_channels[0] = dma_claim_unused_channel(true);
    stream_channels[1] = dma_claim_unused_channel(true);
    irq_set_exclusive_handler(DMA_IRQ_0, on_dma);
    irq_set_enabled(DMA_IRQ_0, true);
    watchdog_reset = watchdog_enable_caused_reboot();
    watchdog_restarts = watchdog_reset ? watchdog_hw->scratch[RESTART_SCRATCH] + 1u : 0u;
    watchdog_hw->scratch[RESTART_SCRATCH] = watchdog_restarts;
    platform_tone_set(0);
    stdio_init_all();
}

void platform_led_set(bool on)
{
    if (!blink_running)
    {
        gpio_put(LED_PIN, on);
    }
}

bool platform_button_read(void)
{
    return !gpio_get(BUTTON_PIN);
}


float platform_voltage_read(void)
{
    adc_select_input(ADC_CHANNEL);
    return adc_read() * ADC_VOLTS_PER_CODE;
}

float platform_temp_read(void)
{
    adc_select_input(TEMP_CHANNEL);
    float voltage = adc_read() * ADC_VOLTS_PER_CODE;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}

void platform_charge_set(bool on)
{
    gpio_put(CHARGE_PIN, on);
}


static bool on_blink(repeating_timer_t *timer)
{
    (void)timer;
    blink_on = !blink_on;
    gpio_put(LED_PIN, blink_on);
    ++blink_toggles;
    return true;
}

bool platform_blink_start(uint32_t period_ms)
{
    if (period_ms < 10 || period_ms > 60000)
    {
        return false;
    }
    platform_blink_stop();
    blink_toggles = 0;
    blink_on = true;
    gpio_put(LED_PIN, true);
    blink_running = add_repeating_timer_ms(-(int32_t)period_ms, on_blink, NULL, &blink_timer);
    if (!blink_running)
    {
        gpio_put(LED_PIN, false);
    }
    return blink_running;
}

uint32_t platform_blink_stop(void)
{
    if (blink_running)
    {
        cancel_repeating_timer(&blink_timer);
        blink_running = false;
        gpio_put(LED_PIN, false);
    }
    return blink_toggles;
}

bool platform_adc_busy(void)
{
    return adc_user != ADC_IDLE;
}

static bool on_capture(repeating_timer_t *timer)
{
    (void)timer;
    uint32_t started = time_us_32();
    uint32_t i = capture_index;
    capture_times[i] = started;
    capture_samples[i] = adc_read();
    capture_handler_us += time_us_32() - started;
    capture_index = i + 1;
    if (capture_index == capture_count)
    {
        capture_ready = true;
        adc_user = ADC_IDLE;
        return false;
    }
    return true;
}

bool platform_capture_start(uint32_t count, uint32_t period_us)
{
    if (platform_adc_busy() || count == 0 || count > PLATFORM_CAPTURE_MAX || period_us < 10 || period_us > INT32_MAX)
    {
        return false;
    }
    adc_user = ADC_TIMER;
    capture_ready = false;
    capture_count = count;
    capture_period_us = period_us;
    capture_index = 0;
    capture_handler_us = 0;
    adc_select_input(ADC_CHANNEL);
    if (!add_repeating_timer_us(-(int64_t)period_us, on_capture, NULL, &capture_timer))
    {
        adc_user = ADC_IDLE;
        return false;
    }
    return true;
}

bool platform_capture_done(void)
{
    return capture_ready;
}

void platform_capture_get(platform_capture_t *capture)
{
    *capture = (platform_capture_t){
        .samples = capture_samples,
        .times_us = capture_times,
        .count = capture_index,
        .period_us = capture_period_us,
        .handler_us = capture_handler_us,
    };
}

static void adc_dma_setup(bool shift)
{
    adc_select_input(ADC_CHANNEL);
    adc_fifo_drain();
    adc_fifo_setup(true, true, 1, false, shift);
    adc_set_clkdiv(ADC_CLOCK_HZ / PLATFORM_SAMPLE_RATE_HZ - 1.0f);
}

static void adc_dma_stop(void)
{
    adc_run(false);
    adc_fifo_drain();
    adc_fifo_setup(false, false, 1, false, false);
    adc_set_clkdiv(0);
}

static dma_channel_config adc_dma_config(int channel, bool shift)
{
    dma_channel_config config = dma_channel_get_default_config(channel);
    channel_config_set_transfer_data_size(&config, shift ? DMA_SIZE_8 : DMA_SIZE_16);
    channel_config_set_read_increment(&config, false);
    channel_config_set_write_increment(&config, true);
    channel_config_set_dreq(&config, DREQ_ADC);
    return config;
}

bool platform_block_start(uint32_t count)
{
    if (platform_adc_busy() || count == 0 || count > PLATFORM_BLOCK_MAX)
    {
        return false;
    }
    block_ready = false;
    block_count = count;
    adc_user = ADC_BLOCK;
    adc_dma_setup(false);
    dma_channel_config config = adc_dma_config(block_channel, false);
    dma_channel_configure(block_channel, &config, block_samples, &adc_hw->fifo, count, false);
    dma_hw->ints0 = 1u << block_channel;
    dma_channel_set_irq0_enabled(block_channel, true);
    block_start_us = time_us_32();
    dma_channel_start(block_channel);
    adc_run(true);
    return true;
}

bool platform_block_done(void)
{
    return block_ready;
}

void platform_block_get(platform_block_t *block)
{
    *block = (platform_block_t){ block_samples, block_count, block_end_us - block_start_us };
    block_ready = false;
}

static void on_dma(void)
{
    uint32_t pending = dma_hw->ints0;
    if (pending & (1u << block_channel))
    {
        dma_hw->ints0 = 1u << block_channel;
        block_end_us = time_us_32();
        adc_dma_stop();
        block_ready = true;
        adc_user = ADC_IDLE;
    }
    for (unsigned i = 0; i < 2; ++i)
    {
        int channel = stream_channels[i];
        if ((pending & (1u << channel)) == 0)
        {
            continue;
        }
        dma_hw->ints0 = 1u << channel;
        if (adc_user != ADC_STREAM)
        {
            continue;
        }
        // Передать готовый буфер и исключить буфер, который уже заполняется.
        uint8_t active = 1u << (1u - i);
        if (stream_ready & active)
        {
            stream_ready &= (uint8_t)~active;
            ++stream_overruns;
        }
        stream_sequence[i] = stream_next_index++;
        stream_ready |= 1u << i;
        dma_channel_set_write_addr(channel, stream_buffers[i], false);
        dma_channel_set_trans_count(channel, stream_samples, false);
    }
}

bool platform_stream_start(uint8_t bits)
{
    if (platform_adc_busy() || (bits != 8 && bits != 16))
    {
        return false;
    }
    adc_user = ADC_STREAM;
    bool shift = bits == 8;
    stream_samples = shift ? 1024 : 512;
    stream_ready = 0;
    stream_next_index = 0;
    stream_overruns = 0;
    adc_dma_setup(shift);
    for (unsigned i = 0; i < 2; ++i)
    {
        int channel = stream_channels[i];
        dma_channel_config config = adc_dma_config(channel, shift);
        channel_config_set_chain_to(&config, stream_channels[1u - i]);
        dma_channel_configure(channel, &config, stream_buffers[i], &adc_hw->fifo, stream_samples, false);
        dma_hw->ints0 = 1u << channel;
        dma_channel_set_irq0_enabled(channel, true);
    }
    dma_channel_start(stream_channels[0]);
    adc_run(true);
    return true;
}

void platform_stream_stop(void)
{
    if (adc_user != ADC_STREAM)
    {
        return;
    }
    uint32_t interrupts = save_and_disable_interrupts();
    adc_run(false);
    for (unsigned i = 0; i < 2; ++i)
    {
        dma_channel_set_irq0_enabled(stream_channels[i], false);
    }
    for (unsigned i = 0; i < 2; ++i)
    {
        dma_channel_abort(stream_channels[i]);
        dma_hw->ints0 = 1u << stream_channels[i];
    }
    adc_dma_stop();
    stream_ready = 0;
    adc_user = ADC_IDLE;
    restore_interrupts(interrupts);
}

bool platform_stream_read(void *data, uint16_t *index)
{
    uint32_t interrupts = save_and_disable_interrupts();
    for (unsigned i = 0; i < 2; ++i)
    {
        uint8_t mask = 1u << i;
        if ((stream_ready & mask) != 0 && !dma_channel_is_busy(stream_channels[i]))
        {
            memcpy(data, stream_buffers[i], PLATFORM_STREAM_BYTES);
            *index = stream_sequence[i];
            stream_ready &= (uint8_t)~mask;
            restore_interrupts(interrupts);
            return true;
        }
    }
    restore_interrupts(interrupts);
    return false;
}

uint32_t platform_stream_overruns(void)
{
    return stream_overruns;
}

void platform_write(const void *data, uint32_t bytes)
{
    stdio_put_string((const char *)data, (int)bytes, false, false);
}

bool platform_tone_set(uint32_t freq_hz)
{
    uint slice = pwm_gpio_to_slice_num(TONE_PIN);
    if (freq_hz == 0)
    {
        pwm_set_enabled(slice, false);
        gpio_set_function(TONE_PIN, GPIO_FUNC_SIO);
        gpio_put(TONE_PIN, false);
        gpio_set_dir(TONE_PIN, GPIO_OUT);
        return true;
    }
    if (freq_hz < 20 || freq_hz > 20000)
    {
        return false;
    }

    uint32_t steps = (1000000u + freq_hz / 2u) / freq_hz;
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, (float)clock_get_hz(clk_sys) / 1000000.0f);
    pwm_config_set_wrap(&config, (uint16_t)(steps - 1u));
    pwm_init(slice, &config, false);
    pwm_set_gpio_level(TONE_PIN, (uint16_t)(steps / 2u));
    gpio_set_function(TONE_PIN, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);
    return true;
}

bool platform_watchdog_enable(uint32_t timeout_ms)
{
    if (timeout_ms == 0 || timeout_ms > WATCHDOG_MAX_MS)
    {
        return false;
    }
    watchdog_enable(timeout_ms, true);
    watchdog_active = true;
    return true;
}

void platform_watchdog_feed(void)
{
    if (watchdog_active)
    {
        watchdog_update();
    }
}

bool platform_watchdog_active(void)
{
    return watchdog_active;
}

bool platform_watchdog_caused_reset(uint32_t *restarts)
{
    *restarts = watchdog_restarts;
    return watchdog_reset;
}
