# 操作系统实验报告
## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab6：进程调度 |
| **小组成员** | 2411033-季艾佳、2412102-聂海丽、2413346-易响 |
| **完成日期** | 2026-12-13|

### 小组分工

| 成员 | 负责的练习/模块 |
|---|---|
| 2413346-易响 | 模块二：RR 调度算法五个接口与 `default_sched_class`；RR 六项分析题；实验目的、环境、整体思路、原理对应、总结等公共章节；整体报告框架 |
| 2412102-聂海丽 | 模块三：Stride Scheduling 六个函数与 `stride_sched_class`；比例关系、溢出证明与 `BIG_STRIDE` 选择分析 |
| 2411033-季艾佳 | 模块一：`alloc_proc()`、`interrupt_handler()` 更新与调度框架衔接；模块一理解题与流程图；完整 Challenge 1；最终统一测试、截图和报告合并 |

---

## 一、实验目的

本实验的主要目的是：

1. 理解操作系统的调度管理机制：进程状态、就绪队列、时间片、`need_resched`、抢占时机和上下文切换之间的关系。
2. 熟悉 ucore 的调度器框架：`struct sched_class`、`struct run_queue`、`sched_init()`、`wakeup_proc()`、`schedule()` 如何把“通用调度流程”和“具体调度策略”分开。
3. 实现缺省的 Round-Robin（RR）调度算法：完成运行队列初始化、入队、出队、选择下一进程和时钟节拍处理五个接口，并接入 `default_sched_class`。
4. 理解 Stride Scheduling 的优先级比例份额思想：用虚拟时间 `lab6_stride` 和斜堆选择最小 stride 的进程，并处理 32 位无符号回绕、优先级为零等边界。
5. 通过 RR 与 Stride 的对比，以及 Challenge 1 的其他基本算法，理解不同调度策略在响应时间、周转时间、公平性和适用范围上的差异。
6. 从整体框架角度理解调度类的接口契约、算法切换位置，以及多算法共存时“只改策略、不改框架”的工程约束。
7. 体验用 AI 辅助完成操作系统代码的 spec 设计、提示词迭代、代码核对与真实测试验证。

---

## 二、实验环境

### 2.1 AI 工具与模型

| 成员 | AI 编程工具 | 底层模型 | 备注 |
|------|------------|---------|------|
| 2413346-易响 | DeepSeek Harness（Web GUI） | DeepSeek-V4-Flash（本机模型标识 `deepseek-flash`） | |
| 2412102-聂海丽 | Claude Code（终端 Agent） | DeepSeek-V4-Flash |  |
| 2411033-季艾佳 | Cline（VS Code 插件） | GPT-6.1 | |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面。
- **底层模型**：指该工具使用的大语言模型及版本。


---

## 三、实验整体逻辑分析

### 3.1 本章节的逻辑主线

Lab5 结束时，系统已经能创建用户进程、进入用户态、通过系统调用获得内核服务，并完成进程的创建、退出和回收；但调度部分仍然把“策略”写死在 `schedule()` 里——它直接遍历 `proc_list`，找到第一个 `PROC_RUNNABLE` 的进程就运行。Lab6 要解决的核心问题是：

> **把“怎么调度”从“调度框架”里剥离出来，让内核只负责通用的入队、选择、出队和切换流程，具体策略由可替换的调度类实现。**

围绕这条主线，Lab6 增加了三样东西：

1. **调度类 `struct sched_class`**：把初始化、入队、出队、选择下一进程、时钟节拍五个操作组织成函数指针；
2. **运行队列 `struct run_queue`**：同时提供链表 `run_list` 和斜堆根 `lab6_run_pool`，分别服务 RR 和 Stride；
3. **PCB 中的调度字段**：`rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority`，让进程能记录自己属于哪个队列、还剩多少时间片、优先级和虚拟时间。

从整体框架看，Lab6 的改造可以概括为“一个结构体、一套接口、一条调用链”：

```text
struct sched_class  →  五个函数指针  →  RR / Stride / 扩展算法
struct run_queue    →  链表 + 斜堆   →  策略自己的就绪队列
schedule()          →  入队 → 选择 → 出队 → 切换
```

### 3.2 功能的逐步实现与顺序

本章按“先让框架可用，再用最简单策略验证框架，最后实现带优先级份额的策略”的顺序展开：

1. **模块一：更新 PCB 初始化与时钟中断，核对框架衔接。**
   先做这一步，是因为 RR 和 Stride 都依赖已初始化的 `run_link`、`time_slice`、`lab6_run_pool` 等字段；如果这些字段未初始化，第一次入队就可能操作未定义的链表/斜堆节点。同时，只有 `interrupt_handler()` 把每个 tick 交给 `sched_class_proc_tick(current)`，时间片才会被消耗，`need_resched` 才有可能被设置。模块一是后续两个算法的运行前提。

2. **模块二：实现 RR。**
   RR 只需要一条链表，是最适合用来验证调度框架的策略：如果 RR 能让 `priority` 程序中的五个子进程交替运行、时间片耗尽后重新排队，就说明 `sched_init()`、`enqueue`、`pick_next`、`dequeue`、`proc_tick` 这条链已经打通。RR 同时提供 `default_sched_class`，与 Stride 的类对象一起满足链接和测试对两个类的要求。

3. **模块三：实现 Stride。**
   Stride 复用同一套框架，但把就绪队列换成斜堆，把“队首”换成“stride 最小的进程”，并在 `pick_next()` 中按 `BIG_STRIDE / priority` 推进虚拟时间。它依赖 RR 已经验证过的框架语义（选择后由框架出队、tick 只设置标记），但额外引入优先级、比例份额和 32 位回绕问题。

4. **Challenge 1：增加 FIFO、SJF、静态优先级等算法并做定量比较。**
   扩展算法放在最后，是因为比较需要稳定的框架、可重复的负载和统一的测量口径；同时要保留 RR/Stride 的接口与测试兼容性，不能在扩展时破坏基础评分。

依赖关系可以概括为：

```text
模块一：PCB 字段 + 时钟节拍 + 框架衔接
        │
        ├──> 模块二：RR（链表、时间片轮转）
        │        │
        │        └──> 提供 default_sched_class，验证框架
        │
        └──> 模块三：Stride（斜堆、优先级、比例份额）
                 │
                 └──> 与 RR 共存，由 sched_init() 选择

模块二、模块三稳定后 ──> Challenge 1：FIFO / SJF / 静态优先级 + 比较
```

### 3.3 一次调度的完整流程

以 RR 为例，一次“时钟中断触发 → 进程切换”的流程如下（C 在模块一中还会给出更详细的流程图）：

```text
时钟中断 IRQ_S_TIMER
  → clock_set_next_event()          安排下一次时钟事件
  → ticks++                         累计节拍
  → sched_class_proc_tick(current)
      → 当前类为 RR：RR_proc_tick()
          → current->time_slice--
          → 若 time_slice == 0：current->need_resched = 1
  → trap 返回前检查 need_resched
      → schedule()
          → current->need_resched = 0
          → 若 current 仍为 PROC_RUNNABLE：
                sched_class_enqueue(current)   // 放回队尾
          → next = sched_class_pick_next()     // RR：取队首
          → 若 next != NULL：
                sched_class_dequeue(next)      // 从队列摘除
            否则 next = idleproc
          → next->runs++
          → 若 next != current：proc_run(next) // 切换上下文
```

这里有两个关键设计：

- **`proc_tick()` 只做“记账”，不直接调用 `schedule()`。** 中断处理函数不应该在中断上下文里嵌套一次完整调度；它只设置 `need_resched`，由内核在合适的返回路径上统一调度。
- **`pick_next()` 只“选择”，不“删除”。** 框架在拿到 `next` 后会立即 `dequeue(next)`；如果 `pick_next()` 内部已经删除，框架就会重复出队，破坏链表和 `proc_num`。

---

## 四、实验内容与实现：

### 功能模块一：调度器框架准备、代码更新与理解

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


##### 第一次迭代

**最终结果：**

本次实现及验证状态如下：

- **已完成的实现：** `alloc_proc()` 保留原有初始化，补齐运行队列指针、链表节点、时间片、斜堆节点、stride 和默认优先级；`interrupt_handler()` 保留其他中断处理，在每次时钟中断中设置下一次时钟事件、更新 `ticks`，并在 `current` 有效时调用 `sched_class_proc_tick(current)`。此前读取的分支代码已包含这些更新。

**关键改进点总结：**

第一版已明确保留前序实验初始化、完整初始化六个调度字段，以及每个时钟节拍都交给调度框架处理。实现中去掉了原来每隔 100 ticks 直接设置 `need_resched` 的逻辑，使时间片处理由具体调度算法负责。


