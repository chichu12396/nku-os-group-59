# Lab6 模块三报告：Stride Scheduling（成员 B）

> 负责人：2412102
> 代码位置：`code/kern/schedule/default_sched_stride.c`
> 代码标记：`//lab6 function3 2412102`
> 对应分工文档：`Lab6_三人分工与报告安排.md` 第 3.3 节、第 4.3 节

---

## 一、模块功能描述

### 1.1 模块作用

Stride Scheduling 是一种按“虚拟时间”分配 CPU 份额的调度算法。每个就绪进程维护一个 `lab6_stride`，每被调度一次就向前推进固定步长：

```text
stride += BIG_STRIDE / priority
```

调度器每次都选择当前 stride 最小的进程。优先级越高，单次推进的步长越小，进程被选中的次数越多；在足够长的时间内，各进程获得的 CPU 份额近似正比于其优先级。因此 Stride 既实现了优先级调度，又比固定时间片轮转更平滑地逼近目标比例。

本模块只实现调度策略本身，不负责算法选择。`sched.c` 中最终使用哪个调度类由成员 C 统一管理；B 交付 `stride_sched_class`，保证类名和接口符合框架与测试要求。

### 1.2 需要实现的函数

```c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);

struct sched_class stride_sched_class;
```

### 1.3 与框架的关系

- `struct run_queue` 中的 `lab6_run_pool` 是斜堆根，`proc_num` 记录就绪进程数；
- 每个进程的 `lab6_run_pool` 是内嵌的斜堆节点，`lab6_stride` 是关键字，`lab6_priority` 由 `lab6_set_priority()` 设置；
- `schedule()` 负责“当前进程重新入队 → `pick_next()` 选下一个 → `dequeue()` 出队 → `proc_run()` 切换”，因此 `pick_next()` 只返回进程，不在内部出队；
- `stride_proc_tick()` 只递减时间片并设置 `need_resched`，真正调度由框架完成；
- `enqueue`/`dequeue` 由框架在持有 `rq_lock` 时调用。

---

## 二、规格说明（spec）

### 2.1 输入、输出与约束

| 函数 | 输入 | 输出 | 关键约束 |
|---|---|---|---|
| `proc_stride_comp_f` | 两个 `proc_struct` 内嵌的 `lab6_run_pool` 节点地址 | 小于返回 -1，等于 0，大于 1 | 不能用无符号大小直接比较，必须处理 32 位回绕 |
| `stride_init` | 运行队列 `rq` | 空堆、`proc_num = 0` | 不覆盖框架设置的 `max_time_slice`；对清零的临时队列也必须正确 |
| `stride_enqueue` | `rq`、待入队进程 | 节点入堆、维护归属与计数 | 时间片为 0 或超过上限时重置为 `max_time_slice` |
| `stride_dequeue` | `rq`、待出队进程 | 节点出堆、计数减一 | 防止重复出队破坏堆结构 |
| `stride_pick_next` | `rq` | stride 最小的进程；空队列返回 `NULL` | 返回前推进 stride；优先级为 0 不除零 |
| `stride_proc_tick` | `rq`、当前进程 | 时间片减一，耗尽置 `need_resched` | 不在 tick 中直接调度 |

### 2.2 边界情况

1. **空队列**：`pick_next` 返回 `NULL`，由 `schedule()` 回退到 `idleproc`。
2. **时间片为 0 或非法**：入队时重置为 `rq->max_time_slice`，避免进程刚入队就立即被重调度。
3. **优先级为 0**：`lab6_set_priority()` 会把 0 映射为 1；实现中仍做兜底，保证除零不会发生。
4. **步长为 0**：若优先级大于 `BIG_STRIDE`，整除结果为 0 会让 stride 永远停滞；实现中至少推进 1。
5. **重复出队**：用 `proc->rq != rq` 判断进程是否确实属于该队列，避免二次 `skew_heap_remove`。
6. **stride 回绕**：比较采用有符号差值，`BIG_STRIDE` 的取值保证差值落在 `int32_t` 范围内。

