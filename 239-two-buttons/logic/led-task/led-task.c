#include "led-task/led-task.h"

#include "platform/platform.h"
#include "systime/systime.h"

static led_state_t state;
static uint32_t period_ms;
static uint64_t last_us;
static bool output_on;

void led_task_init(void)
{
    period_ms = 1000;
    led_task_set_state(LED_STATE_BLINK);
}

void led_task_handle(void)
{
    switch (state)
    {
        case LED_STATE_OFF:
        case LED_STATE_ON:
            break;
        case LED_STATE_BLINK:
            if (systime_period_elapsed(&last_us, (uint64_t)period_ms * 500u))
            {
                output_on = !output_on;
                platform_led_set(output_on);
            }
            break;
    }
}

void led_task_set_state(led_state_t next)
{
    state = next;
    last_us = systime_us();
    switch (state)
    {
        case LED_STATE_OFF:
            output_on = false;
            platform_led_set(false);
            break;
        case LED_STATE_ON:
        case LED_STATE_BLINK:
            output_on = true;
            platform_led_set(true);
            break;
    }
}

led_state_t led_task_get_state(void)
{
    return state;
}

bool led_task_set_period_ms(uint32_t new_period_ms)
{
    if (new_period_ms == 0)
    {
        return false;
    }
    period_ms = new_period_ms;
    last_us = systime_us();
    return true;
}

uint32_t led_task_get_period_ms(void)
{
    return period_ms;
}

void led_task_next_state(void)
{
    led_task_set_state(state == LED_STATE_BLINK ? LED_STATE_OFF : state + 1);
}

void led_task_next_period(void)
{
    switch (period_ms)
    {
        case 250:
            led_task_set_period_ms(500);
            break;
        case 500:
            led_task_set_period_ms(1000);
            break;
        default:
            led_task_set_period_ms(250);
            break;
    }
}

void led_task_blink(void)
{
    led_task_set_state(LED_STATE_BLINK);
}
