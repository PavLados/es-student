#include "button-task/button-task.h"
#include "platform/platform.h"
#include "systime/systime.h"

#include <stddef.h>

#define DEBOUNCE_US 20000

typedef enum
{
    BUTTON_RELEASED,
    BUTTON_PRESSING,
    BUTTON_PRESSED,
    BUTTON_RELEASING,
} button_state_t;

static button_state_t button_state;
static uint64_t changed_us;
static uint32_t press_count;
static button_task_callback_t press_callback;

void button_task_init(button_task_callback_t on_press)
{
    press_callback = on_press;
    button_state = BUTTON_RELEASED;
    press_count = 0;
}

void button_task_handle(void)
{
    bool pressed = platform_button_read();
    uint64_t now_us = systime_us();

    switch (button_state)
    {
    case BUTTON_RELEASED:
        if (pressed)
        {
            changed_us = now_us;
            button_state = BUTTON_PRESSING;
        }
        break;
    case BUTTON_PRESSING:
        if (!pressed)
        {
            button_state = BUTTON_RELEASED;
        }
        else if (now_us - changed_us >= DEBOUNCE_US)
        {
            button_state = BUTTON_PRESSED;
            press_count++;
            if (press_callback != NULL)
            {
                press_callback();
            }
        }
        break;
    case BUTTON_PRESSED:
        if (!pressed)
        {
            changed_us = now_us;
            button_state = BUTTON_RELEASING;
        }
        break;
    case BUTTON_RELEASING:
        if (pressed)
        {
            button_state = BUTTON_PRESSED;
        }
        else if (now_us - changed_us >= DEBOUNCE_US)
        {
            button_state = BUTTON_RELEASED;
        }
        break;
    }
}

bool button_task_is_pressed(void)
{
    return button_state == BUTTON_PRESSED || button_state == BUTTON_RELEASING;
}

uint32_t button_task_get_press_count(void)
{
    return press_count;
}
