#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

//lab6 function3 2412102

/*
 * Stride Scheduling（步长调度）
 *
 * 每个进程维护一个虚拟时间 lab6_stride，每次被选中运行时向前推进
 *     stride += BIG_STRIDE / priority
 * 调度器总是选择 stride 最小的进程。优先级越高，单次推进的步长越小，
 * 进程被选中的次数就越多，因此长期获得的 CPU 份额近似正比于优先级。
 *
 * 就绪进程组织为一棵斜堆（libs/skew_heap.h），堆序关键字为 stride，
 * 堆根即当前 stride 最小的进程。
 */

/*
 * 步长总量。
 *
 * stride 是 32 位无符号数，会不断累加并回绕，因此比较大小不能直接用
 * 无符号比较。取 BIG_STRIDE = 0x7FFFFFFF 可以让任意两个进程的 stride
 * 之差落在 int32_t 的可表示范围内，从而可以把差值转成有符号数、
 * 用差的符号来完成回绕安全的比较（详见报告“溢出与常量选择”部分）。
 */
#define BIG_STRIDE 0x7FFFFFFF

/*
 * proc_stride_comp_f - 斜堆的比较函数。
 *
 * 输入：a、b 都是 proc_struct 中 lab6_run_pool 节点的地址。
 * 输出：a 的 stride 小于 b 时返回 -1，相等返回 0，大于返回 1。
 *
 * 回绕处理：把两个 uint32_t 的差强制转换为 int32_t 再判符号。
 * 只要真实差值在 (INT32_MIN, INT32_MAX) 内，结果就与“逻辑时间”的
 * 先后顺序一致；BIG_STRIDE 的取值保证了这一前提。
 */
static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);

    int32_t cmp = (int32_t)(p->lab6_stride - q->lab6_stride);
    if (cmp > 0)
    {
        return 1;
    }
    else if (cmp == 0)
    {
        return 0;
    }
    return -1;
}

/*
 * stride_init - 初始化运行队列。
 *
 * 输入：rq 为待初始化的运行队列。
 * 输出：无。空堆、进程计数清零；max_time_slice 由框架在 sched_init()
 *       中统一设置，这里不覆盖，以免测试用临时队列（其值可能为 0）失效。
 */
static void
stride_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
}

/*
 * stride_enqueue - 将进程加入就绪运行队列。
 *
 * 输入：rq 为运行队列，proc 为待入队进程；调用时必须持有 rq_lock。
 * 输出：无。节点插入斜堆，补充时间片并维护队列归属与计数。
 *
 * 时间片为 0 或超过上限时重置为 max_time_slice（与 RR 的约定一致），
 * 使进程每次重新入队都能获得完整的时间片。
 */
static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }

    proc->rq = rq;
    rq->proc_num++;
}

/*
 * stride_dequeue - 将进程从就绪运行队列中删除。
 *
 * 输入：rq 为运行队列，proc 为待出队进程；调用时必须持有 rq_lock。
 * 输出：无。从斜堆中摘除该节点，维护根、计数和进程的队列归属。
 *
 * 只有确实属于本队列的进程才执行删除，避免重复出队破坏堆结构。
 */
static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != rq)
    {
        return;
    }

    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);
    rq->proc_num--;
    proc->rq = NULL;
}

/*
 * stride_pick_next - 选择下一个应运行的进程。
 *
 * 输入：rq 为运行队列。
 * 输出：stride 最小的进程；队列为空时返回 NULL。
 *
 * 被选中的进程在返回前就推进 stride，保证“谁下一次被选”的顺序与
 * 框架随后执行的 dequeue 一致。优先级为 0 时按 1 处理，避免除零；
 * 若优先级大于 BIG_STRIDE 导致步长为 0，则至少推进 1，防止进程的
 * 虚拟时间永远停滞。
 */
static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    skew_heap_entry_t *le = rq->lab6_run_pool;
    if (le == NULL)
    {
        return NULL;
    }

    struct proc_struct *proc = le2proc(le, lab6_run_pool);

    uint32_t priority = proc->lab6_priority;
    if (priority == 0)
    {
        priority = 1;
    }

    uint32_t step = BIG_STRIDE / priority;
    if (step == 0)
    {
        step = 1;
    }

    // 无符号加法，允许按 32 位自然回绕。
    proc->lab6_stride += step;

    return proc;
}

/*
 * stride_proc_tick - 处理一次时钟节拍。
 *
 * 输入：rq 为运行队列，proc 为当前进程。
 * 输出：无。时间片减一，耗尽时设置重调度标记，由框架在适当时机调度。
 */
static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    if (proc->time_slice == 0)
    {
        proc->need_resched = 1;
    }
}

/*
 * stride_sched_class - Stride 调度类。
 * 类名 "stride_scheduler" 是评分脚本检查的固定名称，不能修改。
 */
struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
