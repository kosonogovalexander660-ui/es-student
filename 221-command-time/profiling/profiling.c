#include "profiling.h"

#include "pico/time.h"

// N = 2^19 итераций. При 2 мкс на проход: 524288 * 2 мкс ≈ 1,05 с.
#define AVG_SHIFT 19
#define FRACTION_SHIFT 8

static uint32_t last_us;
static uint32_t max_us;
static uint64_t average_sum;

void profiling_init(void)
{
    last_us = time_us_32();
    average_sum = 0;
    max_us = 0;
}

void profiling_iteration(void)
{
    uint32_t now = time_us_32();
    uint32_t elapsed = now - last_us;
    last_us = now;
    if (elapsed > max_us)
    {
        max_us = elapsed;
    }
    average_sum -= average_sum >> AVG_SHIFT;
    average_sum += (uint64_t)elapsed << FRACTION_SHIFT;
}

float profiling_avg_us(void)
{
    return (float)(average_sum >> AVG_SHIFT) / (1u << FRACTION_SHIFT);
}

uint32_t profiling_max_us(void)
{
    return max_us;
}

void profiling_reset_max(void)
{
    max_us = 0;
}