### 功能模块一任务三：理解调度器框架的实现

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


### 功能模块二 Round Robin 调度算法

**负责人：** 2413346-易响

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/schedule/default_sched.c，//lab6 function2 区域
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);

struct sched_class default_sched_class;
```
**功能说明：**

**模块在系统中的作用：**

RR（时间片轮转）为每个就绪进程分配一个时间片，就绪进程按到达顺序排成一条双向链表。调度器每次选择队首进程运行；进程用完时间片后，如果仍可运行，就重新回到队尾。这样每个进程都能在有限等待时间内获得一次运行机会，长期来看各进程获得的 CPU 时间大致均等。

RR 不区分优先级：PCB 中的 `lab6_priority` 在 RR 下不参与选择。优先级份额是模块三 Stride 的任务；RR 的“公平”是“每个进程机会均等”，不是“按权重分配”。

**本模块与框架的关系：**

| 框架对象/函数 | RR 中的使用方式 |
|---|---|
| `struct run_queue.run_list` | RR 的就绪队列链表头（哨兵结点） |
| `struct run_queue.proc_num` | 当前就绪进程数，入队加一、出队减一 |
| `struct run_queue.max_time_slice` | 时间片上限，`RR_init()` 设置为 `MAX_TIME_SLICE` |
| `struct proc_struct.run_link` | 进程挂在 `run_list` 上的链表结点 |
| `struct proc_struct.rq` | 进程当前所属的运行队列；出队后置 `NULL` |
| `struct proc_struct.time_slice` | 剩余时间片，入队时补充，tick 时递减 |
| `struct proc_struct.need_resched` | 时间片耗尽时置一，通知框架调度 |
| `sched_class_enqueue/dequeue/pick_next` | `sched.c` 中的包装函数，最终调用本模块的五个接口 |
| `sched_class_proc_tick` | 时钟中断入口，最终调用 `RR_proc_tick()` |

`RR_pick_next()` 返回队首进程但不删除；`schedule()` 随后调用 `sched_class_dequeue(next)` 完成删除。`RR_proc_tick()` 只递减时间片并设置 `need_resched`，不直接调用 `schedule()`。`enqueue`/`dequeue` 由框架在关中断的保护下调用（`sched.h` 的注释把它抽象为 `rq_lock` 语义），因此本模块不自己加锁。

**五个接口的分工：**

| 函数 | 定位 | 关键产出 |
|---|---|---|
| `RR_init()` | 初始化运行队列 | 空链表、`proc_num = 0`、`max_time_slice = MAX_TIME_SLICE` |
| `RR_enqueue()` | 进程进入就绪队列 | 队尾插入、补时间片、`proc->rq = rq`、`proc_num++` |
| `RR_dequeue()` | 进程离开就绪队列 | 摘除结点、`proc_num--`、`proc->rq = NULL` |
| `RR_pick_next()` | 选择下一个进程 | 队首指针；空队列 `NULL`；不删除 |
| `RR_proc_tick()` | 消耗时间片 | `time_slice--`；耗尽时 `need_resched = 1` |

**主要场景：**

| 场景 | 触发路径 | 期望结果 |
|---|---|---|
| 新进程就绪 | `do_fork → wakeup_proc → sched_class_enqueue` | 进程插入队尾，获得完整时间片 |
| 时间片耗尽 | 时钟中断 → `RR_proc_tick` → `need_resched` | 当前进程若仍可运行，`schedule()` 把它放回队尾 |
| 主动让出 | `do_yield → schedule` | 当前进程重新入队，选择下一个队首 |
| 进程阻塞 | `do_wait/do_sleep → schedule` | 阻塞进程不再入队，选择其他进程或 idle |
| 队列为空 | `pick_next` 返回 `NULL` | `schedule()` 选择 `idleproc` |
| 进程退出 | `do_exit → schedule` | 僵尸进程不入队，资源由父进程回收 |


#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

1. `RR_init()`

以下是根据本次实现过程整理的最终提示词：

````markdown
[PROMPT]
我正在完成 RISC-V 教学操作系统 ucore 的 Lab6，负责功能模块二：Round Robin 调度算法。
现在实现 kern/schedule/default_sched.c 中的 RR_init()。

实现方式：
- 先读 sched.h、proc.h、list.h 和 tools/test_lab6.c，确认 run_queue 的字段、MAX_TIME_SLICE 和测试对 init 的要求。
- 在真实文件中只填写 RR_init()，保留 //lab6 function2 标记，把 YOUR CODE 换成 2413346。
- 输出完整函数，不省略；关键初始化写中文注释。
- 完成后执行 make，确认 default_sched.c 能编译。

[RELY]
可以依赖的东西：
- struct run_queue 定义于 kern/schedule/sched.h，字段为 run_list、proc_num、max_time_slice、lab6_run_pool。
- MAX_TIME_SLICE 定义为 5，位于 sched.h。
- list_init(list_entry_t *elm) 来自 libs/list.h。
- assert() 来自 kern/debug/assert.h。
- tools/test_lab6.c 会把 struct run_queue 清零后直接调用 init，并断言 proc_num == 0、max_time_slice == MAX_TIME_SLICE。
- RR 只使用 run_list，不使用 lab6_run_pool。

[GUARANTEE]
必须交付：
1. 完整的 static void RR_init(struct run_queue *rq)。
2. run_list 初始化为空链表，proc_num = 0，max_time_slice = MAX_TIME_SLICE。
3. 不改动 lab6_run_pool，不提前把任何进程加入队列。
4. 保留 //lab6 function2 注释和学号 2413346。

[SPECIFICATION]
RR_init(rq)
  Pre-Condition：
  - rq 非空。
  - max_time_slice 可能已由 sched_init() 设置，也可能是 memset 清零的临时队列。

  Post-Condition：
  - rq->run_list 的 next/prev 都指向自身，表示空队列。
  - rq->proc_num == 0。
  - rq->max_time_slice == MAX_TIME_SLICE。

  Case 1：测试用清零的临时 run_queue。
  - 仍必须得到 max_time_slice == MAX_TIME_SLICE，不能假定调用者已经设置。

  Case 2：框架正常初始化。
  - 重复设置 max_time_slice 为同一个值，没有副作用。

  Requirements：
  - 断言 rq != NULL。
  - 不修改 lab6_run_pool，避免误清空 Stride 的堆根。
  - 不在这里入队任何进程，也不修改其他进程的字段。
  - 验收：init 后 proc_num == 0、max_time_slice == MAX_TIME_SLICE、run_list 为空。
````

#### 实现迭代过程

本模块的五个接口和类对象共完成 1 次代码生成，随后经历 2 次构建/验证迭代。功能逻辑一次成型，两次修正分别发生在“基线链接”和“结果解释”层面，没有出现运行期的队列状态机错误。

---

##### 第一次迭代

**生成内容：**

按 `//lab6 function2` 区域生成 `RR_init()`、`RR_enqueue()`、`RR_dequeue()`、`RR_pick_next()`、`RR_proc_tick()` 和 `default_sched_class`，保留标记并填写学号 `2413346`。

**静态核对：**

1. **`RR_init()` 必须设置 `max_time_slice`。**
   最初的想法是“框架在 `sched_init()` 里已经设过 `rq->max_time_slice = MAX_TIME_SLICE`，`RR_init()` 可以只初始化链表”。但 `tools/test_lab6.c` 会把一个 `memset` 清零的 `run_queue` 直接交给 `init`，然后断言 `max_time_slice == MAX_TIME_SLICE`。如果 `init` 不设置，测试会直接失败。因此把“设置 `max_time_slice`”写进 `RR_init()` 的职责。

2. **`RR_pick_next()` 不能删除队首。**
   如果 `RR_pick_next()` 内部先 `list_del_init()` 再返回，`schedule()` 随后又会调用 `sched_class_dequeue(next)`，同一结点被删除两次，链表和 `proc_num` 都会错。因此 `pick_next` 只返回指针，删除交给框架。

3. **重复入队/重复出队要有保护。**
   进程被选中运行后已经出队，`schedule()` 在它仍可运行时又会把它重新入队；如果中途有别的路径再次入队，`run_link` 会被插入两次。用 `list_empty(&proc->run_link)` 和 `proc->rq != rq` 做守卫，比直接 `assert` 更适合“边界情况要正确处理”的要求。

**结果：** 代码结构一次成型；静态核对后补充了断言和中文注释，没有运行期逻辑返工。

---

##### 第二次迭代

**遇到的问题：**

- **现象**：`make` 在链接阶段报
  `undefined reference to 'default_pmm_manager'`，整机无法生成 `bin/kernel`。
