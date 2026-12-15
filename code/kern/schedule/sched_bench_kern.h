#ifndef __KERN_SCHED_BENCH_KERN_H__
#define __KERN_SCHED_BENCH_KERN_H__

#include <defs.h>
#include <sched_bench.h>

struct proc_struct;

void sched_bench_init(const char *policy);

bool sched_bench_hold_child(struct proc_struct *proc);

void sched_bench_ready(struct proc_struct *proc);

void sched_bench_stop(struct proc_struct *proc);

void sched_bench_dispatch(struct proc_struct *prev,
                          struct proc_struct *next);

void sched_bench_exit(struct proc_struct *proc);

void sched_bench_tick(void);

int sched_bench_control(uint64_t op, uint64_t a, uint64_t b,
                        uint64_t c, uint64_t d);

#endif