### 2.3 验收条件

- 编译通过，无新增警告；
- 注入测试输出 `[Test Stride Scheduler] PASS`；
- `stride_sched_class.name` 为 `stride_scheduler`；
- 选择 Stride 运行时，`priority` 程序的份额随优先级增大；
- 保留 RR 调度类，由 C 统一切换。

---

## 三、最终提示词

### 3.1 提示词的组成方式

分工文档给出了任务边界，但接口、字段和评分要求需要从真实代码中提取。最终提示词按 `[PROMPT]`（做什么、改哪里、怎么改）、`[RELY]`（可以依赖的宏、数据结构、已有函数）、`[GUARANTEE]`（必须交付的函数与对象）、`[SPECIFICATION]`（每个函数的行为规格）四段组织，所有接口均以仓库中的真实代码为准。

### 3.2 最终提示词

````markdown
[PROMPT]
**任务**：在 `code/kern/schedule/default_sched_stride.c` 中实现 Lab6 模块三的 Stride Scheduling
调度算法。该文件目前只有 `//lab6 function3 YOUR CODE` 标记，需要补齐全部实现。

**改哪里**：只修改 `code/kern/schedule/default_sched_stride.c`。
不要修改 `sched.c` 中的算法选择（由成员 C 统一管理）、不要修改 `default_sched.c`
（RR 由成员 A 负责）、不要修改 `sched.h`、`skew_heap.h`、`proc.h` 和测试文件。

**怎么改**：
1. 保留 `//lab6` 标记，把 `YOUR CODE` 替换为学号 `2412102`；
2. 保留 `sched_class` 的五个接口签名，类名必须是 `stride_scheduler`；
3. 就绪进程组织在斜堆中，堆根为 `rq->lab6_run_pool`；
4. 每次从堆根选择 stride 最小的进程，返回前按 `BIG_STRIDE / priority` 推进其 stride；
5. 比较函数必须处理 32 位无符号 stride 的回绕，不能直接用无符号大小比较；
6. 处理空队列、优先级为 0、步长为 0、时间片非法、重复出队等边界；
7. 直接修改真实文件，而不是只展示代码；不新增与任务无关的文件、函数或全局变量。

[RELY]
// kern/schedule/sched.h
#define MAX_TIME_SLICE 5

struct run_queue {
    list_entry_t run_list;
    unsigned int proc_num;
    int max_time_slice;
    skew_heap_entry_t *lab6_run_pool;   // 斜堆根
};

struct sched_class {
    const char *name;
    void (*init)(struct run_queue *rq);
    void (*enqueue)(struct run_queue *rq, struct proc_struct *proc);
    void (*dequeue)(struct run_queue *rq, struct proc_struct *proc);
    struct proc_struct *(*pick_next)(struct run_queue *rq);
    void (*proc_tick)(struct run_queue *rq, struct proc_struct *proc);
};

// kern/process/proc.h（节选）
struct proc_struct {
    ...
    struct run_queue *rq;               // 进程所属运行队列
    list_entry_t run_link;              // RR 使用，Stride 不使用
    int time_slice;                     // 剩余时间片
    skew_heap_entry_t lab6_run_pool;    // 进程在斜堆中的节点
    uint32_t lab6_stride;               // 虚拟时间
    uint32_t lab6_priority;             // 优先级，越大份额越多
    ...
};
#define le2proc(le, member) to_struct((le), struct proc_struct, member)

// libs/skew_heap.h（已有，直接调用，不要修改）
skew_heap_entry_t *skew_heap_insert(skew_heap_entry_t *a,
                                    skew_heap_entry_t *b,
                                    compare_f comp);
skew_heap_entry_t *skew_heap_remove(skew_heap_entry_t *a,
                                    skew_heap_entry_t *b,
                                    compare_f comp);