- **原因**：`kern/mm/pmm.c` 的 `init_pmm_manager()` 引用 `default_pmm_manager`，但 Lab6 迁移时 `kern/mm/default_pmm.c` 只拷回了 `best_fit_*` 函数，遗漏了 `const struct pmm_manager default_pmm_manager` 对象。这是前序实验代码迁移的遗漏，不是 RR 代码的问题；B 在模块三报告中也记录过同一现象。
- **处理**：按 Lab5 的同一组 best-fit 函数补回 `default_pmm_manager` 定义，保持分配算法语义不变，并在该处加“基线修复”注释。补回后 `make` 通过，`make grade` 得到 `Total Score: 60/60`，RR 和 Stride 两项均为 OK。

**提示词/规格调整：**

- 在提示词的任务段中明确“基线缺失单独修复并加注释”，避免把内存管理符号混进 RR 实现；
- 在提示词的规格段中把“只改 `default_sched.c`”与“基线修复单独标注”分开；
- 该修复不改变 RR 的接口和语义，也不影响 Stride。

**结果：** 编译、链接通过；RR 和 Stride 的注入测试都能运行。

---

##### 第三次迭代

**运行结果：**

- `make grade`：`Total Score: 60/60`，`RR Scheduler: OK`，`Stride Scheduler: OK`；
- QEMU 运行 `priority`：`sched class: RR_scheduler`，五个子进程 `acc` 约为 192000～260000，`sched result: 1 1 1 1 1`。

**分析与处理：**

第一次看到 `sched result: 1 1 1 1 1` 时，容易误以为“优先级没有生效，是 bug”。但 RR 本来就不使用 `lab6_priority`：父进程把优先级设为 6、子进程分别设为 1～5，这些值只在 Stride 下参与步长计算；RR 对每个进程一视同仁，所以五个子进程的 `acc` 大致相等，`sched result` 为 `1 1 1 1 1` 正是 RR 的正确现象。这里不需要改代码，而是要在报告中把“算法语义”和“观测结果”对应起来；真正体现优先级比例的是 Stride 的运行结果（由 B 分析）。

**结果：** QEMU 下 RR 表现为各进程均等轮转，符合算法预期。

---

**关键改进点总结：**

1. `RR_init()` 自己设置 `max_time_slice`，满足“清零临时队列也能初始化”的验收要求；
2. `RR_enqueue()` 用 `list_empty(&proc->run_link)` 防重复入队；
3. `RR_dequeue()` 用 `proc->rq != rq` 防重复出队；
4. `RR_pick_next()` 只选择不删除，与框架的“选择后出队”分工一致；
5. `RR_proc_tick()` 只设置 `need_resched`，不嵌套调度；
6. 每个函数和关键分支都写了中文注释，便于 C 合并和队友 review；
7. 发现并修复了基线缺失的 `default_pmm_manager`，并在报告中明确标注其归属。


### 功能模块二分析题：RR 调度

#### 分析题 1：提交本任务使用的完整 prompt，并说明如何从 spec 得到该提示词

完整 prompt 见 `report/prompt_A.md`；报告 4.2.3 只说明提示词文件的位置和组织，正文不重复粘贴提示词。提示词不是一次写成的，而是按下面的顺序从 spec 推导出来：

1. **从指导书确定“做什么”**：功能模块二要求 RR 的五个接口，并明确 `RR_init` 初始化队列、`RR_enqueue`/`RR_dequeue` 维护可运行进程、`RR_pick_next` 选队首、`RR_proc_tick` 消耗时间片；还要定义 `default_sched_class` 接入框架。
2. **从分工文档确定“边界”**：A 只负责 `default_sched.c`，不改 `sched.c` 的算法选择（C 管），不改 `default_sched_stride.c`（B 管），两个类对象要共存。
3. **从 `sched.h`/`proc.h` 确定“依赖”**：`MAX_TIME_SLICE`、`run_list`、`proc_num`、`max_time_slice`、`run_link`、`rq`、`time_slice`、`need_resched`、`le2proc` 这些真实字段和宏写进提示词的依赖段。
4. **从 `list.h` 确定“怎么操作链表”**：用 `list_init`、`list_add_before`、`list_del_init`、`list_empty`、`list_next`，不手写指针。
5. **从 `sched.c` 确定“调用顺序”**：`schedule()` 先重新入队当前进程，再 `pick_next`，再 `dequeue`，最后 `proc_run`；因此 `pick_next` 不能删除，`proc_tick` 不能直接调度。
6. **从 `tools/test_lab6.c` 确定“验收条件”**：类名 `RR_scheduler`、清零队列的 `max_time_slice`、mock 进程的时间片重置、`proc_tick` 的 `need_resched`、`dequeue` 后 `proc_num` 归零。
7. **按 Lab4 成员 B 的四段式提示词结构组织**：任务段写任务和修改范围，依赖段给真实接口和调用约定，交付物段锁定必须交付的函数/对象，规格段逐函数写 Pre/Post、Case、Requirements 和验收。
8. **生成后逐条核对**：先静态对照 spec，再编译、注入测试、QEMU 观察；发现问题时优先判断是“实现问题”还是“基线/观测问题”，再决定是否调整提示词。

这样得到的 prompt 不是“让 AI 随便写一个 RR”，而是把接口、数据结构、调用顺序、边界和验收条件都固定下来，生成结果更容易一次接近正确，也更容易 review。

#### 分析题 2：比较一个 Lab5 和 Lab6 中都存在但实现不同的函数

选择 `wakeup_proc()`，并对比 `schedule()`。

**Lab5 的实现（FIFO 风格，直接扫描 `proc_list`）：**

```c
void wakeup_proc(struct proc_struct *proc)
{
    assert(proc->state != PROC_ZOMBIE);
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        if (proc->state != PROC_RUNNABLE)
        {
            proc->state = PROC_RUNNABLE;
            proc->wait_state = 0;
        }
        else
        {
            warn("wakeup runnable process.\n");
        }
    }
    local_intr_restore(intr_flag);
}
```

Lab5 的 `wakeup_proc()` 只改状态，不把进程放进任何队列；`schedule()` 直接遍历 `proc_list`，从当前进程的下一个结点开始找第一个 `PROC_RUNNABLE` 的进程：

```c
void schedule(void)
{
    ...
    current->need_resched = 0;
    struct proc_struct *next = idleproc;
    list_entry_t *start = (current == idleproc) ? &proc_list : &current->list_link;
    list_entry_t *le = start;
    do
    {
        le = list_next(le);
        if (le != &proc_list)
        {
            struct proc_struct *proc = le2proc(le, list_link);
            if (proc->state == PROC_RUNNABLE)
            {
                next = proc;
                break;
            }
        }
    } while (le != start);
    next->runs++;
    if (next != current)
    {
        proc_run(next);
    }
    ...
}
```

**Lab6 的实现（调度类 + 运行队列）：**

```c
void wakeup_proc(struct proc_struct *proc)
{
    assert(proc->state != PROC_ZOMBIE);
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        if (proc->state != PROC_RUNNABLE)
        {
            proc->state = PROC_RUNNABLE;
            proc->wait_state = 0;
            if (proc != current)
            {
                sched_class_enqueue(proc);
            }
        }
        else
        {
            warn("wakeup runnable process.\n");
        }
    }
    local_intr_restore(intr_flag);
}
```

Lab6 的 `schedule()` 不再遍历 `proc_list`，而是：

```c
current->need_resched = 0;
if (current->state == PROC_RUNNABLE)
{
    sched_class_enqueue(current);
}
struct proc_struct *next = sched_class_pick_next();
if (next != NULL)
{
    sched_class_dequeue(next);
}
else
{
    next = idleproc;
}
next->runs++;
if (next != current)
{
    proc_run(next);
}
```

**差异对比：**

| 项目 | Lab5 | Lab6 |
|---|---|---|
| 就绪进程组织 | 没有运行队列，进程都在 `proc_list` 中 | `struct run_queue`，RR 用链表，Stride 用斜堆 |
| `wakeup_proc()` | 只改状态 | 改状态，并在 `proc != current` 时 `sched_class_enqueue(proc)` |
| `schedule()` 选择方式 | 从当前结点开始扫描 `proc_list`，找第一个 `RUNNABLE` | `sched_class_pick_next()`，由具体算法决定 |
| 出队 | 没有显式出队，选中即运行 | `sched_class_dequeue(next)` 从运行队列摘除 |
| 策略扩展 | 固定 FIFO 风格 | 通过 `sched_class` 支持 RR、Stride 等 |

**为什么需要这个改动：**

