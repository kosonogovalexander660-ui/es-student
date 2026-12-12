#include "telemetry-task/telemetry-task.h"

#include "platform/platform.h"
#include "systime/systime.h"

static telemetry_task_callback_t callback;
static telemetry_state_t state;
static uint32_t period_ms;
static uint64_t last_us;
static bool first_sample;

void telemetry_task_init(telemetry_task_callback_t on_record)
{
    callback = on_record;
    state = TELEMETRY_STATE_IDLE;
}

bool telemetry_task_start(uint32_t new_period_ms)
{
    if (new_period_ms < 10)
    {
        return false;
    }
    period_ms = new_period_ms;
    first_sample = true;
    state = TELEMETRY_STATE_RUN;
    return true;
}

void telemetry_task_stop(void)
{
    state = TELEMETRY_STATE_IDLE;
}

telemetry_state_t telemetry_task_get_state(void)
{
    return state;
}

uint32_t telemetry_task_get_period_ms(void)
{
    return period_ms;
}

void telemetry_task_handle(void)
{
    switch (state)
    {
        case TELEMETRY_STATE_IDLE:
            return;
        case TELEMETRY_STATE_RUN:
            if (first_sample)
            {
                last_us = systime_us();
                first_sample = false;
            }
            else if (!systime_period_elapsed(&last_us, (uint64_t)period_ms * 1000u))
            {
                return;
            }
            telemetry_record_t record = {
                .time_us = systime_us(),
                .voltage_v = platform_voltage_read(),
                .temp_c = platform_temp_read(),
            };
            callback(&record);
            break;
    }
}