// insert 内部会先 skew_heap_init(b)；comp 返回 -1/0/1，-1 表示 a 更小

// kern/schedule/default_sched.h
extern struct sched_class stride_sched_class;

// kern/schedule/sched.c（不能修改，用于理解调用顺序）
static inline void sched_class_enqueue(struct proc_struct *proc) {
    if (proc != idleproc) sched_class->enqueue(rq, proc);
}
static inline void sched_class_dequeue(struct proc_struct *proc) {
    sched_class->dequeue(rq, proc);
}
static inline struct proc_struct *sched_class_pick_next(void) {
    return sched_class->pick_next(rq);
}
void sched_class_proc_tick(struct proc_struct *proc) {
    if (proc != idleproc) sched_class->proc_tick(rq, proc);
    else proc->need_resched = 1;
}
// schedule(): 当前进程 RUNNABLE 则 enqueue → pick_next → 非 NULL 则 dequeue → proc_run(next)

// kern/process/proc.c
void lab6_set_priority(uint32_t priority) {
    if (priority == 0) current->lab6_priority = 1;
    else               current->lab6_priority = priority;
}

// tools/test_lab6.c（评分时注入，节选）
// stride_sched_class.name 必须等于 "stride_scheduler"；
// init(&rq) 后 rq.proc_num == 0 且 rq.lab6_run_pool == NULL；
// enqueue 两个 mock 进程后，pick_next 返回 stride 较小者，且该进程 lab6_stride 增大；
// proc_tick 在 time_slice 由 1 变 0 时置 need_resched = 1；
// dequeue 后 proc_num 递减，全部出队后 lab6_run_pool == NULL。

// libs/defs.h
typedef int int32_t;
typedef unsigned int uint32_t;
// 本文件需要自行定义 BIG_STRIDE，仓库中没有现成常量。

[GUARANTEE]
必须实现（static 函数）：
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);

必须定义：
struct sched_class stride_sched_class;
// .name = "stride_scheduler"
// .init/.enqueue/.dequeue/.pick_next/.proc_tick 绑定上述实现

可以新增：仅在本文件使用的宏（如 BIG_STRIDE）和辅助定义。
不得修改：sched.c、default_sched.c、sched.h、skew_heap.h、proc.h、测试文件。
不得删除或改名 RR 调度类。

[SPECIFICATION]

## proc_stride_comp_f
**Pre-Condition**: a、b 非空，分别指向两个进程内嵌的 lab6_run_pool 节点。
**Post-Condition**: a 的 stride 更小时返回 -1（a 应先被调度），相等返回 0，更大返回 1。
**Case 回绕**: 用 (int32_t)(s_a - s_b) 判符号；真实差值在 (INT32_MIN, INT32_MAX) 内时结果正确，
BIG_STRIDE 的取值保证该前提。
**Requirements**: 不得直接用 uint32_t 大小比较；不得修改节点内容。

## stride_init
**Pre-Condition**: rq 非空；max_time_slice 可能已由框架设置，也可能是清零的临时队列。
**Post-Condition**: rq->lab6_run_pool = NULL；rq->proc_num = 0。
**Requirements**: 不覆盖 rq->max_time_slice；不假定调用者已经设置它；空队列即为合法初始状态。

## stride_enqueue
**Pre-Condition**: rq、proc 非空；调用时持有 rq_lock。
**Post-Condition**: 节点插入斜堆并成为 rq 的一部分；proc->rq = rq；rq->proc_num 加一。
**Case 时间片**: 若 proc->time_slice <= 0 或 > rq->max_time_slice，重置为 rq->max_time_slice。
**Requirements**: 使用 skew_heap_insert；不手工改写堆指针；不重复入队同一进程。