Lab6 的 `pick_next()` 只会在运行队列里选进程。如果 `wakeup_proc()` 仍沿用 Lab5 的写法，只把状态改成 `PROC_RUNNABLE` 而不入队，那么被唤醒的进程对 `pick_next()` 来说“不存在”：它永远选不到，进程会一直停在 `RUNNABLE` 却得不到 CPU。极端情况下，其他进程都睡眠、只剩这个被唤醒的进程时，`schedule()` 会一直选到 `idleproc`，系统看起来像“卡住”。

**不修改可能产生的问题：**

1. **唤醒丢失**：`do_wait()` 唤醒父进程、`do_fork()` 唤醒子进程等路径都可能调用 `wakeup_proc()`；不入队就意味着唤醒无效。
2. **RR/Stride 失效**：如果两个函数都沿用 Lab5 版本，`wakeup_proc()` 不入队、`schedule()` 扫描 `proc_list`，RR/Stride 的类接口只在测试里被调用，真实运行既没有运行队列也没有斜堆，Stride 完全无效，RR 退化成 Lab5 的扫描式 FIFO。如果只改 `wakeup_proc()`、不改 `schedule()`，进程会被入队，但 `schedule()` 不调用 `pick_next()`/`dequeue()`，运行队列只增不减，`proc_num`、`time_slice` 和真实状态对不上，RR 仍然不能按时间片轮转。
3. **重复入队风险**：Lab6 的 `wakeup_proc()` 用 `proc != current` 排除“当前正在运行的进程”，因为当前进程会在 `schedule()` 里根据状态重新入队；如果不加这个判断，当前进程可能被入队两次。
4. **状态与队列不一致**：`proc->rq`、`run_link`、`proc_num` 都可能与真实链表不一致，后续 `dequeue` 会破坏链表或触发断言。

因此，`wakeup_proc()` 的“改状态 + 入队”和 `schedule()` 的“重新入队 → 选择 → 出队 → 切换”是 Lab6 框架不可分割的一部分，不是可选优化。

#### 分析题 3：RR 代码如何实现五个接口、关键链表操作和边界情况

**五个接口的实现要点：**

| 接口 | 实现要点 |
|---|---|
| `RR_init` | `list_init()` 建空链表；`proc_num = 0`；`max_time_slice = MAX_TIME_SLICE`；不改 `lab6_run_pool` |
| `RR_enqueue` | 重复入队检查；`list_add_before()` 插队尾；时间片无效时重置；`proc->rq = rq`；`proc_num++` |
| `RR_dequeue` | `proc->rq != rq` 守卫；`list_del_init()` 摘除；`proc_num--`；`proc->rq = NULL` |
| `RR_pick_next` | 空队列返回 `NULL`；`le2proc(list_next(&rq->run_list), run_link)` 取队首；不删除 |
| `RR_proc_tick` | `time_slice--`；耗尽时 `need_resched = 1`；不直接调度 |

**关键链表操作：**

1. **`list_init(&rq->run_list)`**：让哨兵的 `next`/`prev` 指向自己。空队列时 `list_empty()` 为真，`list_next()` 返回哨兵本身，不会误取到无效进程。
2. **`list_add_before(&rq->run_list, &proc->run_link)`**：`run_list` 是哨兵，插到哨兵之前就是插到队尾。这样新进程不会插到队首，保证“先来先服务、时间片轮转”的顺序。
3. **`list_del_init(&proc->run_link)`**：从链表摘除后把结点重新初始化。相比 `list_del()`，`list_del_init()` 让 `run_link` 回到“自环”状态，下一次 `list_empty()` 为真，可以安全地再次入队。
4. **`le2proc(list_next(&rq->run_list), run_link)`**：`list_next()` 给的是 `list_entry_t *`，`le2proc()` 通过成员偏移把它转回 `proc_struct *`。这要求 `run_link` 确实是 `proc_struct` 的成员，且结点确实挂在 RR 的链表上。

**边界情况的处理：**

- **空队列**：`pick_next` 返回 `NULL`，`schedule` 用 `idleproc` 兜底；`dequeue` 不会在空队列上被调用。
- **重复入队**：`run_link` 非空直接返回，避免同一结点插入两次、`proc_num` 重复加一。
- **重复出队**：`proc->rq != rq` 直接返回；被选中运行的进程已经出队、`rq` 为 `NULL`，再次出队不会破坏链表。
- **时间片为 0 或非法**：入队时重置为 `max_time_slice`；时间片为 0 的进程不会“刚入队就被立刻踢出”。
- **时间片耗尽**：`proc_tick` 只设置 `need_resched`；`schedule` 在中断返回路径上执行，当前进程如果仍可运行会被重新入队到队尾，实现轮转。
- **idleproc**：框架的 `sched_class_enqueue()` 排除 `idleproc`，RR 不需要单独处理；`idleproc` 的 tick 由 `sched_class_proc_tick()` 直接设置 `need_resched`。
- **初始化**：`RR_init()` 设置 `max_time_slice`，满足测试对清零临时队列的要求；`alloc_proc()` 已初始化 `run_link`，因此第一次入队时 `list_empty()` 判断有效。

#### 分析题 4：结合 `make grade` 和 QEMU 结果，描述 RR 调度现象

原始输出见第五节。这里保留关键结果和现象解释。

**`make grade` 的关键结果：**

```text
RR Scheduler:       OK
Stride Scheduler:   OK
check output:       OK
Total Score: 60/60
```

`RR Scheduler: OK` 说明注入测试对类名、`init`、`enqueue`、`pick_next`、`proc_tick`、`dequeue` 的检查全部通过；`Total Score: 60/60` 说明 `priority` 程序功能输出和公共初始化输出也通过。这个分数只覆盖评分脚本检查的项目，不代表 Challenge 1 或多核等扩展要求已经完成。

**QEMU 运行 `priority` 的关键输出：**

```text
sched class: RR_scheduler
...
child pid 4, acc 244000, time 2010
child pid 5, acc 204000, time 2020
child pid 6, acc 200000, time 2030
child pid 7, acc 192000, time 2040
child pid 3, acc 260000, time 2050
...
sched result: 1 1 1 1 1
all user-mode processes have quit.
init check memory pass.
```

**现象描述：**

1. **`sched class: RR_scheduler`**：`sched_init()` 选择 `default_sched_class`，说明系统实际运行的是 RR，而不是只在测试里调用了一次 RR 接口。
2. **五个子进程都运行了约 2 秒**：`time` 从 2010 到 2070 ms，接近 `priority.c` 的 `MAX_TIME = 2000 ms`；每个子进程都完成了自己的计数循环，没有某个进程被饿死。
3. **`acc` 大致相等**：pid 3～7 的 `acc` 分别为 260000、244000、204000、200000、192000。`acc` 是 `spin_delay()` 循环的计数，不是精确 CPU 时间，但可以作为“完成工作量”的代理；五个进程在同一量级，说明 RR 让它们均等地获得了 CPU。
4. **`sched result: 1 1 1 1 1`**：`priority.c` 用 `(status[i] * 2 / status[0] + 1) / 2` 做归一化，五个值都落在 1 附近，说明 RR 不按优先级分配份额。父进程虽然把优先级设为 6、子进程设为 1～5，但这些优先级只在 Stride 中参与 `BIG_STRIDE / priority` 的步长计算，RR 根本不读 `lab6_priority`，所以“优先级 1～5 却得到相同份额”是正确现象，不是 bug。
5. **少量差异来自启动顺序**：pid 3、4 的 `acc` 略高，是因为它们先被 fork、先进入就绪队列，在测量窗口内多跑了少量时间片；pid 5～7 后加入，且父进程在 fork 期间也参与调度。差异在 1～2 个时间片的量级，符合 RR 的预期，而不是优先级造成的系统性差异。
6. **`all user-mode processes have quit.` 和 `init check memory pass.`**：子进程正常退出、父进程 `wait` 回收，说明调度切换没有破坏进程生命周期；最后的 `initproc exit.` panic 是 ucore 在 initproc 退出时的正常收尾行为。

**与 Stride 的对比：** Stride 下 `priority` 的 `sched result` 会随优先级单调增大，说明 Stride 会按优先级分配份额；RR 的 `1 1 1 1 1` 与它形成对照，正好说明“RR 公平但不分权重”。两者不是谁对谁错，而是策略目标不同。


#### 分析题 5：RR 的优缺点与时间片大小的影响

**优点：**

1. **公平**：每个就绪进程每轮最多等待 `(n-1) * q` 就能获得一次运行机会（`n` 为就绪进程数，`q` 为时间片），不会像固定优先级那样饿死低优先级进程。
2. **实现简单**：只需要一条链表，入队/出队/选择都是 O(1)，不需要排序或堆。
3. **响应时间有上界**：对交互式进程来说，最坏等待时间是可估计的，适合分时系统。
4. **适合通用场景**：不需要知道进程的 CPU burst 或优先级，负载变化时行为稳定。

