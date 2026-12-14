#include "pi-task/pi-task.h"
#include "systime/systime.h"

// 80 членов по 4,7 мкс занимают около 376 мкс из 500 мкс.
#define PI_TERMS_PER_CALL 80

static pi_state_t pi_state = PI_NOT_STARTED;
static uint32_t pi_terms;
static uint32_t pi_k;
static double sum;
static double sign;
static uint64_t start_us;
static uint64_t end_us;

bool pi_task_start(uint32_t terms)
{
    if (pi_state == PI_RUNNING || terms == 0)
    {
        return false;
    }

    pi_terms = terms;
    pi_k = 0;
    sum = 0.0;
    sign = 1.0;
    start_us = systime_us();
    pi_state = PI_RUNNING;
    return true;
}

void pi_task_handle(void)
{
    if (pi_state != PI_RUNNING)
    {
        return;
    }

    for (uint32_t i = 0; i < PI_TERMS_PER_CALL && pi_k < pi_terms; i++, pi_k++)
    {
        sum += sign / (2.0 * pi_k + 1.0);
        sign = -sign;
    }

    if (pi_k == pi_terms)
    {
        end_us = systime_us();
        pi_state = PI_READY;
    }
}

pi_state_t pi_task_get_result(double *result, uint64_t *elapsed_ms)
{
    if (pi_state == PI_READY)
    {
        *result = 4.0 * sum;
        *elapsed_ms = (end_us - start_us) / 1000;
    }
    return pi_state;
}