## stride_dequeue
**Pre-Condition**: rq、proc 非空；调用时持有 rq_lock。
**Post-Condition**: 若 proc 属于 rq，则从斜堆删除，proc->rq = NULL，rq->proc_num 减一；
若 proc 不属于 rq，则不做任何修改。
**Requirements**: 防止重复出队破坏堆结构；删除后堆根仍正确；全部出队后 lab6_run_pool == NULL。

## stride_pick_next
**Pre-Condition**: rq 非空。
**Post-Condition**: 返回 stride 最小的进程，并在返回前把它的 lab6_stride 增加
BIG_STRIDE / priority；队列为空时返回 NULL。
**Case 优先级**: priority == 0 时按 1 计算；步长为 0 时至少取 1。
**Requirements**: 只选择不删除；出队由框架负责；stride 的推进必须发生在返回之前；
堆根为空时不得解引用。

## stride_proc_tick
**Pre-Condition**: rq、proc 非空。
**Post-Condition**: 若 time_slice > 0 则减一；若 time_slice == 0 则 proc->need_resched = 1。
**Requirements**: 不在 tick 中直接调用 schedule()；不修改其他进程。

## stride_sched_class
**Post-Condition**: name 为 "stride_scheduler"；五个函数指针全部非空并指向上述实现。
**Requirements**: 与 RR 调度类共存，不删除或改名；算法选择由 sched_init() 负责，不在本文件切换。
````

### 3.3 提示词与仓库的对应关系

| 来源 | 在提示词中的作用 |
|---|---|
| `Lab6_三人分工与报告安排.md` 3.3 节 | 确定任务范围、类名、斜堆与溢出处理要求 |
| `sched.h` | 提供 `run_queue`、`sched_class` 的真实字段与接口 |
| `skew_heap.h` | 提供 `skew_heap_insert/remove` 及比较函数约定 |
| `proc.h` | 提供 `lab6_stride`、`lab6_priority`、`le2proc` 等字段与宏 |
| `sched.c` | 明确“选择后由框架出队”，避免在 `pick_next` 内重复删除 |
| `tools/test_lab6.c` | 把类名、空队列、时间片、stride 推进等验收条件写进 spec |
| `proc.c` 的 `lab6_set_priority` | 说明优先级 0 被映射为 1，实现仍需兜底 |

---

## 四、实现迭代过程

### 4.1 第 1 次迭代

**生成结果**：一次生成六个函数和调度类，核心结构为：

- `proc_stride_comp_f()` 用 `(int32_t)(p->lab6_stride - q->lab6_stride)` 判符号；
- `stride_enqueue()` 用 `skew_heap_insert()` 入堆，并维护时间片、`proc->rq`、`proc_num`；
- `stride_dequeue()` 用 `proc->rq != rq` 做重复出队保护，再 `skew_heap_remove()`；
- `stride_pick_next()` 取堆根，按 `BIG_STRIDE / priority` 推进 stride；
- `stride_proc_tick()` 递减时间片并设置 `need_resched`；
- `stride_sched_class` 绑定五个接口并将名字设为 `stride_scheduler`。

**静态验证**：用实验要求的 GCC 10.1.0 工具链单独编译 `default_sched_stride.c`，通过，无警告。

**运行验证**：在临时副本中补齐基线缺失的依赖后，注入 `test_lab6` 运行：

```text
[Test RR Scheduler] PASS
[Test Stride Scheduler] PASS
sched class: RR_scheduler
```

完整 `make grade` 在临时副本中为 `Total Score: 60/60`。

### 4.2 遇到的问题与原因

**问题 1：当前 `origin/lab6` 基线无法链接整机。**

- **现象**：`make` 报 `undefined reference to default_pmm_manager`。
- **原因**：`kern/mm/default_pmm.c` 保留了 `best_fit_*` 函数，但缺少 `const struct pmm_manager default_pmm_manager` 的定义；另外 `default_sched.c` 仍为空（成员 A 负责）。这属于前面实验迁移时的遗漏，不是 Stride 代码的问题。
- **处理**：在临时副本中加入 pmm manager 和 RR 桩用于验证，**没有把桩提交进仓库**，并已提醒团队由 C/A 补齐。正式测试以 C 统一运行的结果为准。

