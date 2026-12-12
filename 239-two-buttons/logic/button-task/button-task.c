#include "button-task/button-task.h"

#include "platform/platform.h"
#include "systime/systime.h"

static const uint32_t BUTTON_DEBOUNCE_MS = 20;
static const uint32_t BUTTON_LONG_PRESS_MS = 1000;

typedef enum {
    RELEASED,
    PRESS_PENDING,
    PRESSED,
    RELEASE_PENDING,
} button_state_t;

typedef struct {
    button_state_t state;
    uint64_t changed_ms;
    uint64_t pressed_ms;
    uint32_t press_count;
    bool long_sent;
    button_task_callback_t on_press;
    button_task_callback_t on_long_press;
} button_t;

static button_t buttons[2];

void button_task_init(unsigned number, button_task_callback_t on_press, button_task_callback_t on_long_press)
{
    buttons[number] = (button_t){ .on_press = on_press, .on_long_press = on_long_press };
}

static void update_button(button_t *button, bool pressed, uint64_t now_ms)
{
    switch (button->state)
    {
        case RELEASED:
            if (pressed)
            {
                button->changed_ms = now_ms;
                button->state = PRESS_PENDING;
            }
            break;
        case PRESS_PENDING:
            if (!pressed)
            {
                button->state = RELEASED;
            }
            else if (now_ms - button->changed_ms >= BUTTON_DEBOUNCE_MS)
            {
                button->state = PRESSED;
                button->pressed_ms = now_ms;
                button->long_sent = false;
                ++button->press_count;
                if (!button->on_long_press && button->on_press)
                {
                    button->on_press();
                }
            }
            break;
        case PRESSED:
            if (!pressed)
            {
                button->changed_ms = now_ms;
                button->state = RELEASE_PENDING;
            }
            else if (button->on_long_press && !button->long_sent &&
                     now_ms - button->pressed_ms >= BUTTON_LONG_PRESS_MS)
            {
                button->long_sent = true;
                button->on_long_press();
            }
            break;
        case RELEASE_PENDING:
            if (pressed)
            {
                button->state = PRESSED;
            }
            else if (now_ms - button->changed_ms >= BUTTON_DEBOUNCE_MS)
            {
                button->state = RELEASED;
                if (button->on_long_press && !button->long_sent && button->on_press)
                {
                    button->on_press();
                }
            }
            break;
    }
}

void button_task_handle(void)
{
    uint64_t now_ms = systime_ms();
    for (unsigned number = 0; number < sizeof(buttons) / sizeof(buttons[0]); ++number)
    {
        update_button(&buttons[number], platform_button_read(number), now_ms);
    }
}

bool button_task_is_pressed(unsigned number)
{
    return buttons[number].state == PRESSED || buttons[number].state == RELEASE_PENDING;
}

uint32_t button_task_get_press_count(unsigned number)
{
    return buttons[number].press_count;
}
