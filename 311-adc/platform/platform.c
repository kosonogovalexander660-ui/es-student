#include "platform/platform.h"

#include "pico/stdlib.h"
#include "hardware/adc.h"

static const uint LED_PIN = 25;
static const uint BUTTON_PIN = 15;

static const uint ADC_PIN = 26;
static const uint ADC_CHANNEL = 0;
static const uint TEMP_CHANNEL = 4;
static const uint CHARGE_PIN = 22;
static const float ADC_VOLTS_PER_CODE = 3.3f / 4096.0f;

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
    stdio_init_all();
}

void platform_led_set(bool on)
{
    gpio_put(LED_PIN, on);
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
