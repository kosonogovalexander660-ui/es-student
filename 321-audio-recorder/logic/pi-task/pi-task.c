#include "pi-task/pi-task.h"

#include "systime/systime.h"

// 64 члена по ~4,7 мкс дают около 300 мкс на порцию при 125 МГц.
#define PI_TERMS_PER_CALL 64u

static pi_result_t result;
static uint32_t total_terms;
static uint32_t term_index;
static uint64_t started_us;
static double sum;

bool pi_task_start(uint32_t terms)
{
    if (terms == 0 || result.state == PI_RUNNING)
    {
        return false;
    }
    result = (pi_result_t){ .state = PI_RUNNING };
    total_terms = terms;
    term_index = 0;
    sum = 0.0;
    started_us = systime_us();
    return true;
}

void pi_task_handle(void)
{
    if (result.state != PI_RUNNING)
    {
        return;
    }
    uint32_t remaining = total_terms - term_index;
    uint32_t count = remaining < PI_TERMS_PER_CALL ? remaining : PI_TERMS_PER_CALL;
    uint32_t end = term_index + count;
    while (term_index < end)
    {
        double term = 1.0 / (2.0 * term_index + 1.0);
        sum += term_index & 1u ? -term : term;
        ++term_index;
    }
    if (term_index == total_terms)
    {
        result.value = 4.0 * sum;
        result.elapsed_ms = (systime_us() - started_us) / 1000u;
        result.state = PI_READY;
    }
}

pi_result_t pi_task_get_result(void)
{
    return result;
}
