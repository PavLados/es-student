#include "profiling/profiling.h"
#include "pico/stdlib.h"

typedef struct
{
    const char *name;
    uint32_t start_us;
    uint32_t count;
    uint32_t sum_us;
    uint32_t max_us;
} stopwatch_t;

static stopwatch_t stopwatches[PROFILING_MAX_STOPWATCHES];

void profiling_stopwatch_init(uint32_t id, const char *name)
{
    if (id < PROFILING_MAX_STOPWATCHES)
    {
        stopwatches[id] = (stopwatch_t){ .name = name };
    }
}

#if PROFILING_ENABLED
void profiling_start(uint32_t id)
{
    if (id < PROFILING_MAX_STOPWATCHES)
    {
        stopwatches[id].start_us = time_us_32();
    }
}

void profiling_stop(uint32_t id)
{
    if (id >= PROFILING_MAX_STOPWATCHES)
    {
        return;
    }

    stopwatch_t *watch = &stopwatches[id];
    uint32_t elapsed_us = time_us_32() - watch->start_us;
    watch->count++;
    watch->sum_us += elapsed_us;
    if (elapsed_us > watch->max_us)
    {
        watch->max_us = elapsed_us;
    }
}
#endif

bool profiling_get(uint32_t id, profiling_result_t *result)
{
    if (id >= PROFILING_MAX_STOPWATCHES || stopwatches[id].name == NULL)
    {
        return false;
    }

    const stopwatch_t *watch = &stopwatches[id];
    result->name = watch->name;
    result->count = watch->count;
    result->mean_us = watch->count ? (float)watch->sum_us / watch->count : 0;
    result->max_us = watch->max_us;
    return true;
}

void profiling_reset(void)
{
    for (uint32_t i = 0; i < PROFILING_MAX_STOPWATCHES; i++)
    {
        stopwatches[i].count = 0;
        stopwatches[i].sum_us = 0;
        stopwatches[i].max_us = 0;
    }
}
