### 功能模块：调度器框架准备、代码更新与理解

**负责人：** 2411033-季艾佳

#### 模块功能描述

**需要实现/修改的函数：**

```c
static struct proc_struct *alloc_proc(void);
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**

本模块在前序实验的进程管理基础上，补齐 Lab6 调度器所需的进程初始化和时钟处理逻辑，为 RR 和 Stride 调度算法提供支持。

`alloc_proc()` 在保留已有 PCB 初始化的基础上，初始化运行队列指针 `rq`、链表节点 `run_link`、时间片 `time_slice`、斜堆节点 `lab6_run_pool`、累计调度值 `lab6_stride` 和优先级 `lab6_priority`。分配成功时，返回尚未入队、调度字段状态确定的进程控制块；分配失败时返回 `NULL`。

`interrupt_handler()` 保留其他中断处理，更新时钟中断分支：设置下一次时钟事件、递增 `ticks`，并在 `current` 有效时调用 `sched_class_proc_tick(current)`。具体调度算法负责消耗时间片和设置 `need_resched`，随后由调度路径完成进程切换，使中断处理与具体调度策略分离。

#### 最终提示词

````markdown
[PROMPT]
我正在实现 RISC-V ucore Lab6 的功能模块一：调度器框架准备与代码更新。请修改 kern/process/proc.c 中的 alloc_proc() 和 kern/trap/trap.c 中的 interrupt_handler()，完成进程调度字段初始化和时钟节拍接入。

实现方式：
- 先阅读下面列出的参考文件，使用项目真实的字段、宏和函数接口。
- 直接修改实际文件，更新已有函数，不要重复新增同名定义。
- 保留前序实验的初始化、其他中断处理和 Lab6 标记注释。
- 不修改公开接口、结构体定义、Makefile、测试和 RR、Stride 调度器实现。
- 输出两个函数的完整代码，并简要说明修改内容。
- 本次不运行编译或测试，不提交、推送代码，也不宣称已经验证通过。

[RELY]
可以依赖的东西：
- 参考文件：kern/process/proc.c、kern/process/proc.h、kern/trap/trap.c、kern/trap/trap.h、kern/schedule/sched.c、kern/schedule/sched.h、libs/list.h 和 libs/skew_heap.h。
- struct proc_struct 已包含 rq、run_link、time_slice、lab6_run_pool、lab6_stride 和 lab6_priority。
- rq 是运行队列指针，run_link 是链表节点，lab6_run_pool 是斜堆节点。
- 可以使用 kmalloc、memset、list_init 和 skew_heap_init。
- current 指向当前进程，可能为 NULL。
- 时钟接口为 clock_set_next_event() 和 ticks。
- 调度框架提供 void sched_class_proc_tick(struct proc_struct *proc)，将时钟节拍交给当前调度类处理。
- IRQ_S_TIMER 和其他 IRQ_* 编号沿用项目已有定义。
- tf->cause 的最高位是中断标志，判断中断原因前应沿用现有方式去掉该位。

[GUARANTEE]
必须交付：
static struct proc_struct *alloc_proc(void);
void interrupt_handler(struct trapframe *tf);

可以补充必要的头文件。不得删除已有函数或修改无关模块。

[SPECIFICATION]
1. alloc_proc()

Pre-Condition：
- 内核堆已经初始化，可以申请 struct proc_struct。
- proc.h 已定义 Lab6 新增的调度字段。

Post-Condition：
- 保留前序实验对进程状态、PID、内核栈、地址空间、上下文、父子关系等字段的初始化。
- 新增调度字段具有确定的初始状态，进程尚未加入运行队列。

Case 1：内存分配成功。
- rq 设置为 NULL。
- 使用 list_init 初始化 run_link。
- time_slice 设置为 0，由具体调度器在入队时分配有效时间片。
- 使用 skew_heap_init 初始化 lab6_run_pool。
- lab6_stride 设置为 0。
- lab6_priority 设置为 1，提供非零的默认优先级。
- 返回初始化后的进程控制块。

Case 2：内存分配失败。
- 返回 NULL，不访问空指针，不修改全局进程或运行队列状态。

Requirements：
- 不删除或改写前序实验已有字段的初始化。
- 不在该函数中分配 PID、加入运行队列或切换当前进程。
- 链表和斜堆节点分别使用项目提供的初始化接口，不能只将链表指针清零。

2. interrupt_handler()

Pre-Condition：
- tf 指向有效的中断帧。
- current 有效时，调度框架已经初始化。

Post-Condition：
- 保留其他中断原因的处理逻辑。
- 时钟中断持续触发，每个时钟节拍均能交给调度框架处理。

Case 1：IRQ_S_TIMER。
- 调用 clock_set_next_event() 设置下一次时钟事件。
- 将 ticks 增加一次。
- current 非 NULL 时，调用一次 sched_class_proc_tick(current)。
- current 为 NULL 时，跳过进程节拍处理，但仍设置下一次时钟事件并更新 ticks。
- 删除原来每隔 100 ticks 直接设置 need_resched 的旧逻辑。

Case 2：其他已知中断。
- 保留原有的处理和诊断输出。

Case 3：未知中断。
- 保留未知原因输出和中断帧打印。

Requirements：
- 每次时钟中断都传递节拍，不以 ticks % 100 等条件限制调用。
- 不在中断处理函数中直接实现 RR 或 Stride 的时间片规则。
- 不直接调用 schedule() 或 proc_run()，具体算法负责设置重调度标志。
- 不修改中断帧中的返回地址。

完成后说明：
- 六个调度字段的初始值及其用途。
- 为什么时钟中断需要调用统一的调度框架接口。
- 本次修改与后续 RR、Stride 调度算法的关系。
````

#### 实现迭代过程

本模块经过 **1 次迭代生成**
---

##### 第一次迭代

**最终结果：**

本次实现及验证状态如下：

- **已完成的实现：** `alloc_proc()` 保留原有初始化，补齐运行队列指针、链表节点、时间片、斜堆节点、stride 和默认优先级；`interrupt_handler()` 保留其他中断处理，在每次时钟中断中设置下一次时钟事件、更新 `ticks`，并在 `current` 有效时调用 `sched_class_proc_tick(current)`。此前读取的分支代码已包含这些更新。

**关键改进点总结：**

第一版已明确保留前序实验初始化、完整初始化六个调度字段，以及每个时钟节拍都交给调度框架处理。实现中去掉了原来每隔 100 ticks 直接设置 `need_resched` 的逻辑，使时间片处理由具体调度算法负责。


### 任务三：理解调度器框架的实现

**负责人：** 2411033-季艾佳

进程调度需要依次解决三个问题：**哪些进程正在等待 CPU、下一次选择谁、选中的进程怎样开始运行**。其中，进程选择规则可以有多种：RR 按队列顺序轮流执行，Stride 根据进程的优先级分配不同的 CPU 份额。

Lab6 将这些工作划分为两个层次：**调度器框架负责组织调度过程，调度算法负责提供具体策略**。理解这两个层次的分工，就能把进程创建、唤醒、时钟中断和上下文切换连接起来。

#### 1. 调度类结构体分析

##### 1.1 调度类如何描述一种算法

`struct sched_class` 定义在 `kern/schedule/sched.h` 中：

```c
struct sched_class
{
    const char *name;

