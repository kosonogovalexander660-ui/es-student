#include "led.h"
#include "hardware/gpio.h"

static const uint LED_PIN = 25;
static bool led_state;

void led_init(void)
{
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    led_set(false);
}

void led_set(bool on)
{
    gpio_put(LED_PIN, on);
    led_state = on;
}

void led_toggle(void)
{
    led_set(!led_state);
}

bool led_is_on(void)
{
    return led_state;
}

uint led_pin(void)
{
    return LED_PIN;
}