**问题 2：比例验证需要区分“算法是否正确”和“本次运行是否足够长”。**

- **现象**：`priority` 程序的 `sched result` 并不是理想的 `1 2 3 4 5`。
- **原因**：整个测量窗口只有约 2 秒，时间片为 5 个 tick（约 50 ms），总共只有约 44 次调度；启动阶段子进程先后加入、父进程以优先级 6 参与、子进程在调用 `lab6_set_priority` 前继承了父进程优先级，这些都会造成偏差（见第七节）。
- **处理**：用临时插桩统计每个进程的调度次数，确认每次调度获得的 CPU 时间基本一致、份额差异来自调度次数差异，而不是时间片计算错误；算法本身的按比例性质用离线模拟单独验证。

### 4.3 关键改进点

1. 在 `stride_dequeue` 中用 `proc->rq` 判断归属，避免重复出队；
2. 在 `stride_pick_next` 中对优先级 0 和步长 0 做兜底，避免除零与“零步长”；
3. `stride_init` 不覆盖 `max_time_slice`，符合测试对“清零临时队列也能初始化”的要求；
4. 比较函数显式使用 `int32_t` 差值，把回绕语义写进代码与注释。

---

## 五、关键代码与解释

### 5.1 回绕安全的比较

```c
static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);

    int32_t cmp = (int32_t)(p->lab6_stride - q->lab6_stride);
    if (cmp > 0)
        return 1;
    else if (cmp == 0)
        return 0;
    return -1;
}
```

`lab6_stride` 是 `uint32_t`，会不断累加并回绕。直接比较无符号大小，在回绕点附近会把“刚回绕的小值”误判为很大。这里把差值转为 `int32_t`，只要真实差值小于 `2^31`，符号就能正确反映先后关系；`BIG_STRIDE` 的取值保证这一前提（第六节证明）。

### 5.2 入队与时间片

```c
static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
        proc->time_slice = rq->max_time_slice;

    proc->rq = rq;
    rq->proc_num++;
}
```

`skew_heap_insert()` 内部会先 `skew_heap_init()` 新节点，再与现有堆合并，因此不需要手工清空 `lab6_run_pool`。时间片为 0 或超过上限时重置，保证进程每次重新入队都能获得完整时间片。

### 5.3 选择与出队

```c
static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    skew_heap_entry_t *le = rq->lab6_run_pool;
    if (le == NULL)
        return NULL;

    struct proc_struct *proc = le2proc(le, lab6_run_pool);

    uint32_t priority = proc->lab6_priority;
    if (priority == 0)
        priority = 1;

    uint32_t step = BIG_STRIDE / priority;
    if (step == 0)
        step = 1;

    proc->lab6_stride += step;
    return proc;
}
```

`pick_next()` 只返回堆根，不在内部出队；框架随后调用 `dequeue()`。推进 stride 放在选择时完成，与框架的“选择后立即出队”顺序一致，避免同一进程被重复选中或破坏后续堆操作。

### 5.4 时钟节拍

```c
static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
        proc->time_slice--;
    if (proc->time_slice == 0)
        proc->need_resched = 1;
}
```

tick 处理只负责消耗时间片并标记需要调度，具体调度由 `trap()` 在返回前调用 `schedule()` 完成。

### 5.5 调度类

```c
struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
```

类名 `stride_scheduler` 是测试脚本检查的固定值，不能改动。B 只交付该类，实际选择由 C 在 `sched_init()` 中切换，避免两人同时修改绑定位置。

---

## 六、理论分析

### 6.1 为什么份额与优先级成正比

设进程 `i` 的优先级为 `prio_i`，每次被调度推进的步长为

```text
pass_i = BIG_STRIDE / prio_i
```

