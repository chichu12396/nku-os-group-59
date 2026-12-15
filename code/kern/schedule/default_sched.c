#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <sched_bench_kern.h>
//lab6 function2 2413346

/*
 * Round Robin（时间片轮转）调度算法
 *
 * 就绪进程按到达顺序排成一条双向链表 rq->run_list：
 *   - 新就绪或时间片耗尽的进程插入队尾；
 *   - RR_pick_next 选择队首进程运行；
 *   - 时钟中断每次调用 RR_proc_tick 消耗一个 tick，时间片归零时
 *     只设置 need_resched，由通用框架在 trap 返回路径上调用 schedule()。
 *
 * RR 不区分优先级，每个进程一次最多运行一个时间片，因此长期来看各
 * 进程获得的 CPU 时间大致均等。本文件只实现 RR 策略，具体使用哪个
 * 调度类由 sched.c 中的 sched_init() 统一选择。
 */

/*
 * RR_init - 初始化 RR 运行队列。
 *
 * 输入：rq 为待初始化的运行队列。
 * 输出：无。链表头指向自身表示空队列，进程计数清零。
 *
 * 注意：评分测试会把一个清零的临时 run_queue 直接交给 init，因此这里
 * 必须自己设置 max_time_slice，不能假定调用者已经填好该字段。
 * RR 只使用 run_list 链表，不使用 lab6_run_pool 斜堆，故不改动后者，
 * 避免在切换调度类时误清空 Stride 的状态。
 */
static void
RR_init(struct run_queue *rq)
{
    // 运行队列本身必须有效，这是后续所有链表操作的前提。
    assert(rq != NULL);

    list_init(&(rq->run_list));
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

/*
 * RR_enqueue - 将进程加入就绪队列的队尾。
 *
 * 输入：rq 为运行队列，proc 为待入队进程；调用时必须持有 rq_lock。
 * 输出：无。进程的 run_link 挂到队尾，并同步 rq、proc_num 和时间片。
 *
 * 边界处理：
 *   1. run_link 非空说明进程已经在某个运行队列中，直接返回，防止重复
 *      插入把链表和 proc_num 弄乱；
 *   2. 时间片为 0（新建/刚耗尽）或超过上限时，重置为 max_time_slice，
 *      保证进程本轮能获得完整的时间片。
 */
static void
RR_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (!list_empty(&(proc->run_link)))
    {
        return;
    }

    // 正常路径下，未入队的进程不应仍指向某个运行队列。
    assert(proc->rq == NULL);

    // list_add_before(&rq->run_list, ...) 等价于插入到哨兵结点之前，即队尾。
    list_add_before(&(rq->run_list), &(proc->run_link));

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }

    proc->rq = rq;
    rq->proc_num++;
}

/*
 * RR_dequeue - 将指定进程从就绪队列中删除。
 *
 * 输入：rq 为运行队列，proc 为待出队进程；调用时必须持有 rq_lock。
 * 输出：无。摘除链表结点，递减进程数，并清除进程的队列归属。
 *
 * 用 proc->rq != rq 判断进程是否确实属于本队列：被选中运行的进程已经
 * 出队且 rq 被清空，重复 dequeue 会破坏链表，因此这里直接返回。
 */
static void
RR_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != rq)
    {
        return;
    }

    // rq 指向本队列说明结点确实挂在 run_list 上，链表中不应是孤立结点。
    assert(!list_empty(&(proc->run_link)));

    // list_del_init 会把 run_link 重新指向自身，便于下次安全地重新入队。
    list_del_init(&(proc->run_link));
    rq->proc_num--;
    proc->rq = NULL;
}

/*
 * RR_pick_next - 选择下一个要运行的进程。
 *
 * 输入：rq 为运行队列。
 * 输出：队首进程；队列为空时返回 NULL，由 schedule() 回退到 idleproc。
 *
 * 这里只“选择”而不删除：schedule() 会在调用本函数后立即 dequeue，
 * 若在此处提前删除，框架会重复出队。
 */
static struct proc_struct *
RR_pick_next(struct run_queue *rq)
{
    if (list_empty(&(rq->run_list)))
    {
        return NULL;
    }

    return le2proc(list_next(&(rq->run_list)), run_link);
}

/*
 * RR_proc_tick - 处理一次时钟节拍。
 *
 * 输入：rq 为运行队列，proc 为当前进程。
 * 输出：无。剩余时间片减一，减到 0 时设置 need_resched。
 *
 * 只在当前进程上做减法，不直接调用 schedule()；真正切换由内核在
 * 中断返回前根据 need_resched 完成，避免在中断上下文里嵌套调度。
 */
static void
RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)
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
 * default_sched_class - RR 调度类。
 * 类名 "RR_scheduler" 是评分脚本检查的固定名称，不能修改。
 * 五个函数指针把 RR 策略接入 sched.c 的通用调度框架。
 */
struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
