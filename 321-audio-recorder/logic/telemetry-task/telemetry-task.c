#include "telemetry-task/telemetry-task.h"
#include "platform/platform.h"
#include "systime/systime.h"

#include <stddef.h>

static telemetry_state_t state;
static telemetry_task_callback_t record_callback;
static uint64_t period_us;
static uint64_t last_us;

void telemetry_task_init(telemetry_task_callback_t on_record)
{
    record_callback = on_record;
    state = TELEMETRY_STATE_IDLE;
}

bool telemetry_task_start(uint32_t period_ms)
{
    if (period_ms < 10)
    {
        return false;
    }

    period_us = (uint64_t)period_ms * 1000;
    last_us = systime_us() - period_us;
    state = TELEMETRY_STATE_RUN;
    return true;
}

void telemetry_task_stop(void)
{
    state = TELEMETRY_STATE_IDLE;
}

void telemetry_task_handle(void)
{
    switch (state)
    {
    case TELEMETRY_STATE_IDLE:
        break;
    case TELEMETRY_STATE_RUN:
        if (systime_period_elapsed(&last_us, period_us) && record_callback != NULL)
        {
            telemetry_record_t record;
            record.time_us = systime_us();
            record.voltage_v = platform_voltage_read();
            record.temp_c = platform_temp_read();
            record_callback(&record);
        }
        break;
    }
}

telemetry_state_t telemetry_task_get_state(void)
{
    return state;
}

uint32_t telemetry_task_get_period_ms(void)
{
    return period_us / 1000;
}