    void (*init)(struct run_queue *rq);

    void (*enqueue)(struct run_queue *rq,
                    struct proc_struct *proc);

    void (*dequeue)(struct run_queue *rq,
                    struct proc_struct *proc);

    struct proc_struct *(*pick_next)(struct run_queue *rq);

    void (*proc_tick)(struct run_queue *rq,
                      struct proc_struct *proc);
};
```

可以把这个结构体理解为一种调度算法提供的**操作接口集合**。框架通过这些接口完成队列初始化、进程入队、进程出队、候选选择和时钟处理。

其中，`name` 保存算法名称，其余五个成员是函数指针。

| 成员 | 负责的工作 | 主要调用时机 |
|---|---|---|
| `name` | 标识当前算法，便于观察和定位问题 | 初始化时打印 |
| `init` | 建立算法所需的空运行队列 | `sched_init()` 初始化调度器时 |
| `enqueue` | 加入一个等待运行的进程，维护队列和时间片 | 进程被唤醒，或当前进程重新参与调度时 |
| `dequeue` | 移除指定进程，维护队列归属和进程数量 | 选中的进程准备运行时 |
| `pick_next` | 按算法规则返回下一进程，空队列时返回 `NULL` | `schedule()` 选择进程时 |
| `proc_tick` | 消耗时间片，按需提出重新调度请求 | 每次时钟节拍到来时 |

这些接口之间存在明确的先后关系：**先初始化队列，再加入进程；调度时先选择候选，再将候选出队；进程运行期间，由时钟节拍推动下一轮调度。**

##### 1.2 `pick_next()` 与 `dequeue()` 为什么分开

两者处理的是不同的问题：

- **`pick_next()` 决定“选谁”。**
- **`dequeue()` 完成“把选中的进程移出等待队列”。**

对于 RR，选择过程是取得队首进程；对于 Stride，选择过程是取得 stride 最小的进程，并按规则推进其 stride。框架取得候选后，统一调用 `dequeue()`，让该进程进入运行阶段。

这种分工使“选择规则”和“队列成员变化”各自清晰，也便于框架保持一致的调用顺序。

##### 1.3 为什么使用函数指针

框架选择进程时执行：

```c
next = sched_class->pick_next(rq);
```

`sched_class` 指向哪一种调度类，这次调用就进入哪一种算法。例如：

```c
.pick_next = RR_pick_next
```

表示采用 RR 的选择规则；绑定为：

```c
.pick_next = stride_pick_next
```

则采用 Stride 的选择规则。

因此，**函数指针把统一的调用方式与可替换的算法实现连接起来**。框架始终处理入队、选择、出队和切换，而算法可以根据自身需求使用链表、斜堆或其他数据结构。

这也是 Lab6 容易扩展新算法的基础：新增算法围绕相同接口实现自己的策略，就可以复用已有的进程管理和上下文切换流程。

#### 2. 运行队列结构体分析

##### 2.1 从进程总链表到专门的运行队列

本组 Lab5 的调度实现以 `proc_list` 为搜索来源。调用 `schedule()` 时，程序遍历进程总链表，寻找状态为 `PROC_RUNNABLE` 的进程。

到了 Lab6，调度器使用专门的 `struct run_queue` 管理候选进程：

```c
struct run_queue
{
    list_entry_t run_list;
    unsigned int proc_num;
    int max_time_slice;
    skew_heap_entry_t *lab6_run_pool;
};
```

因此，结合本组代码，两个实验的组织方式可以比较为：

| 比较项 | Lab5 | Lab6 |
|---|---|---|
| 调度候选来源 | 遍历 `proc_list`，检查进程状态 | 从运行队列中选择 |
| 进程选择规则 | 写在 `schedule()` 内部 | 由调度类提供 |
| 进程唤醒后的处理 | 更新状态和等待信息 | 更新状态，并通过调度类入队 |
| 时间片处理 | 由已有时钟逻辑提出调度请求 | 通过统一的 `proc_tick()` 接口处理 |
| 数据结构组织 | 依托进程总链表 | 为不同算法提供专门的队列结构 |

这里需要区分三个概念：

- **`proc_list`** 管理普通进程的集合，用于遍历、查找和进程管理。
- **运行队列** 管理正在等待获得 CPU 的候选进程。
- **`current`** 指向当前正在执行的进程。

本实验用 `PROC_RUNNABLE` 同时表示“可以运行”和“正在运行”。因此，判断一个进程是否正在使用 CPU，需要结合 `current`；判断它是否正在等待 CPU，则要结合运行队列。

##### 2.2 运行队列各字段表示什么

| 字段 | 含义 |
|---|---|
| `run_list` | 链表头，供 RR 等算法组织候选进程 |
| `proc_num` | 当前队列中的进程数量 |
| `max_time_slice` | 一次连续运行所允许的最大时钟节拍数 |
| `lab6_run_pool` | Stride 使用的斜堆根指针，空堆时为 `NULL` |

**`proc_num` 统计的是队列成员数量。** 例如，A 正在运行，B、C 正在队列中等待，那么稳定运行状态下：

```text
current = A
运行队列 = B、C
proc_num = 2
```

当 A 重新参与调度时，它先入队，此时队列有三个候选；随后选中的进程出队，开始下一段执行。

**时间片则表示进程可以连续运行多少个时钟节拍。** 本项目的 `MAX_TIME_SLICE` 为 5。假设一次节拍间隔为 Δt，那么进程持续使用完一个完整时间片，对应的时间约为 `5 × Δt`。进程也可能提前等待事件或主动让出 CPU，因此实际连续运行时间会随执行行为变化。

##### 2.3 为什么同时支持链表和斜堆

RR 的主要规则是按顺序轮流运行。链表可以方便地完成：

```text
进程入队 → 放到队尾
选择进程 → 取得队首
进程出队 → 摘除对应节点
```

Stride 则需要反复寻找 stride 最小的进程。这里的 **stride 是累计调度值**，可以理解为进程已经消耗的虚拟服务量。算法优先选择累计值较小的进程，选中后再按优先级增加相应步长。

斜堆将进程按 stride 组织成优先队列，堆根提供当前候选。这样，算法可以直接取得最小值对应的进程，并通过堆操作维护后续顺序。

因此，**链表适合表达轮转顺序，斜堆适合维护基于数值的优先顺序**。Lab6 在同一个运行队列结构体中预留两种组织方式，由当前算法选择使用。

#### 3. 调度器框架函数分析

进程从创建到运行，可以沿着下面的顺序理解：

```text
建立调度环境
    ↓