**缺点：**

1. **不区分优先级和权重**：所有进程机会均等，无法表达“重要进程多拿 CPU”的需求；本实验的 `priority` 在 RR 下得到 `1 1 1 1 1` 就是直接体现。
2. **不区分 CPU 密集型和 I/O 密集型**：CPU 密集型进程会一直用完时间片，I/O 密集型进程经常阻塞；RR 不给 I/O 密集型额外补偿，交互响应可能不如多级反馈队列。
3. **上下文切换开销**：时间片越小，切换越频繁，保存/恢复寄存器、切换页表、污染 cache/TLB 的成本越高。
4. **没有实时性保证**：RR 只保证“最终会运行”，不保证截止时间；实时系统需要 RM/EDF 等策略。
5. **短时间片下吞吐量下降**：大量时间花在调度和切换上，有效计算时间减少。

**时间片大小的影响：**

| 时间片 `q` | 响应时间 | 切换开销 | 吞吐量 | 极端情况 |
|---|---|---|---|---|
| 很小（接近切换开销） | 好，进程很快被轮转 | 高，可能占主导 | 低 | 大部分时间在切换 |
| 适中（远大于切换开销） | 可接受 | 低 | 高 | 分时系统常用 |
| 很大（趋近无穷） | 差，先来的进程长期占用 | 很低 | 高 | 退化为 FCFS/FIFO |

**本实验的参数：** `MAX_TIME_SLICE = 5`，每个 tick 约 10 ms（时钟约 100 Hz），所以一个时间片约 50 ms。对 `priority` 的 2 秒测量窗口来说，每个子进程大约能经历几十个时间片，足以观察到轮转；窗口再短，启动顺序造成的偏差会更明显。时间片的选择没有绝对最优，要综合响应时间、切换开销、cache 行为和负载特征。

**适用场景：** RR 适合交互式分时系统、负载中进程行为相近且不需要优先级的场景；如果需要优先级/比例份额，应该用 Stride、加权 RR 或多级反馈队列；如果需要截止时间保证，应该用实时调度算法。

#### 分析题 6：拓展思考——优先级 RR 与多核

**（1）如果要让 AI 生成支持优先级的 RR 调度器，提示词应如何修改？**

需要在提示词的任务、依赖、交付物和规格部分中增加以下要求：

1. **明确优先级方向**：`lab6_priority` 越大表示优先级越高（与 `lab6_set_priority()` 的语义一致），0 按 1 处理；说明同级进程之间的顺序。
2. **明确就绪队列结构**：选择一种可实现的方案，例如：
   - **按优先级排序的单链表**：`enqueue` 按优先级插入到合适位置，`pick_next` 取队首；同级按到达顺序（FIFO）或轮转。
   - **多级队列**：每个优先级一个链表（或一个 RR 队列），`pick_next` 从最高非空队列取队首；同级 RR。
   - **优先级 + 时间片权重**：高优先级进程时间片可以更大，或每次获得更多连续时间片；要说明是否抢占。
3. **明确抢占规则**：新进程入队时，如果优先级高于当前进程，是否立即设置 `need_resched`？如果不抢占，高优先级进程最多等一个时间片；如果抢占，要在 `enqueue` 中比较优先级并设置标记。
4. **明确饥饿与老化**：纯优先级 RR 可能饿死低优先级进程；提示词要说明是否加 aging（等待时间越长优先级临时提升）、提升步长和上限，或者明确“本实现不处理饥饿，仅作为教学对比”。
5. **明确不变量**：每个优先级的 `proc_num` 如何维护；`run_link` 只能在一个队列中；`dequeue` 要能找到正确队列；优先级改变时（如果支持）如何重新入队。
6. **明确测试**：不同优先级、同优先级、动态改优先级、长时间运行下低优先级是否饿死；用 `priority` 或自定义负载比较份额。
7. **类名和接口**：仍然实现 `struct sched_class` 的五个接口；如果新增多级队列，`run_queue` 需要扩展字段（例如 `list_entry_t run_list[MAX_PRIO]`、`unsigned int proc_num[MAX_PRIO]`），并在提示词中给出结构体修改和初始化要求。

一个可直接追加到提示词的片段示例：

```text
在 RR 的基础上支持优先级：
- lab6_priority 越大优先级越高，0 按 1 处理；
- 使用 32 个优先级的就绪队列数组，每个队列内部 RR；
- enqueue 把进程放入 lab6_priority 对应的队尾，并维护该队列计数；
- pick_next 从最高非空队列取队首；同级按到达顺序轮转；
- 高优先级进程入队时，如果当前进程优先级更低，设置 need_resched = 1；
- 说明是否实现 aging；如果不实现，明确低优先级可能饥饿的局限；
- 给出 run_queue 结构扩展、init/enqueue/dequeue/pick_next/tick 的完整实现和测试方案。
```

**（2）当前实现是否支持多核调度？**

不支持。原因如下：

1. **全局单运行队列**：`sched.c` 中只有一个 `static struct run_queue __rq`，`rq` 是全局指针；所有 CPU 共享同一个就绪队列，无法做到 per-CPU 队列和本地化调度。
2. **全局 `current`/`idleproc`**：当前 ucore 只有一个 `current` 和一个 `idleproc`，没有“每个 hart 的当前进程/空闲进程”概念；多核下每个 CPU 需要独立的 `current` 和 idle 上下文。
3. **同步只有关中断**：`local_intr_save()` 只关闭当前 CPU 的中断，不能阻止另一个 CPU 同时修改 `run_list`、`proc_num` 或 `proc->rq`；多核需要自旋锁、原子操作或 per-CPU 队列，单靠关中断不够。
4. **没有负载均衡/迁移**：`sched_class` 里只有初始化、入队、出队、选择、tick 五个接口；`sched.h` 中虽然预留了 `load_balance`/`get_proc` 的注释，但当前框架没有实现，也没有 IPI（核间中断）来触发远端调度。
5. **QEMU 环境是单 hart**：启动日志 `HartID: 0`，当前实验没有多核运行条件；即使代码“看起来能编译”，也没有验证过并发正确性。

**（3）多核版本的提示词还应加入哪些要求？**

需要从“数据结构、同步、调度、迁移、测试”五个方面补充：

1. **per-CPU 数据结构**：每个 hart 一个 `struct run_queue`（数组或 per-CPU 变量），每个 hart 一个 `current`、一个 `idleproc`、一个 `need_resched`；`sched_init()` 要按 hart 初始化，不能只初始化全局的一份。
2. **同步原语**：为每个运行队列加自旋锁（或使用“关本地中断 + 自旋锁”）；明确 `enqueue`/`dequeue`/`pick_next` 的锁边界，锁内不做 `proc_run()`；避免锁顺序反转和死锁；必要时使用原子计数、内存屏障。
3. **进程归属与迁移**：`proc->rq` 指向所属 CPU 的队列；规定进程只能在持有两个队列锁时迁移；迁移后更新 `rq`、`proc_num` 和 `run_link`；避免同一进程同时在两个队列中。
4. **负载均衡**：实现 `load_balance`（`sched.h` 注释中的接口），周期性比较各 CPU 的 `proc_num`/负载，从忙 CPU 拉取可运行进程；明确触发时机（tick、idle、唤醒）和迁移阈值，避免“乒乓”迁移。
5. **唤醒与放置**：`wakeup_proc()` 要决定把进程放到哪个 CPU：本地队列、上次运行的 CPU（cache 亲和）、还是最空闲的 CPU；说明策略和锁。
6. **核间中断（IPI）**：当高优先级进程被唤醒或需要抢占远端 CPU 时，发送 IPI 让目标 CPU 重新调度；`need_resched` 要按 CPU 维护，不能用一个全局标志。
7. **CPU 亲和性**：支持绑定/解绑（affinity），说明亲和性与负载均衡的优先级；实时进程可能不允许迁移。
8. **测试**：多 hart 启动、并发 fork/wait/exit、压力测试、锁竞争、迁移正确性、负载均衡效果；用 QEMU `-smp` 运行，并检查每个 CPU 的调度统计。
9. **保持单核兼容**：单 hart 时退化为当前实现，RR/Stride 的接口和测试不能被破坏。


---

### 功能模块三：Stride Scheduling

**负责人：** 2412102-聂海丽

#### 模块功能描述


**需要实现/修改的函数：**

```c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);

struct sched_class stride_sched_class;
```
**功能说明：**

Stride Scheduling 是一种按“虚拟时间”分配 CPU 份额的调度算法。每个就绪进程维护一个 `lab6_stride`，每被调度一次就向前推进固定步长：

