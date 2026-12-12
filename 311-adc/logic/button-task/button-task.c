#include "button-task/button-task.h"

#include "platform/platform.h"
#include "systime/systime.h"

static const uint32_t BUTTON_DEBOUNCE_US = 20000;

typedef enum {
    RELEASED,
    PRESS_PENDING,
    PRESSED,
    RELEASE_PENDING,
} button_state_t;

static button_state_t state;
static uint64_t changed_us;
static uint32_t press_count;
static button_task_callback_t callback;

void button_task_init(button_task_callback_t on_press)
{
    callback = on_press;
    state = RELEASED;
    press_count = 0;
}

void button_task_handle(void)
{
    bool pressed = platform_button_read();
    uint64_t now_us = systime_us();

    switch (state)
    {
        case RELEASED:
            if (pressed)
            {
                changed_us = now_us;
                state = PRESS_PENDING;
            }
            break;
        case PRESS_PENDING:
            if (!pressed)
            {
                state = RELEASED;
            }
            else if (now_us - changed_us >= BUTTON_DEBOUNCE_US)
            {
                state = PRESSED;
                ++press_count;
                if (callback)
                {
                    callback();
                }
            }
            break;
        case PRESSED:
            if (!pressed)
            {
                changed_us = now_us;
                state = RELEASE_PENDING;
            }
            break;
        case RELEASE_PENDING:
            if (pressed)
            {
                state = PRESSED;
            }
            else if (now_us - changed_us >= BUTTON_DEBOUNCE_US)
            {
                state = RELEASED;
            }
            break;
    }
}

bool button_task_is_pressed(void)
{
    return state == PRESSED || state == RELEASE_PENDING;
}

uint32_t button_task_get_press_count(void)
{
    return press_count;
}