进程获得运行资格，加入队列
    ↓
框架选择进程，交给 CPU 执行
```

这三个阶段分别对应 `sched_init()`、`wakeup_proc()` 和 `schedule()`。

##### 3.1 `sched_init()`：先建立调度环境

`sched_init()` 是 Lab6 调度框架的初始化入口，核心代码为：

```c
sched_class = &default_sched_class;

rq = &__rq;
rq->max_time_slice = MAX_TIME_SLICE;

sched_class->init(rq);
```

这里依次完成三件事：

1. **确定算法。** `sched_class` 保存当前采用的调度类地址。
2. **确定队列。** `rq` 指向静态运行队列 `__rq`。
3. **完成初始化。** 框架设置公共时间片参数，再调用算法的 `init()` 建立内部结构。

框架负责公共配置，算法负责自身的数据结构。例如，RR 初始化链表和数量，Stride 初始化斜堆根及相关状态。

##### 3.2 `wakeup_proc()`：把运行资格落实到队列中

一个睡眠进程等待的事件发生后，需要重新获得 CPU 才能继续执行。`wakeup_proc()` 负责完成这一转换。

Lab6 中的关键操作是：

```c
proc->state = PROC_RUNNABLE;
proc->wait_state = 0;

if (proc != current)
{
    sched_class_enqueue(proc);
}
```

**状态更新说明进程已经具备运行条件，入队则使它成为调度算法可以选择的候选。**

例如，父进程等待子进程结束时进入睡眠。子进程退出后唤醒父进程，父进程恢复为 `PROC_RUNNABLE` 并进入运行队列，随后由调度器决定它何时获得 CPU。

该函数在状态发生变化时执行入队，并使用中断保护维护这一过程。对于已经处于可运行状态的重复唤醒，代码进入原有告警分支，使队列成员保持一致。

空闲线程 `idleproc` 由入队辅助函数单独处理，承担队列为空时的兜底执行任务。

##### 3.3 `schedule()`：组织一次完整的选择与切换

Lab6 的 `schedule()` 通过调度类接口完成一次调度：

```text
保存中断状态并关闭中断
            ↓
