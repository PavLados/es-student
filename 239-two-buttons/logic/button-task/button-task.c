#include "button-task/button-task.h"
#include "platform/platform.h"
#include "systime/systime.h"

#include <stddef.h>

#define DEBOUNCE_US 20000
#define LONG_PRESS_US 1000000

typedef enum
{
    BUTTON_RELEASED,
    BUTTON_PRESSING,
    BUTTON_PRESSED,
    BUTTON_RELEASING,
} button_state_t;

typedef struct
{
    button_state_t state;
    uint64_t changed_us;
    uint64_t pressed_us;
    bool long_press_sent;
    uint32_t press_count;
    button_task_callback_t on_press;
    button_task_callback_t on_long_press;
} button_t;

static button_t buttons[PLATFORM_BUTTON_COUNT];

void button_task_init(platform_button_t id, button_task_callback_t on_press,
                      button_task_callback_t on_long_press)
{
    buttons[id] = (button_t){
        .state = BUTTON_RELEASED,
        .on_press = on_press,
        .on_long_press = on_long_press,
    };
}

static void handle_button(button_t *button, bool pressed, uint64_t now_us)
{
    switch (button->state)
    {
    case BUTTON_RELEASED:
        if (pressed)
        {
            button->changed_us = now_us;
            button->state = BUTTON_PRESSING;
        }
        break;
    case BUTTON_PRESSING:
        if (!pressed)
        {
            button->state = BUTTON_RELEASED;
        }
        else if (now_us - button->changed_us >= DEBOUNCE_US)
        {
            button->state = BUTTON_PRESSED;
            button->pressed_us = now_us;
            button->long_press_sent = false;
            button->press_count++;
            if (button->on_long_press == NULL && button->on_press != NULL)
            {
                button->on_press();
            }
        }
        break;
    case BUTTON_PRESSED:
        if (!pressed)
        {
            button->changed_us = now_us;
            button->state = BUTTON_RELEASING;
        }
        else if (button->on_long_press != NULL && !button->long_press_sent &&
                 now_us - button->pressed_us >= LONG_PRESS_US)
        {
            button->long_press_sent = true;
            button->on_long_press();
        }
        break;
    case BUTTON_RELEASING:
        if (pressed)
        {
            button->state = BUTTON_PRESSED;
        }
        else if (now_us - button->changed_us >= DEBOUNCE_US)
        {
            button->state = BUTTON_RELEASED;
            if (button->on_long_press != NULL && !button->long_press_sent && button->on_press != NULL)
            {
                button->on_press();
            }
        }
        break;
    }
}

void button_task_handle(void)
{
    uint64_t now_us = systime_us();
    for (unsigned i = 0; i < PLATFORM_BUTTON_COUNT; i++)
    {
        handle_button(&buttons[i], platform_button_read(i), now_us);
    }
}

bool button_task_is_pressed(platform_button_t id)
{
    button_state_t state = buttons[id].state;
    return state == BUTTON_PRESSED || state == BUTTON_RELEASING;
}

uint32_t button_task_get_press_count(platform_button_t id)
{
    return buttons[id].press_count;
}
