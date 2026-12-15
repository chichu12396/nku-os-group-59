#include <sched_bench_kern.h>
#include <proc.h>
#include <sched.h>
#include <sync.h>
#include <string.h>
#include <vmm.h>
#include <error.h>
#include <assert.h>

#define WT_BENCH (WT_INTERRUPTED | 2)

struct task_state
{
    struct proc_struct *proc;
    uint64_t release_at, ready_at, run_at;
    bool released, queued, running, done;
};

static struct bench_report report;
static struct task_state states[BENCH_MAX_TASKS];

static struct proc_struct *owner;
static char policy_name[32];

static bool measuring, armed;
static uint32_t completed;

static uint32_t config_work;
static uint32_t config_priority;
static uint32_t config_delay;
static uint32_t config_yield;

static uint64_t now(void)
{
    uint64_t value;

    asm volatile("rdtime %0" : "=r"(value));

    return value;
}

void sched_bench_init(const char *policy)
{
    memset(policy_name, 0, sizeof(policy_name));
    strncpy(policy_name, policy, sizeof(policy_name) - 1);
}

static int slot(struct proc_struct *proc)
{
    if (proc == NULL)
        return -1;

    int i = proc->sched_bench_slot;

    if (i < 0 ||
        i >= (int)report.task_count ||
        states[i].proc != proc)
    {
        return -1;
    }

    return i;
}

bool sched_bench_hold_child(struct proc_struct *proc)
{
    if (owner == NULL ||
        current != owner ||
        measuring ||
        !armed)
    {
        return 0;
    }

    assert(report.task_count < BENCH_MAX_TASKS);

    unsigned int i = report.task_count++;
    struct bench_task_result *r = &report.tasks[i];

    states[i].proc = proc;

    r->pid = proc->pid;
    r->work = config_work;
    r->priority = config_priority;
    r->delay_ms = config_delay;
    r->yield_every = config_yield;

    proc->sched_bench_slot = i;
    proc->lab6_priority = config_priority;

    proc->sched_burst_hint =
        config_yield ? config_yield : config_work;

    proc->state = PROC_SLEEPING;
    proc->wait_state = WT_BENCH;

    armed = 0;

    return 1;
}

void sched_bench_ready(struct proc_struct *proc)
{
    if (!measuring)
        return;

    int i = slot(proc);

    if (i < 0 || states[i].done || states[i].queued)
        return;

    uint64_t t = now();

    if (report.tasks[i].arrival == 0)
        report.tasks[i].arrival = t;

    states[i].ready_at = t;
    states[i].queued = 1;
}

void sched_bench_stop(struct proc_struct *proc)
{
    if (!measuring)
        return;

    int i = slot(proc);

    if (i >= 0 && states[i].running)
    {
        report.tasks[i].cpu += now() - states[i].run_at;
        states[i].running = 0;
    }
}

void sched_bench_dispatch(struct proc_struct *prev,
                          struct proc_struct *next)
{
    if (!measuring)
        return;

    uint64_t t = now();

    if (prev != next)
        report.switches++;

    int i = slot(next);

    if (i < 0 || states[i].done)
        return;

    struct bench_task_result *r = &report.tasks[i];

    if (states[i].queued)
    {
        r->ready_wait += t - states[i].ready_at;
        states[i].queued = 0;
    }

    if (r->first_run == 0)
        r->first_run = t;

    r->dispatches++;

    if (prev != next)
        r->switches++;

    states[i].run_at = t;
    states[i].running = 1;
}

void sched_bench_exit(struct proc_struct *proc)
{
    if (!measuring)
        return;

    int i = slot(proc);

    if (i < 0 || states[i].done)
        return;

    bool flag;
    local_intr_save(flag);

    uint64_t t = now();
    struct bench_task_result *r = &report.tasks[i];

    if (states[i].running)
        r->cpu += t - states[i].run_at;

    r->finish = t;

    states[i].running = 0;
    states[i].done = 1;
    states[i].proc = NULL;

    completed++;

    if (completed == report.task_count)
    {
        report.end = t;
        measuring = 0;

        if (owner->state == PROC_SLEEPING &&
            owner->wait_state == WT_BENCH)
        {
            wakeup_proc(owner);
        }
    }

    local_intr_restore(flag);
}

static void release_due(uint64_t t)
{
    for (unsigned int i = 0; i < report.task_count; i++)
    {
        if (!states[i].released && t >= states[i].release_at)
        {
            states[i].released = 1;
            wakeup_proc(states[i].proc);
        }
    }
}

void sched_bench_tick(void)
{
    if (measuring)
        release_due(now());
}

int sched_bench_control(uint64_t op, uint64_t a, uint64_t b,
                        uint64_t c, uint64_t d)
{
    if (op == BENCH_BEGIN)
    {
        if (owner != NULL)
            return -E_BUSY;

        memset(&report, 0, sizeof(report));
        memset(states, 0, sizeof(states));

        strncpy(report.policy, policy_name,
                sizeof(report.policy) - 1);

        report.case_id = (uint32_t)a;
        report.timebase_hz = BENCH_TIMEBASE_HZ;

        completed = 0;
        armed = measuring = 0;
        owner = current;

        return 0;
    }

    if (op == BENCH_YIELD)
    {
        int i = slot(current);

        if (!measuring ||
            i < 0 ||
            a == 0 ||
            a > report.tasks[i].work)
        {
            return -E_INVAL;
        }

        current->sched_burst_hint = (uint32_t)a;

        return do_yield();
    }

    if (owner == NULL || current != owner)
        return -E_INVAL;

    if (op == BENCH_CONFIG)
    {
        if (measuring ||
            armed ||
            report.task_count == BENCH_MAX_TASKS)
        {
            return -E_BUSY;
        }

        if (a == 0 ||
            a > 100000 ||
            b > 0xffffffffULL ||
            c > 60000 ||
            d > a)
        {
            return -E_INVAL;
        }

        config_work = (uint32_t)a;
        config_priority = b ? (uint32_t)b : 1;
        config_delay = (uint32_t)c;
        config_yield = (uint32_t)d;

        armed = 1;

        return 0;
    }

    if (op == BENCH_RUN)
    {
        if (measuring ||
            report.task_count == 0 ||
            completed != 0)
        {
            return -E_INVAL;
        }

        bool flag;
        local_intr_save(flag);

        armed = 0;
        report.start = now();

        for (unsigned int i = 0; i < report.task_count; i++)
        {
            states[i].release_at =
                report.start +
                (uint64_t)report.tasks[i].delay_ms *
                    (BENCH_TIMEBASE_HZ / 1000);
        }

        measuring = 1;
        release_due(report.start);

        owner->state = PROC_SLEEPING;
        owner->wait_state = WT_BENCH;

        schedule();

        local_intr_restore(flag);

        return 0;
    }

    if (op == BENCH_REPORT)
    {
        if (measuring ||
            completed != report.task_count ||
            b != sizeof(report))
        {
            return -E_INVAL;
        }

        return copy_to_user(current->mm,
                            (void *)(uintptr_t)a,
                            &report,
                            sizeof(report))
                   ? 0
                   : -E_INVAL;
    }

    if (op == BENCH_END)
    {
        if (measuring || completed != report.task_count)
            return -E_BUSY;

        owner = NULL;
        armed = 0;

        return 0;
    }

    return -E_INVAL;
}