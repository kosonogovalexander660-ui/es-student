#pragma once

#include <stdbool.h>

void platform_init(void);
void platform_led_set(bool on);
bool platform_button_read(void);

float platform_voltage_read(void);
float platform_temp_read(void);
void platform_charge_set(bool on);
#include <stdint.h>

#define PLATFORM_CAPTURE_MAX 2000u
#define PLATFORM_BLOCK_MAX 8192u
#define PLATFORM_SAMPLE_RATE_HZ 44100u
#define PLATFORM_STREAM_BYTES 1024u

typedef struct {
    const uint16_t *samples;
    const uint32_t *times_us;
    uint32_t count;
    uint32_t period_us;
    uint32_t handler_us;
} platform_capture_t;

typedef struct {
    const uint16_t *samples;
    uint32_t count;
    uint32_t elapsed_us;
} platform_block_t;

bool platform_blink_start(uint32_t period_ms);
uint32_t platform_blink_stop(void);
bool platform_adc_busy(void);
bool platform_capture_start(uint32_t count, uint32_t period_us);
bool platform_capture_done(void);
void platform_capture_get(platform_capture_t *capture);
bool platform_block_start(uint32_t count);
bool platform_block_done(void);
void platform_block_get(platform_block_t *block);
bool platform_stream_start(uint8_t bits);
void platform_stream_stop(void);
bool platform_stream_read(void *data, uint16_t *index);
uint32_t platform_stream_overruns(void);
void platform_write(const void *data, uint32_t bytes);
bool platform_tone_set(uint32_t freq_hz);
bool platform_watchdog_enable(uint32_t timeout_ms);
void platform_watchdog_feed(void);
bool platform_watchdog_caused_reset(uint32_t *restarts);
bool platform_watchdog_active(void);
