#include "pico/stdlib.h"
#include "hardware/gpio.h"

#include "device.h"
#include "led.h"
#include "log.h"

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

static void handle_command(int command)
{
    if (command == 'e')
    {
        led_set(true);
        LOG_INF("led %s\n", led_is_on() ? "on" : "off");
    }
    else if (command == 'd')
    {
        led_set(false);
        LOG_INF("led %s\n", led_is_on() ? "on" : "off");
    }
    else if (command == 'v')
    {
        log_version();
    }
    else if (command == 'i')
    {
        device_info();
    }
    else
    {
        LOG_ERR("unknown command: %c\n", command);
    }
}

int main(void)
{
    led_init();
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    stdio_init_all();

    bool previous = true;
    while (true)
    {
        bool current = get_button_debounce(BUTTON_PIN);
        if (previous && !current)
        {
            led_toggle();
            LOG_INF("led %s\n", led_is_on() ? "on" : "off");
        }
        previous = current;

        int command = getchar_timeout_us(0);
        if (command == PICO_ERROR_TIMEOUT)
        {
            continue;
        }
        LOG_DBG("got %c\n", command);
        handle_command(command);
    }
}