清除 current->need_resched
            ↓
当前进程仍可运行时，重新入队
            ↓
调用 pick_next() 选择候选
            ↓
选中候选后出队；空队列时选择 idleproc
            ↓
更新 runs，按需调用 proc_run()
```

其中，**重新入队是连接前后两轮调度的关键步骤**。

假设 A 的时间片耗尽，B、C 正在等待。A 仍然具备运行条件，就需要重新成为候选。对于 RR，这通常表现为 A 加到队尾，B 从队首被选中：

```text
调度前：A 正在运行，队列中为 B、C
A 入队：队列中为 B、C、A
选择 B：B 出队，队列中为 C、A
调度后：B 正在运行
```

如果 A 已经睡眠或退出，本轮调度直接从已有候选中选择。

`next->runs++` 记录进程被调度选中的次数。**它反映选择次数，与实际运行时长是不同的统计量**：同样被选中一次，一个进程可能使用完整时间片，另一个进程可能很快进入等待。

当 `next != current` 时，`proc_run(next)` 切换页表和上下文；若仍然选中当前进程，则继续使用现有执行现场。

从 A 切换到 B 后，A 的调度调用暂存在自己的内核栈上。A 后续再次被选中时，继续执行这次调用剩余的代码，并恢复之前保存的中断使能状态。

##### 3.4 三个函数如何与具体算法解耦

这三个函数分别依赖统一接口：

| 框架函数 | 使用的算法接口 |
|---|---|
| `sched_init()` | `init()` |
| `wakeup_proc()` | `enqueue()` |
| `schedule()` | `enqueue()`、`pick_next()`、`dequeue()` |

因此，框架负责**何时组织调度、何时改变进程状态、何时切换现场**，算法负责**怎样组织队列、按照什么规则选择进程**。这种职责划分使 RR 和 Stride 能够共享同一套进程管理流程。

#### 4. 调度类初始化流程

##### 4.1 从内核启动到调度器就绪

结合本项目 `kern/init/init.c`，相关启动顺序为：

```text
entry.S 完成早期启动
          ↓