在固定就绪集合、时间片相同、持续运行的前提下，设进程 `i` 在足够长的时间内被调度了 `n_i` 次，则它的 stride 增加了 `n_i * pass_i`。调度器总是选择 stride 最小的进程，因此各进程的 stride 会被“拉平”，经过足够多轮后近似满足：

```text
n_1 * pass_1 ≈ n_2 * pass_2 ≈ … ≈ n_k * pass_k
```

于是

```text
n_i / n_j ≈ pass_j / pass_i = prio_i / prio_j
```

每个进程每次被调度运行的时间片长度相同，所以获得的 CPU 时间份额为

```text
share_i ≈ n_i / Σ n_j = prio_i / Σ prio_j
```

即份额近似正比于优先级。这里的“足够长”和“持续就绪”是前提：如果进程频繁阻塞、动态加入，或测量窗口太短，只跑了少量调度轮次，实际比例会偏离理论值。

### 6.2 问题一：证明 `STRIDE_MAX - STRIDE_MIN <= PASS_MAX`

**初始条件与假设**：

- 所有进程初始 stride 相同（本实验为 0），因此初始最大最小之差为 0；
- 进程集合固定且持续就绪；
- `PASS_MAX = max_i pass_i`；
- 调度器每次选择 stride 最小的进程，并只把它的 stride 增加 `pass_k ≤ PASS_MAX`。

**证明（对调度次数归纳）**：

记当前最大、最小 stride 为 `M`、`m`，归纳假设 `M - m ≤ PASS_MAX`。

归约步骤：选择 stride 最小的进程，其 stride 为 `m`，新增后为 `m + pass_k`。

- 新的最大值 `M' ≤ max(M, m + pass_k) ≤ max(M, m + PASS_MAX)`；
- 新的最小值 `m' ≥ m`（原来最小的进程只会增大，其余进程不小于 `m`）；
- 因此

```text
M' - m' ≤ max(M - m, PASS_MAX) ≤ PASS_MAX
```

归纳成立。初始差为 0，故任意时刻都有 `STRIDE_MAX - STRIDE_MIN ≤ PASS_MAX`。

**说明**：以上是在“整数不溢出”的意义下证明的。使用 32 位无符号 stride 时，应把它理解为环上的距离；下一问用 `BIG_STRIDE` 的取值保证距离始终小于半个环。

### 6.3 问题二：32 位无符号 stride 下如何选择 `BIG_STRIDE`

比较函数用有符号差值判断先后：

```c
int32_t d = (int32_t)(s_a - s_b);
```

只有在真实差值小于 `2^31` 时，`d` 的符号才与“谁更早”一致。由问题一：

```text
STRIDE_MAX - STRIDE_MIN ≤ PASS_MAX = max_i (BIG_STRIDE / prio_i)
```

本实验优先级最小为 1（`lab6_set_priority` 会把 0 映射为 1），所以

```text
PASS_MAX ≤ BIG_STRIDE
```

要保证差值小于 `2^31`，只需

```text
BIG_STRIDE ≤ 2^31 - 1 = 0x7FFFFFFF
```

因此取 `BIG_STRIDE = 0x7FFFFFFF`。此时任意两个 stride 的真实差值都在 `[-(2^31-1), 2^31-1]` 内，转换为 `int32_t` 不会改变大小关系，回绕比较成立。

如果 `BIG_STRIDE` 取 `2^31` 或更大，单个进程两次被调度之间就可能跨过半个环，差值的符号不再能代表真实先后关系，堆序会错误，份额也随之失真。实现中还对优先级 0 和步长 0 做了兜底，避免出现除零或 stride 永不推进的退化情况。

---

## 七、实际结果与偏差分析

> 说明：当前 `origin/lab6` 基线缺少 `default_pmm_manager` 定义，`default_sched.c` 也尚未实现，因此下面的数据是在**临时副本**中补上 pmm manager 和 RR 桩后得到的本地预验证结果，桩没有提交进仓库。正式统一测试数据以 C 的最终运行为准，本节先给出本地真实观察和解释。

