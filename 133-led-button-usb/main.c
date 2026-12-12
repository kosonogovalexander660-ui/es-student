#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"

static const uint LED_PIN = 25;
static const uint BUTTON_PIN = 15;
static const uint DEBOUNCE_MS = 2;

static bool get_button_debounce(uint pin)
{
    static bool stable = true;
    static bool candidate = true;
    static uint64_t changed_at;

    bool raw = gpio_get(pin);
    uint64_t now = time_us_64();
    if (raw != candidate)
    {
        candidate = raw;
        changed_at = now;
    }
    else if (now - changed_at >= DEBOUNCE_MS * 1000u)
    {
        stable = candidate;
    }
    return stable;
}

static void set_led(bool on)
{
    gpio_put(LED_PIN, on);
    printf("led %s\n", on ? "on" : "off");
}

static bool handle_command(int command, bool led)
{
    if (command == 'e')
    {
        led = true;
        set_led(led);
    }
    else if (command == 'd')
    {
        led = false;
        set_led(led);
    }
    else
    {
        printf("unknown command: %c\n", command);
    }
    return led;
}

int main(void)
{
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_put(LED_PIN, false);
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    stdio_init_all();

    bool led = false;
    bool previous = true;

    while (true)
    {
        bool current = get_button_debounce(BUTTON_PIN);
        if (previous && !current)
        {
            led = !led;
            set_led(led);
        }
        previous = current;

        int command = getchar_timeout_us(0);
        if (command == PICO_ERROR_TIMEOUT)
        {
            continue;
        }
        led = handle_command(command, led);
    }
}
