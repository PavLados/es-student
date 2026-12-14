#include "edge-task/edge-task.h"
#include "systime/systime.h"

#include <stddef.h>

#define EMPTY_V 0.05f
#define RISE_V 2.0f
#define FULL_V 3.2f
#define FALL_V 1.3f
#define TIMEOUT_US 2000000

typedef enum
{
    IDLE,
    DISCHARGE,
    RISE,
    CHARGE,
    FALL,
} edge_state_t;

static edge_state_t state;
static platform_line_mode_t line_mode;
static edge_task_callback_t callback;
static uint64_t phase_start_us;
static uint32_t rise_us;

static void enter(edge_state_t next, bool high)
{
    platform_line_set(line_mode, high);
    phase_start_us = systime_us();
    state = next;
}

static void finish(bool ok, uint32_t fall_us)
{
    if (!ok)
    {
        platform_line_set(line_mode, false);
    }
    state = IDLE;
    callback(line_mode, ok, rise_us, fall_us);
}

bool edge_task_start(platform_line_mode_t mode, edge_task_callback_t on_done)
{
    if (state != IDLE || on_done == NULL)
    {
        return false;
    }
    line_mode = mode;
    callback = on_done;
    rise_us = 0;
    enter(DISCHARGE, false);
    return true;
}

bool edge_task_busy(void)
{
    return state != IDLE;
}

void edge_task_handle(void)
{
    if (state == IDLE)
    {
        return;
    }
    uint64_t elapsed_us = systime_us() - phase_start_us;
    if (elapsed_us > TIMEOUT_US)
    {
        finish(false, 0);
        return;
    }

    float voltage = platform_voltage_read();
    switch (state)
    {
    case DISCHARGE:
        if (voltage < EMPTY_V)
        {
            enter(RISE, true);
        }
        break;
    case RISE:
        if (voltage > RISE_V)
        {
            rise_us = (uint32_t)elapsed_us;
            enter(CHARGE, true);
        }
        break;
    case CHARGE:
        if (voltage > FULL_V)
        {
            enter(FALL, false);
        }
        break;
    case FALL:
        if (voltage < FALL_V)
        {
            finish(true, (uint32_t)elapsed_us);
        }
        break;
    case IDLE:
        break;
    }
}
