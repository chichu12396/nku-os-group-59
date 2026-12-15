#include <ulib.h>
#include <stdio.h>
#include <sched_bench.h>

#define WORK_LOOPS 200000U

struct job
{
    uint32_t work;
    uint32_t priority;
    uint32_t delay_ms;
    uint32_t yield_every;
};

struct testcase
{
    const char *name;
    unsigned int n;
    struct job jobs[5];
};

static const struct testcase cases[] = {
    {
        "equal", 5,
        {
            {24, 1, 0, 0},
            {24, 1, 0, 0},
            {24, 1, 0, 0},
            {24, 1, 0, 0},
            {24, 1, 0, 0},
        }
    },
    {
        "long_first", 5,
        {
            {96, 1, 0, 0},
            {8, 1, 0, 0},
            {16, 1, 0, 0},
            {24, 1, 0, 0},
            {32, 1, 0, 0},
        }
    },
    {
        "priority", 5,
        {
            {32, 1, 0, 0},
            {32, 5, 0, 0},
            {32, 2, 0, 0},
            {32, 4, 0, 0},
            {32, 3, 0, 0},
        }
    },
    {
        "late_short", 5,
        {
            {128, 1, 0, 0},
            {8, 5, 50, 0},
            {8, 4, 80, 0},
            {8, 3, 110, 0},
            {8, 2, 140, 0},
        }
    },
    {
        "yield_mix", 5,
        {
            {48, 1, 0, 1},
            {48, 1, 0, 2},
            {48, 1, 0, 4},
            {48, 1, 0, 0},
            {48, 1, 0, 0},
        }
    },
    {
        "idle_gap", 3,
        {
            {8, 1, 0, 0},
            {8, 1, 300, 0},
            {8, 1, 600, 0},
        }
    },
};

static volatile uint32_t sink;

static void worker(const struct job *j)
{
    for (uint32_t unit = 0; unit < j->work; unit++)
    {
        for (uint32_t k = 0; k < WORK_LOOPS; k++)
            sink = sink * 1664525U + 1013904223U;

        uint32_t finished = unit + 1;

        if (j->yield_every &&
            finished < j->work &&
            finished % j->yield_every == 0)
        {
            uint32_t remaining = j->work - finished;

            uint32_t next_burst =
                remaining < j->yield_every
                    ? remaining
                    : j->yield_every;

            assert(bench_call(BENCH_YIELD,
                              next_burst, 0, 0, 0) == 0);
        }
    }

    exit(0);
}

static int run_case(unsigned int id)
{
    const struct testcase *tc = &cases[id];

    int pids[5];
    int created = 0;

    assert(bench_call(BENCH_BEGIN, id, 0, 0, 0) == 0);

    for (unsigned int i = 0; i < tc->n; i++)
    {
        const struct job *j = &tc->jobs[i];

        assert(bench_call(BENCH_CONFIG,
                          j->work,
                          j->priority,
                          j->delay_ms,
                          j->yield_every) == 0);

        int pid = fork();

        if (pid == 0)
            worker(j);

        if (pid < 0)
            break;

        pids[created++] = pid;
    }

    if (created != 0)
        assert(bench_call(BENCH_RUN, 0, 0, 0, 0) == 0);

    struct bench_report r;

    if (created == (int)tc->n)
    {
        assert(bench_call(BENCH_REPORT,
                          (uintptr_t)&r,
                          sizeof(r), 0, 0) == 0);
    }

    for (int i = 0; i < created; i++)
    {
        int status;

        assert(waitpid(pids[i], &status) == 0 && status == 0);
    }

    assert(bench_call(BENCH_END, 0, 0, 0, 0) == 0);

    if (created != (int)tc->n)
    {
        cprintf("BENCH_ERROR,fork_failed,case=%u\n", id);
        return -1;
    }

    cprintf("BENCH_CASE,%u,%s\n", id, tc->name);

    cprintf("BENCH_SUM,%s,%u,%u,%llu,%llu,%llu,%llu\n",
            r.policy,
            r.case_id,
            r.task_count,
            r.timebase_hz,
            r.start,
            r.end,
            r.switches);

    for (unsigned int i = 0; i < r.task_count; i++)
    {
        struct bench_task_result *t = &r.tasks[i];

        cprintf(
            "BENCH_JOB,%s,%u,%u,%d,%u,%u,%u,%u,"
            "%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
            r.policy,
            id,
            i,
            t->pid,
            t->work,
            t->priority,
            t->delay_ms,
            t->yield_every,
            t->arrival,
            t->first_run,
            t->finish,
            t->cpu,
            t->ready_wait,
            t->dispatches,
            t->switches);
    }

    return 0;
}

int main(void)
{
    for (unsigned int i = 0;
         i < sizeof(cases) / sizeof(cases[0]);
         i++)
    {
        if (run_case(i) != 0)
            return 1;
    }

    return 0;
}