```text
stride += BIG_STRIDE / priority
```

调度器每次都选择当前 stride 最小的进程。优先级越高，单次推进的步长越小，进程被选中的次数越多；在足够长的时间内，各进程获得的 CPU 份额近似正比于其优先级。因此 Stride 既实现了优先级调度，又比固定时间片轮转更平滑地逼近目标比例。

本模块只实现调度策略本身，不负责算法选择。`sched.c` 中最终使用哪个调度类由成员 C 统一管理；B 交付 `stride_sched_class`，保证类名和接口符合框架与测试要求。

- `struct run_queue` 中的 `lab6_run_pool` 是斜堆根，`proc_num` 记录就绪进程数；
- 每个进程的 `lab6_run_pool` 是内嵌的斜堆节点，`lab6_stride` 是关键字，`lab6_priority` 由 `lab6_set_priority()` 设置；
- `schedule()` 负责“当前进程重新入队 → `pick_next()` 选下一个 → `dequeue()` 出队 → `proc_run()` 切换”，因此 `pick_next()` 只返回进程，不在内部出队；
- `stride_proc_tick()` 只递减时间片并设置 `need_resched`，真正调度由框架完成；
- `enqueue`/`dequeue` 由框架在持有 `rq_lock` 时调用。

---
#### Stride 调度原理分析

##### 1. 长期调度份额与优先级的关系

解释步长如何由优先级决定，以及多轮调度后份额近似成正比的原因。
同时说明推导采用的条件，如进程持续就绪、优先级固定、每次运行时间相近。

##### 2. stride 差值上界的推导

说明 STRIDE_MAX、STRIDE_MIN、PASS_MAX 的含义，
在给定初始条件下，推导：

STRIDE_MAX - STRIDE_MIN ≤ PASS_MAX

再讨论新进程加入和优先级变化时，需要怎样维护这些条件。

##### 3. 32 位回绕比较与 BIG_STRIDE 的选择

解释有符号差值比较为何要求真实差值处于半个取值范围之内，
结合当前 BIG_STRIDE = 0x7FFFFFFF 分析其取值依据和适用条件。

#### 规格说明（spec）

#####  输入、输出与约束

| 函数 | 输入 | 输出 | 关键约束 |
|---|---|---|---|
| `proc_stride_comp_f` | 两个 `proc_struct` 内嵌的 `lab6_run_pool` 节点地址 | 小于返回 -1，等于 0，大于 1 | 不能用无符号大小直接比较，必须处理 32 位回绕 |
| `stride_init` | 运行队列 `rq` | 空堆、`proc_num = 0` | 不覆盖框架设置的 `max_time_slice`；对清零的临时队列也必须正确 |
| `stride_enqueue` | `rq`、待入队进程 | 节点入堆、维护归属与计数 | 时间片为 0 或超过上限时重置为 `max_time_slice` |
| `stride_dequeue` | `rq`、待出队进程 | 节点出堆、计数减一 | 防止重复出队破坏堆结构 |
| `stride_pick_next` | `rq` | stride 最小的进程；空队列返回 `NULL` | 返回前推进 stride；优先级为 0 不除零 |
| `stride_proc_tick` | `rq`、当前进程 | 时间片减一，耗尽置 `need_resched` | 不在 tick 中直接调度 |

##### 边界情况

1. **空队列**：`pick_next` 返回 `NULL`，由 `schedule()` 回退到 `idleproc`。
2. **时间片为 0 或非法**：入队时重置为 `rq->max_time_slice`，避免进程刚入队就立即被重调度。
3. **优先级为 0**：`lab6_set_priority()` 会把 0 映射为 1；实现中仍做兜底，保证除零不会发生。
4. **步长为 0**：若优先级大于 `BIG_STRIDE`，整除结果为 0 会让 stride 永远停滞；实现中至少推进 1。
5. **重复出队**：用 `proc->rq != rq` 判断进程是否确实属于该队列，避免二次 `skew_heap_remove`。
6. **stride 回绕**：比较采用有符号差值，`BIG_STRIDE` 的取值保证差值落在 `int32_t` 范围内。

---

#### 最终提示词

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

#### proc_stride_comp_f
**Pre-Condition**: a、b 非空，分别指向两个进程内嵌的 lab6_run_pool 节点。
**Post-Condition**: a 的 stride 更小时返回 -1（a 应先被调度），相等返回 0，更大返回 1。
**Case 回绕**: 用 (int32_t)(s_a - s_b) 判符号；真实差值在 (INT32_MIN, INT32_MAX) 内时结果正确，
BIG_STRIDE 的取值保证该前提。
**Requirements**: 不得直接用 uint32_t 大小比较；不得修改节点内容。

#### stride_init
**Pre-Condition**: rq 非空；max_time_slice 可能已由框架设置，也可能是清零的临时队列。
**Post-Condition**: rq->lab6_run_pool = NULL；rq->proc_num = 0。
**Requirements**: 不覆盖 rq->max_time_slice；不假定调用者已经设置它；空队列即为合法初始状态。

#### stride_enqueue
**Pre-Condition**: rq、proc 非空；调用时持有 rq_lock。
**Post-Condition**: 节点插入斜堆并成为 rq 的一部分；proc->rq = rq；rq->proc_num 加一。
**Case 时间片**: 若 proc->time_slice <= 0 或 > rq->max_time_slice，重置为 rq->max_time_slice。
**Requirements**: 使用 skew_heap_insert；不手工改写堆指针；不重复入队同一进程。

#### stride_dequeue
**Pre-Condition**: rq、proc 非空；调用时持有 rq_lock。
**Post-Condition**: 若 proc 属于 rq，则从斜堆删除，proc->rq = NULL，rq->proc_num 减一；
若 proc 不属于 rq，则不做任何修改。
**Requirements**: 防止重复出队破坏堆结构；删除后堆根仍正确；全部出队后 lab6_run_pool == NULL。

#### stride_pick_next
**Pre-Condition**: rq 非空。
**Post-Condition**: 返回 stride 最小的进程，并在返回前把它的 lab6_stride 增加
BIG_STRIDE / priority；队列为空时返回 NULL。
**Case 优先级**: priority == 0 时按 1 计算；步长为 0 时至少取 1。
**Requirements**: 只选择不删除；出队由框架负责；stride 的推进必须发生在返回之前；
堆根为空时不得解引用。

#### stride_proc_tick
**Pre-Condition**: rq、proc 非空。
**Post-Condition**: 若 time_slice > 0 则减一；若 time_slice == 0 则 proc->need_resched = 1。
**Requirements**: 不在 tick 中直接调用 schedule()；不修改其他进程。

#### stride_sched_class
**Post-Condition**: name 为 "stride_scheduler"；五个函数指针全部非空并指向上述实现。
**Requirements**: 与 RR 调度类共存，不删除或改名；算法选择由 sched_init() 负责，不在本文件切换。
````

#### 实现迭代过程

##### 第 1 次迭代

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

##### 遇到的问题与原因

**问题 1：当前 `origin/lab6` 基线无法链接整机。**

- **现象**：`make` 报 `undefined reference to default_pmm_manager`。
- **原因**：`kern/mm/default_pmm.c` 保留了 `best_fit_*` 函数，但缺少 `const struct pmm_manager default_pmm_manager` 的定义；另外 `default_sched.c` 仍为空（成员 A 负责）。这属于前面实验迁移时的遗漏，不是 Stride 代码的问题。
- **处理**：在临时副本中加入 pmm manager 和 RR 桩用于验证，**没有把桩提交进仓库**，并已提醒团队由 C/A 补齐。正式测试以 C 统一运行的结果为准。

**问题 2：比例验证需要区分“算法是否正确”和“本次运行是否足够长”。**

- **现象**：`priority` 程序的 `sched result` 并不是理想的 `1 2 3 4 5`。
- **原因**：测试程序的测量窗口约为 2 秒，各子进程先后创建并进入运行队列，父进程也会参与调度。当前 alloc_proc() 将新进程的 lab6_priority 初始化为 1，子进程运行后再通过 lab6_set_priority() 设置各自的目标优先级。因此，启动阶段的调度状态与目标优先级全部设置完成后的状态存在差异。比例偏差的具体来源，还需要结合正式 Stride 运行输出、实际调度次数和更长测量窗口进行分析。
- **处理**：用临时插桩统计每个进程的调度次数，确认每次调度获得的 CPU 时间基本一致、份额差异来自调度次数差异，而不是时间片计算错误；算法本身的按比例性质用离线模拟单独验证。

##### 关键改进点