### 7.1 测试结果

- 注入测试：`[Test Stride Scheduler] PASS`；
- 完整评分（临时副本）：`Total Score: 60/60`；
- 选择 Stride 运行 `priority`：

```text
child pid 3, acc 352000
child pid 4, acc 580000
child pid 5, acc 780000
child pid 6, acc 992000
child pid 7, acc 1192000
sched result: 1 2 2 3 3
```

各子进程对应优先级 1–5，acc 相对于优先级 1 的比值约为：

```text
1 : 1.65 : 2.22 : 2.82 : 3.39
```

### 7.2 调度次数与每次运行的 CPU 时间

用临时插桩统计同一轮运行中各进程被选中的次数：

```text
pid 3 (prio 1):  4 次
pid 4 (prio 2):  7 次
pid 5 (prio 3):  9 次
pid 6 (prio 4): 11 次
pid 7 (prio 5): 13 次
```

acc 与调度次数的比值大致都在 88k–92k 之间，说明**每次调度获得的 CPU 时间基本相同**，份额差异来自调度次数，而不是时间片计算错误。调度次数之比约为 `1 : 1.75 : 2.25 : 2.75 : 3.25`，随优先级单调增大，符合 Stride 的方向。

### 7.3 为什么没有达到严格的 1:2:3:4:5

1. **测量窗口短、调度轮次少**：时间片为 5 个 tick，时钟约 100 Hz，一次运行约 50 ms；2 秒内总共只有约 44 次调度。Stride 的比例是长期收敛性质，轮次太少时量化误差明显。
2. **启动阶段不对等**：父进程以优先级 6 先运行并逐个 fork 子进程；子进程在调用 `lab6_set_priority(i+1)` 之前继承父进程的优先级 6，第一次被选中时的步长并不是最终的步长。
3. **新进程 stride 从 0 开始**：动态加入的进程初始 stride 为 0，会先被连续调度一段时间“追赶”现有进程的虚拟时间，这段追赶工作与优先级无关，相当于给每个后来者一段公共的额外份额；子进程加入顺序不同，追赶量也不同。
4. **固定就绪集合的前提不满足**：整个过程中有 fork、wait、exit，就绪集合在变化；理论上的正比关系要求同一批进程持续就绪并运行足够久。
5. **取整与舍入**：`sched result` 本身对 `acc` 做了整除和四舍五入，进一步放大了小样本的偏差。

因此 `1 2 2 3 3` 是“方向正确、尚未收敛”的结果，而不是算法方向错误。若要得到更接近 `1 2 3 4 5` 的比例，需要延长测量时间、减少启动阶段的不对等，或让进程在测量开始前先以最终优先级稳定运行一段时间。报告不照抄指导书中的执行次数或输出比例，以上均为本机实际观察。

---

## 八、交付说明与待办

### 8.1 本模块交付

- `code/kern/schedule/default_sched_stride.c`：六个函数与 `stride_sched_class`；
- 代码标记：`//lab6 function3 2412102`；
- 类名固定 `stride_scheduler`，未修改 `sched.c` 的算法选择，未改动 RR 文件。

### 8.2 给 C 的接口说明

- `stride_sched_class` 已在 `default_sched.h` 中声明，直接可用；
- 切换算法只需在 `sched_init()` 中选择 `&stride_sched_class`；
- 正式测试请分别在 RR 和 Stride 下记录 `sched class:` 输出与 `priority` 结果。

### 8.3 待补内容

- [ ] C 统一运行后的最终 `priority` 数据与截图（替换第七节的本地预验证数据）；
- [ ] 成员 B 的 AI 工具与底层模型信息，供 A 汇总“实验环境”章节；
- [ ] 基线缺失 `default_pmm_manager` 的修复结果确认。