进入 kern_init()
          ↓
控制台、内核信息输出和设备树初始化
          ↓
pmm_init()：物理内存初始化
          ↓
pic_init()、idt_init()：中断相关初始化
          ↓
vmm_init()：虚拟内存管理初始化
          ↓
sched_init()：选择算法并初始化运行队列
          ↓
proc_init()：建立 idleproc 和 initproc
          ↓
clock_init()：设置时钟中断
          ↓
intr_enable()：开启中断
          ↓
cpu_idle()：进入空闲线程循环
```

这个顺序体现了调度器的依赖关系：队列操作需要已有的内存和中断保护机制，进程创建则需要已经就绪的调度框架。

尤其是 **`sched_init()` 先于 `proc_init()` 执行**。因为创建 `initproc` 时会经过 `do_fork()`，并在资源准备完成后调用 `wakeup_proc()` 将新进程入队。此时，调度类和运行队列都应当已经初始化。

##### 4.2 `default_sched_class` 怎样连接框架与 RR

RR 模块通过一个全局结构体提供自己的实现：

```c
struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
```

头文件使用：

```c
extern struct sched_class default_sched_class;
```

向框架公开这个对象。随后：

```c
sched_class = &default_sched_class;
```

使框架持有它的地址。此后执行：

```c
sched_class->enqueue(rq, proc);
```

就会进入 `RR_enqueue()`；调用其他接口也遵循相同关系。

**调度类结构体保存实现入口，框架中的指针决定当前使用哪一组入口。** 这就是两者建立关联的过程。

##### 4.3 进程自身的准备工作

运行队列初始化完成后，新进程还需要初始化自身的调度字段。`alloc_proc()` 负责设置：

- `rq = NULL`：处于等待加入队列的初始状态。
- `run_link`：建立有效的链表节点。
- `time_slice = 0`：由后续入队过程分配有效时间片。
- `lab6_run_pool`：建立有效的斜堆节点。
- `lab6_stride = 0`：设置初始累计调度值。
- `lab6_priority = 1`：提供有效的默认优先级。

这样，**队列一侧和进程一侧都准备好后，入队操作才能建立完整的调度关系**。

#### 5. 进程调度流程

下面沿着“用户进程运行时发生时钟中断”的路径，观察一次调度怎样发生。


![ucore Lab6 时钟驱动的进程调度流程](./images/c-1.png)

**图 1：ucore Lab6 时钟驱动的进程调度流程。** 从左至右依次为中断与调度请求、运行队列管理、执行现场切换。标记①和②连接相邻分图。

##### 5.1 阶段一：时钟节拍怎样形成调度请求

图 1(a) 从用户进程运行开始。时钟中断到来后，处理器和异常入口代码保存当前执行现场，随后通过 `trap()`、`trap_dispatch()` 进入 `interrupt_handler()`。

在 `IRQ_S_TIMER` 分支中：

```c
clock_set_next_event();
ticks++;