1. 在 `stride_dequeue` 中用 `proc->rq` 判断归属，避免重复出队；
2. 在 `stride_pick_next` 中对优先级 0 和步长 0 做兜底，避免除零与“零步长”；
3. `stride_init` 不覆盖 `max_time_slice`，符合测试对“清零临时队列也能初始化”的要求；
4. 比较函数显式使用 `int32_t` 差值，把回绕语义写进代码与注释。

---


### Challenge 1：实现多种调度算法并开展定量分析

**负责人：** 2411033-季艾佳

#### 1. 算法实现

本实验在 `kern/schedule/challenge_sched.c` 中实现了 **FCFS、静态优先级和 SJF**，通过 `struct sched_class` 接入 Lab6 调度框架。在 `sched_init()` 中选择对应调度类，即可使用相同的进程管理和调度流程运行不同算法。

三个调度类共用 `queue_init()`、`queue_enqueue()` 和 `queue_dequeue()`，分别负责初始化运行队列、将就绪进程加入队尾，以及将选中进程移出队列。

| 算法 | 调度类 | 核心函数及功能 |
|---|---|---|
| FCFS | `fcfs_sched_class` | `fcfs_pick_next()` 选择队首进程，按照进入就绪队列的顺序分配 CPU |
| 静态优先级 | `priority_sched_class` | `priority_pick_next()` 遍历队列，选择 `lab6_priority` 最大的进程；`priority_tick()` 更新时间片，并检查是否存在更高优先级的就绪进程 |
| SJF | `sjf_sched_class` | `sjf_pick_next()` 遍历队列，选择 `sched_burst_hint` 最小的进程，即预计下一段 CPU 工作量最小的进程 |

**FCFS 和 SJF 采用非抢占方式。** 两者使用 `nonpreemptive_tick()`，时钟节拍不会触发时间片抢占；进程退出、阻塞或主动让出 CPU 后，调度器再选择下一进程。

**静态优先级采用抢占方式，同优先级进程按时间片轮转。** 数值越大的进程优先级越高。更高优先级的任务到达后，`priority_tick()` 在时钟节拍中设置 `need_resched`，调度框架随后执行切换。

SJF 使用测试任务预先申报的工作量估计。对于主动让出 CPU 的任务，测试程序通过 `BENCH_YIELD` 更新下一段工作量，使调度器按 **CPU 段长度**进行选择。

#### 2. 测试设计与统计方法

实验使用 `user/sched_compare.c` 构造六组负载，在相同负载参数下分别运行三个算法。

| 测试场景 | 负载设计 | 主要观察内容 |
|---|---|---|
| `equal` | 五个等长、同优先级任务 | 同级选择顺序和首次响应 |
| `long_first` | 工作量为 96、8、16、24、32，长任务先入队 | 长任务对短任务的影响、平均等待与周转 |
| `priority` | 五个等长任务，优先级依次为 1、5、2、4、3 | 优先级是否决定执行顺序 |
| `late_short` | 长任务先运行，短任务在 50、80、110、140 ms 后到达 | 高优先级任务到达后的抢占响应 |
| `yield_mix` | 总工作量相同，主动让出 CPU 的频率不同 | CPU 段长度、响应和切换次数 |
| `idle_gap` | 三个任务分别在 0、300、600 ms 到达 | 空闲线程运行与延迟任务唤醒 |

为了统一初始条件，内核先暂存测试子进程，待父进程完成创建和参数配置后，再统一开始计时、按到达时间释放任务。测量期间父进程睡眠，任务结束后再打印统计结果。

内核通过 `rdtime` 读取时间，按 QEMU virt 的 **10 MHz 时间基准**换算。统计接口分别记录任务入队、首次运行、离开 CPU 和退出时刻。

| 指标 | 计算方式与含义 |
|---|---|
| 响应时间 | 首次运行时刻减去首次进入就绪队列的时刻，衡量任务开始获得服务的速度 |
| 周转时间 | 退出时刻减去到达时刻，衡量任务从就绪到完成的总耗时 |
| 等待时间 | 累计处于就绪队列中的时间 |
| 吞吐量 | 完成任务数除以整批任务的测量时长，包含延迟到达形成的空闲区间 |
| 上下文切换次数 | 调度时满足 `prev != next` 的次数 |
| CPU 时间 | 累计运行区间的时间，包含归属于该进程的内核执行开销 |

其中，**到达时刻以实际进入就绪队列为准**，延迟释放精度受时钟节拍影响。调度器再次选中当前进程时，会增加调度次数，但不会增加实际上下文切换次数。

实验通过 `tools/analyze_sched.py` 解析日志，生成 `per_task.csv`、`per_run.csv` 和 `aggregate.csv`，并绘制各场景的指标对比图。

3. 定量结果与分析
本实验从响应时间、周转时间、就绪等待时间、吞吐量和上下文切换次数五个方面比较三种算法。图中蓝色表示 FCFS，绿色表示静态优先级，黄色表示 SJF。

本轮每种算法运行一次，图中时间指标取该场景内任务的平均值。脚本将单次样本的标准差记为零，柱顶横线仅对应这一处理，重复运行的波动仍需增加样本测量。

（1）长任务先到达：比较平均等待与周转时间
![long_first](./images/long_first.png)
图1　long_first 场景下三种调度算法的指标对比。

在该场景中，五个任务的工作量依次为 96、8、16、24、32。FCFS 先执行队首长任务，后续短任务需要等待；SJF 按工作量从小到大选择，完成顺序为 1→2→3→4→0。

图1显示，SJF 的平均等待时间为 21.431 ms，低于 FCFS 的 54.336 ms，本轮下降约 60.56%；平均周转时间从 75.071 ms 降至 43.012 ms，下降约 42.70%。先完成短任务，减少了多个任务共同等待长任务的时间。

静态优先级算法在这一场景中采用同优先级轮转。长任务获得两次调度，实际切换次数为 6 次，比 FCFS 和 SJF 多一次。

本轮 SJF 的吞吐量略低于另外两种算法，因此需要分别评价任务等待体验与整批处理速度；吞吐量的小幅差异还需要结合重复测量分析。

（2）不同优先级：结合整体指标和逐任务响应分析
![priority](./images/priority.png)
图2　priority 场景下三种调度算法的整体指标对比。

五个任务具有相同工作量，优先级依次为 1、5、2、4、3。静态优先级算法的执行顺序为 1→3→4→2→0，符合优先级从高到低的选择规则。

图2展示的是整体平均值。为了观察优先级的作用，还需要比较具体任务的响应时间：
任务	FCFS 响应时间/ms	静态优先级响应时间/ms	SJF 响应时间/ms
任务1，优先级5	19.713	0.030	19.370
任务0，优先级1	0.025	78.355	0.029
静态优先级让最高优先级任务先获得 CPU，同时增加了最低优先级任务的等待。这说明该算法侧重按任务重要程度分配服务顺序，整体平均指标和关键任务响应需要共同评价。

（3）短任务延迟到达：比较抢占响应
![late_short](./images/late_short.png)
图3　late_short 场景下三种调度算法的指标对比。

该场景先运行低优先级长任务，再按指定延迟释放高优先级短任务。静态优先级算法在时钟节拍中检测更高优先级的就绪任务，并请求重新调度。

图3显示，静态优先级的平均响应时间为 0.021 ms，FCFS 和 SJF 分别为 4.728 ms、4.703 ms。其中，第一个延迟短任务在 FCFS 下等待 23.539 ms，在静态优先级下只等待 0.042 ms。

静态优先级发生 9 次上下文切换，另外两种算法均为 8 次。结合日志中长任务的三次调度，可以确认高优先级任务到达后发生了抢占。

FCFS 和本实验实现的 SJF 均采用非抢占方式，后到达的任务需要等待当前任务让出 CPU。这一场景体现了静态优先级在重要任务及时响应方面的作用。

（4）主动让出 CPU：比较响应与切换次数的取舍
![yield_mix](./images/yield_mix.png)
图4　yield_mix 场景下三种调度算法的指标对比。

该场景让五个任务完成相同总工作量，但设置不同的主动让出频率，用于观察调度器如何处理不同长度的 CPU 段。

图4显示，FCFS 和静态优先级均发生 63 次上下文切换，SJF 为 5 次。SJF 持续选择下一段工作量最短的任务，该任务主动让出后仍可能再次获得 CPU。例如，任务0获得了 48 次调度，实际切入次数为 1 次。

与此同时，SJF 的平均首次响应为 61.760 ms，高于 FCFS 的 8.176 ms；其平均周转时间为 91.988 ms，FCFS 为 93.429 ms。

这组数据体现了不同指标之间的取舍：SJF 减少了实际切换，但后续任务需要等待更久才能首次运行。 对交互任务应关注首次响应，对批处理任务则可以进一步关注平均等待和周转。


#### 4. 各算法的适用范围

