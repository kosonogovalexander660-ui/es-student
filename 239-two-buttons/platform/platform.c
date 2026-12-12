#include "platform/platform.h"

#include "pico/stdlib.h"

static const uint LED_PIN = 25;
static const uint BUTTON_PIN = 15;
static const uint BUTTON2_PIN = 14;

void platform_init(void)
{
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    gpio_init(BUTTON2_PIN);
    gpio_set_dir(BUTTON2_PIN, GPIO_IN);
    gpio_pull_up(BUTTON2_PIN);
    stdio_init_all();
}

void platform_led_set(bool on)
{
    gpio_put(LED_PIN, on);
}

bool platform_button_read(unsigned number)
{
    return !gpio_get(number == 0 ? BUTTON_PIN : BUTTON2_PIN);
}