if (current != NULL)
{
    sched_class_proc_tick(current);
}
```

`clock_set_next_event()` 保证后续时钟事件继续到来，`ticks` 记录累计节拍数。随后，`sched_class_proc_tick()` 将本次节拍交给当前调度类。

对于普通进程，具体算法的 `proc_tick()` 更新剩余时间片。时间片耗尽时设置：

```c
current->need_resched = 1;
```

这表示调度请求已经产生。

##### 5.2 阶段二：调度请求怎样变成队列操作

图 1(a) 中的①连接到图 1(b)。在返回用户态前，`trap()` 检查 `need_resched`，并在需要时进入 `schedule()`。

`schedule()` 首先清除本轮请求，再依据当前进程的状态决定是否重新入队。随后通过 `pick_next()` 取得候选，并通过 `dequeue()` 将候选移出等待队列。

**选择和出队的先后顺序，保证了候选进程进入执行阶段时，队列仍然准确表示其他等待者。**

如果队列为空，框架选择 `idleproc`。空闲线程提供稳定的执行位置，并继续等待后续可运行进程出现。

##### 5.3 阶段三：选中的进程怎样开始运行

图 1(b) 中的②连接到图 1(c)。框架更新选中进程的 `runs` 后，比较 `next` 与 `current`。

如果选择了另一个进程，进入 `proc_run(next)`：

1. 更新当前进程指针。
2. 将目标进程的页表配置写入 `satp`，并刷新地址转换缓存。
3. 调用 `switch_to()` 保存旧上下文、恢复目标上下文。
4. 目标进程从自己的执行现场继续运行。

这里有两类现场共同配合：

- **中断帧** 保存时钟中断发生时的现场，用于后续异常返回。
- **`context`** 保存上下文切换所需的寄存器，用于恢复线程在内核中的执行位置。

它们分别连接“中断前后的执行”和“进程切换前后的执行”，使被切走的进程以后能够继续完成自己的处理流程。

##### 5.4 `need_resched` 在整个流程中的作用

`need_resched` 是一个**延后处理的调度请求标志**。它让“提出请求”和“执行切换”在合适的位置衔接：

| 时机 | 标志的变化及含义 |
|---|---|
| 时间片耗尽 | `proc_tick()` 将其设置为 1，提出调度请求 |
| 进程主动让出 CPU | `do_yield()` 将其设置为 1 |
| 空闲线程收到节拍 | 框架将其设置为 1，促使空闲循环重新检查候选 |
| 返回用户态前 | `trap()` 根据标志决定是否调用 `schedule()` |
| 开始处理本轮调度 | `schedule()` 将其清零 |

因此，**设置标志相当于登记请求，进入 `schedule()` 才开始真正组织一次调度**。

对于用户态被中断的情况，返回用户态前的检查提供了调度时机。对于内核态被中断的情况，请求可以保留到后续合适的调度点处理；空闲线程则通过 `cpu_idle()` 循环检查该标志。

#### 6. 调度算法切换机制

##### 6.1 新增一种算法需要准备什么

添加新的调度算法，可以沿着与 RR 相同的接口完成：

1. 在独立源文件中实现 `init`、`enqueue`、`dequeue`、`pick_next` 和 `proc_tick`。
2. 定义对应的 `struct sched_class`，将这些函数绑定到成员。
3. 在头文件中声明调度类对象。
4. 确认源文件参与项目构建。
5. 在 `sched_init()` 中选择新的调度类。

例如，Stride 提供：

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

随后在 `sched_init()` 中设置：

```c
sched_class = &stride_sched_class;
```

启动时调用 `sched_class->init(rq)`，即可按 Stride 的要求初始化队列。之后，进程唤醒、时钟处理和调度选择都会进入 Stride 对应的接口。

##### 6.2 切换后，哪些行为发生变化

切换算法后，通用流程保持一致，接口内部的策略随之变化：

| 操作 | RR | Stride |
|---|---|---|
| 组织候选进程 | 双向循环链表 | 按 stride 组织的斜堆 |
| 选择下一进程 | 取得队首 | 取得 stride 最小的进程 |
| 表达调度份额 | 轮流获得时间片 | 根据优先级计算 stride 步长 |
| 时间片处理 | 节拍推动时间片消耗 | 同样通过节拍处理时间片 |

Stride 中，优先级较高的进程每次被选中后增加的步长较小，因此更容易再次成为 stride 最小的候选。经过足够多轮调度，在进程持续竞争 CPU、时间片使用情况相近的条件下，获得的 CPU 份额会体现优先级比例。

这也说明了框架设计的价值：**公共流程保证调度接口的调用顺序，算法实现决定公平性、优先级和候选组织方式。**

##### 6.3 初始化选择与运行中切换的区别

本实验通过 `sched_init()` 在启动阶段选择算法，此时运行队列处于初始化阶段，便于建立对应的数据结构。

若进一步实现运行中的动态切换，还需要在保护队列状态的条件下，收集已有候选进程，初始化新算法的数据结构，重新建立队列归属，并处理时间片和算法参数的转换。

因此，当前框架已经提供了清晰的算法替换入口；在此基础上继续扩展动态切换或多核调度时，可以围绕队列迁移、并发保护和负载分配逐步完善。