#include "profiling/profiling.h"

#include <stddef.h>
#include "pico/time.h"

#if PROFILING_ENABLED
#define STOPWATCH_COUNT 8

typedef struct {
    const char *name;
    uint32_t started;
    uint32_t max_us;
    uint64_t total_us;
    uint64_t count;
    bool running;
} stopwatch_t;

static stopwatch_t stopwatches[STOPWATCH_COUNT];

void profiling_stopwatch_init(unsigned number, const char *name)
{
    if (number < STOPWATCH_COUNT)
    {
        stopwatches[number] = (stopwatch_t){ .name = name };
    }
}

void profiling_start(unsigned number)
{
    if (number < STOPWATCH_COUNT && stopwatches[number].name != NULL)
    {
        stopwatches[number].started = time_us_32();
        stopwatches[number].running = true;
    }
}

void profiling_stop(unsigned number)
{
    if (number >= STOPWATCH_COUNT || !stopwatches[number].running)
    {
        return;
    }
    stopwatch_t *watch = &stopwatches[number];
    uint32_t elapsed = time_us_32() - watch->started;
    watch->running = false;
    ++watch->count;
    watch->total_us += elapsed;
    if (elapsed > watch->max_us)
    {
        watch->max_us = elapsed;
    }
}

bool profiling_get(unsigned number, profiling_result_t *result)
{
    if (number >= STOPWATCH_COUNT || stopwatches[number].name == NULL)
    {
        return false;
    }

    const stopwatch_t *watch = &stopwatches[number];
    *result = (profiling_result_t){
        .name = watch->name,
        .count = watch->count,
        .mean_us = watch->count ? (double)watch->total_us / (double)watch->count : 0.0,
        .max_us = watch->max_us,
    };
    return true;
}

void profiling_reset(void)
{
    for (unsigned i = 0; i < STOPWATCH_COUNT; ++i)
    {
        profiling_stopwatch_init(i, stopwatches[i].name);
    }
}
#endif
