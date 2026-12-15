#ifndef __LIBS_SCHED_BENCH_H__
#define __LIBS_SCHED_BENCH_H__

#include <defs.h>

#define BENCH_MAX_TASKS 8

/* QEMU virt timebase: 10 MHz. */
#define BENCH_TIMEBASE_HZ 10000000ULL

enum
{
    BENCH_BEGIN = 1,
    BENCH_CONFIG,
    BENCH_RUN,
    BENCH_REPORT,
    BENCH_END,
    BENCH_YIELD
};

struct bench_task_result
{
    int pid;
    uint32_t work, priority, delay_ms, yield_every;
    uint64_t arrival, first_run, finish;
    uint64_t cpu, ready_wait, dispatches, switches;
};

struct bench_report
{
    char policy[32];
    uint32_t case_id, task_count;
    uint64_t timebase_hz, start, end, switches;
    struct bench_task_result tasks[BENCH_MAX_TASKS];
};

/* a0 = syscall number, a1..a5 = arguments. */
int bench_call(uint64_t op, uint64_t a, uint64_t b,
               uint64_t c, uint64_t d);

#endif