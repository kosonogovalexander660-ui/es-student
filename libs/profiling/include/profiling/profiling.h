#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifndef PROFILING_ENABLED
#define PROFILING_ENABLED 1
#endif

typedef struct {
    const char *name;
    uint64_t count;
    double mean_us;
    uint32_t max_us;
} profiling_result_t;

#if PROFILING_ENABLED
void profiling_stopwatch_init(unsigned number, const char *name);
void profiling_start(unsigned number);
void profiling_stop(unsigned number);
bool profiling_get(unsigned number, profiling_result_t *result);
void profiling_reset(void);
#else
static inline void profiling_stopwatch_init(unsigned number, const char *name) { (void)number; (void)name; }
#define profiling_start(number) ((void)(number))
#define profiling_stop(number) ((void)(number))
static inline bool profiling_get(unsigned number, profiling_result_t *result) { (void)number; (void)result; return false; }
static inline void profiling_reset(void) {}
#endif