| 算法 | 适用范围 | 使用时需要考虑的问题 |
|---|---|---|
| FCFS | 到达顺序明确、任务长度接近的批处理，重视实现简洁和较少切换的场景 | 长任务在前时，后续短任务的响应和等待时间会增加 |
| 静态优先级 | 任务重要程度明确，需要优先响应关键任务的场景 | 高优先级任务持续到达时，低优先级任务可能长期等待，可结合老化或配额机制改善 |
| SJF | 能估计下一段 CPU 长度、重视平均等待与周转的批处理 | 效果依赖长度估计；长任务可能等待较久，非抢占实现也会让后到达的短任务等待当前任务完成 |

#### 5. 验证范围

三种算法均完成六组测试，共执行 **84 个任务**，日志与统计文件一致，并通过了结束时的内存回收检查。

本次每种算法运行 **1 次**，`aggregate.csv` 中标准差为零是脚本对单次样本的处理，重复运行的波动仍需增加样本测量。吞吐量的小幅差异也应结合重复实验评价。

当前 `late_short` 参数下，FCFS 和 SJF 中只有第一个短任务在长任务结束前到达，静态优先级中有两个短任务与长任务重叠。本轮数据已经体现抢占响应差异；若进一步研究持续到达负载，可以增加长任务工作量，扩大重叠区间。

## 五、测试与验证
![make_qemu结果截图](./images/make_qemu.png)
![make_grade截图](./images/make_grade.png)
---

## 六、实验总结与收获

### 6.1 对操作系统的理解

**本实验中重要的知识点，以及与 OS 原理的对应关系：**

| 实验中的知识点 | OS 原理中的对应概念 | 含义、关系与差异 |
|---|---|---|
| `struct sched_class` + 五个函数指针 | 调度策略与机制分离、可插拔调度器 | 原理课常把“调度算法”讲成一个整体；真实 OS 把通用流程（入队/选择/出队/切换）和策略（RR/Stride/CFS）分开，通过函数指针或类接口组合。本实验用 C 语言模拟了面向对象的调度类。 |
| `struct run_queue` + `run_list`/`lab6_run_pool` | 就绪队列、优先队列 | 原理课抽象地说“就绪队列”；实际实现要选数据结构：RR 用链表 O(1)，Stride 用斜堆 O(log n)。数据结构的选择直接影响调度开销。 |
| `need_resched` + 时钟中断 | 抢占式调度、时间片 | 原理课说“时间片用完触发调度”；实际要编时钟、累计 tick、在中断返回路径检查标志。`proc_tick` 只记账、不调度，是为了避免中断上下文嵌套调度。 |
| `proc_struct` 的调度字段 | 进程控制块（PCB） | 原理课说 PCB 保存进程状态和上下文；实际还保存 `rq`、`run_link`、`time_slice`、`lab6_stride`、`lab6_priority`。这些字段的初始化、入队/出队时的一致性，是调度正确性的基础。 |
| `proc_run()` / 上下文切换 | 分派、上下文切换 | 原理课把切换视为“保存现场、恢复现场”；实际要保存 callee-saved 寄存器、切换栈和页表（`satp`），有真实开销，RR 的时间片大小要覆盖这部分开销。 |
| `lab6_priority` / Stride 的 `BIG_STRIDE` | 优先级调度、比例份额 | 原理课讲优先级和公平性；Stride 用虚拟时间把“份额”变成“stride 增长速度”，斜堆保证每次选最小。理论上的“长期比例”在短窗口、动态加入时会偏离。 |
| `idleproc` | 空闲进程/空闲循环 | 原理课说“没有就绪进程时 CPU 空闲”；实际用一个优先级最低的 idle 进程占据 CPU，避免 `schedule()` 返回 `NULL` 后无法切换。 |
| `local_intr_save()` / `rq_lock` | 临界区、互斥 | 原理课讲临界区和锁；单核 ucore 用关中断保护运行队列，成本低但不能用于多核。多核必须换成自旋锁/原子操作。 |
| `wakeup_proc()` 的入队 | 进程唤醒、状态转换 | 原理课说“唤醒把进程变为就绪”；实际还要把它放进就绪队列，否则 `pick_next` 看不到它。状态和队列必须同时更新。 |
| `make grade` 注入测试 | 测试、验证、可观测性 | 原理课较少讲工程验证；实际要用注入测试检查类名、空队列、时间片等不变量，并用 QEMU 观察真实调度现象。 |

**OS 原理中很重要、但本实验没有对应上的知识点：**

1. **多核/SMP 调度**：per-CPU 运行队列、负载均衡、CPU 亲和性、进程迁移、IPI、核间同步；本实验只有单 hart（`HartID: 0`），`sched_class` 只预留了 `load_balance` 注释，没有实现。
2. **实时调度**：RM、EDF、截止时间、最坏执行时间（WCET）、优先级反转与优先级继承；本实验的 RR/Stride 都不提供截止时间保证。
3. **CFS/EEVDF 与组调度**：Linux 的虚拟运行时间、红黑树、sleeper fairness、nice 值、cgroup 权重；本实验的 Stride 只是比例份额的一个简化模型。
4. **调度器与能耗/异构核**：DVFS、big.LITTLE、能效感知调度、热管理；本实验不涉及。
5. **NUMA 与 cache 亲和**：跨 NUMA 节点的内存访问、调度域、cache 共享；本实验只有单核和统一内存。
6. **高级同步与抢占模型**：自旋锁、RCU、无锁队列、自愿/非自愿抢占、PREEMPT_RT；本实验只用关中断保护单核运行队列。
7. **调度指标与负载生成**：响应时间、周转时间、等待时间、吞吐量、公平性指数的系统测量；本实验用 `acc` 和 `time` 做粗略代理，没有精确的 per-process CPU 时间统计。
8. **用户态调度接口**：`nice`、`sched_setscheduler`、实时优先级、CPU 亲和性系统调用；本实验只提供 `lab6_set_priority` 和 `gettime`。
9. **线程调度与进程/线程区别**：同一地址空间内的线程竞争 CPU、线程组调度；ucore 这里主要讨论进程/内核线程，未展开 pthread 级模型。
10. **安全与隔离**：调度侧信道、CPU 配额、资源隔离；本实验不涉及。

### 6.2 AI 协作开发的经验


1. **先读测试和框架，再写提示词。** `tools/test_lab6.c` 里的 `max_time_slice == MAX_TIME_SLICE`、类名 `RR_scheduler`、mock 进程的时间片重置，都是文档里没有直接写死的验收条件。把这些条件写进 prompt，比生成后再猜“为什么测试不过”高效得多。
2. **无符号回绕要单独设计。** `lab6_stride` 是 32 位无符号数，直接比大小在回绕点会出错；B 用 `(int32_t)(a - b)` 判符号，并用 `BIG_STRIDE` 的取值保证差值落在 `int32_t` 范围。
3. **让不变量变成注释和断言。** `run_link` 只能在一个队列中、`pick_next` 不删除、`proc_tick` 不调度、`enqueue`/`dequeue` 后 `proc_num` 与链表一致——这些不变量写进注释和 spec，review 时一眼就能看出代码有没有违反。
4. **不要只信“编译通过”。** `make` 通过不代表调度正确；要用注入测试检查接口，用 QEMU 观察真实行为。`make grade` 的 60/60 也只覆盖评分脚本的项目，Challenge 1 和多核并不在其中。
5. **区分“代码 bug”和“基线/观测问题”。** 本次 RR 代码本身一次通过注入测试，真正卡住的是基线缺失 `default_pmm_manager` 导致链接失败；QEMU 里 `1 1 1 1 1` 也不是 bug，而是 RR 不按优先级分配的正确现象。遇到异常先定位层次，再改代码或改 prompt。
6. **注释是交付的一部分。** 每个函数、每个关键分支写清“输入/输出/状态变化/边界”，不仅方便 C 合并，也方便自己过几天后重新理解。A 的代码按段加了中文注释，基线修复也单独标注，避免被误认为 RR 模块的一部分。
7. **用真实数据说话。** 报告中的 `make grade`、QEMU 输出、`acc` 数值都来自本机实际运行；没有编造测试通过记录或迭代次数。最终数据以 C 的统一运行为准，A 只对自己的预验证负责。

8. **斜堆的复用要先读接口约定。** `skew_heap_insert()` 内部会先初始化新结点，`skew_heap_remove()` 需要正确的比较函数；把这些约定写进 prompt，避免手工改堆指针。

9. **比例关系是长期性质。** `priority` 的测量窗口只有约 2 秒，子进程动态加入、父进程也参与调度，`1 2 2 3 3` 是“方向正确、尚未收敛”，不能当作算法错误。




