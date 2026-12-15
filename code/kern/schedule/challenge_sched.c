#include <defs.h>
#include <list.h>
#include <proc.h>
#include <sched.h>
#include <assert.h>

/* Challenge 1: FCFS, fixed priority with RR ties, non-preemptive SJF. */
static void queue_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->lab6_run_pool = NULL;
}

static void queue_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL && list_empty(&proc->run_link));

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
        proc->time_slice = rq->max_time_slice;

    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void queue_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    assert(!list_empty(&proc->run_link));

    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *fcfs_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
        return NULL;

    return le2proc(list_next(&rq->run_list), run_link);
}

/* FCFS/SJF run until exit, blocking or an explicit yield. */
static void nonpreemptive_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    (void)proc;
}

static struct proc_struct *priority_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *le;

    for (le = list_next(&rq->run_list);
         le != &rq->run_list;
         le = list_next(le))
    {
        struct proc_struct *p = le2proc(le, run_link);

        if (best == NULL || p->lab6_priority > best->lab6_priority)
            best = p;
    }

    return best;
}

/*
 * Higher-priority arrivals are noticed at the next timer tick.
 * Equal priorities share CPU through time-slice rotation.
 */
static void priority_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
        proc->time_slice--;

    if (proc->time_slice <= 0)
        proc->need_resched = 1;

    struct proc_struct *best = priority_pick_next(rq);

    if (best != NULL && best->lab6_priority > proc->lab6_priority)
        proc->need_resched = 1;
}

static struct proc_struct *sjf_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *le;

    for (le = list_next(&rq->run_list);
         le != &rq->run_list;
         le = list_next(le))
    {
        struct proc_struct *p = le2proc(le, run_link);

        if (best == NULL || p->sched_burst_hint < best->sched_burst_hint)
            best = p;
    }

    return best;
}

struct sched_class fcfs_sched_class = {
    .name = "FCFS_scheduler",
    .init = queue_init,
    .enqueue = queue_enqueue,
    .dequeue = queue_dequeue,
    .pick_next = fcfs_pick_next,
    .proc_tick = nonpreemptive_tick,
};

struct sched_class priority_sched_class = {
    .name = "Priority_scheduler",
    .init = queue_init,
    .enqueue = queue_enqueue,
    .dequeue = queue_dequeue,
    .pick_next = priority_pick_next,
    .proc_tick = priority_tick,
};

struct sched_class sjf_sched_class = {
    .name = "SJF_scheduler",
    .init = queue_init,
    .enqueue = queue_enqueue,
    .dequeue = queue_dequeue,
    .pick_next = sjf_pick_next,
    .proc_tick = nonpreemptive_tick,
};