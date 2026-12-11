# Lab6 实验报告（角色 A 交付稿）

> 本文件是 A（2413346-易响）的完整交付稿：既包含 A 负责的“功能模块二：Round Robin 调度算法”，也包含 A 作为整体框架负责人需要完成的公共章节（实验基本信息、实验目的、实验环境、实验整体逻辑分析、原理对应和总结）。
> 模块二按 Lab4 成员 B 的报告格式组织（4.2.1 模块功能描述 → 4.2.2 spec → 4.2.3 提示词说明 → 4.2.4 核心实现 → 4.2.5 迭代 → 4.2.6 验证 → 4.2.7 衔接约定）；完整提示词单独放在 `report/prompt_A.md`，本报告正文不重复粘贴提示词，4.2.3 只说明提示词文件的位置和组织。
> B 负责的模块三、C 负责的模块一和 Challenge 1 由 C 合并到统一报告；本文件末尾给出 A 的合并说明。
> 文中的 `make grade`、QEMU 输出均为 A 在本机当前工作区的真实记录；最终整机截图由 C 在合并后的同一版本上统一收集。

---

## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab6：进程调度 |
| **小组成员** | 2411033-季艾佳、2412102-聂海丽、2413346-易响 |
| **完成日期** | 2026-12-11（A 初稿；最终日期由 C 按实际提交时间填写） |

### 小组分工

| 成员 | 负责的练习/模块 |
|---|---|
| 2413346-易响（A） | 模块二：RR 调度算法五个接口与 `default_sched_class`；RR 六项分析题；实验目的、环境、整体思路、原理对应、总结等公共章节；整体报告框架 |
| 2412102-聂海丽（B） | 模块三：Stride Scheduling 六个函数与 `stride_sched_class`；比例关系、溢出证明与 `BIG_STRIDE` 选择分析 |
| 2411033-季艾佳（C） | 模块一：`alloc_proc()`、`interrupt_handler()` 更新与调度框架衔接；模块一理解题与流程图；完整 Challenge 1；最终统一测试、截图和报告合并 |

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
| 2413346-易响（A） | DeepSeek Harness（Web GUI） | DeepSeek-V4-Flash（本机模型标识 `deepseek-flash`） | 负责 RR 代码、整体框架与公共章节 |
| 2412102-聂海丽（B） | Claude Code（终端 Agent） | DeepSeek-V4-Flash | 按 Lab5 配置填写；Lab6 未变更 |
| 2411033-季艾佳（C） | Cline（VS Code 插件） | GPT-6.1 | 按 Lab5 配置填写；Lab6 未变更 |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面。
- **底层模型**：指该工具使用的大语言模型及版本。
- A 的 Lab6 实际工具为 DeepSeek Harness Web GUI，模型标识为 `deepseek-flash`；B、C 两行按本组 Lab5 报告中的配置填写，Lab6 未收到变更说明。

### 2.2 编译与运行环境

| 项目 | 配置 |
|---|---|
| 操作系统 | Ubuntu 22.04（本机内核 `Linux 6.8.0-149-generic`） |
| 交叉工具链 | `riscv64-unknown-elf-gcc (SiFive GCC-Metal 10.2.0-2020.12.8) 10.2.0` |
| 模拟器 | `qemu-system-riscv64` 4.1.1 |
| 构建工具 | GNU Make、Python 3.10.12 |
| 运行目标 | `-machine virt -nographic -bios default`，单 hart（HartID 0） |
| 编译入口 | `code/` 目录下执行 `make` |
| 评分入口 | `code/` 目录下执行 `make grade`（`tools/inject.py` 注入 `test_lab6.c`） |

A 的本地验证命令：

```bash
cd code
make
make grade

# 运行 priority（先 make build-priority，再用 QEMU 加载 bin/ucore.img）
timeout 25 qemu-system-riscv64 -machine virt -nographic -bios default \
    -device loader,file=bin/ucore.img,addr=0x80200000
```

QEMU 启动日志中的 `HartID: 0` 说明当前实验是单核环境，这也是第六节讨论“当前实现是否支持多核”的直接依据。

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

1. **模块一（C）：更新 PCB 初始化与时钟中断，核对框架衔接。**
   先做这一步，是因为 RR 和 Stride 都依赖已初始化的 `run_link`、`time_slice`、`lab6_run_pool` 等字段；如果这些字段未初始化，第一次入队就可能操作未定义的链表/斜堆节点。同时，只有 `interrupt_handler()` 把每个 tick 交给 `sched_class_proc_tick(current)`，时间片才会被消耗，`need_resched` 才有可能被设置。模块一是后续两个算法的运行前提。

2. **模块二（A）：实现 RR。**
   RR 只需要一条链表，是最适合用来验证调度框架的策略：如果 RR 能让 `priority` 程序中的五个子进程交替运行、时间片耗尽后重新排队，就说明 `sched_init()`、`enqueue`、`pick_next`、`dequeue`、`proc_tick` 这条链已经打通。RR 同时提供 `default_sched_class`，与 Stride 的类对象一起满足链接和测试对两个类的要求。

3. **模块三（B）：实现 Stride。**
   Stride 复用同一套框架，但把就绪队列换成斜堆，把“队首”换成“stride 最小的进程”，并在 `pick_next()` 中按 `BIG_STRIDE / priority` 推进虚拟时间。它依赖 RR 已经验证过的框架语义（选择后由框架出队、tick 只设置标记），但额外引入优先级、比例份额和 32 位回绕问题。

4. **Challenge 1（C）：增加 FIFO、SJF、静态优先级等算法并做定量比较。**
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

### 3.3 开发可并行、运行有依赖

- **开发可以并行**：A 只改 `code/kern/schedule/default_sched.c`；B 只改 `default_sched_stride.c`；C 负责 `proc.c`、`trap.c`、`sched.c` 的 Lab6 更新和 Challenge 1。三个人的主要文件不重叠，接口由 `sched.h` 固定，因此可以并行。
- **运行有依赖**：RR 和 Stride 都依赖 C 的 PCB 字段初始化和时钟节拍；`schedule()` 的“重新入队 → pick_next → dequeue → proc_run”是 A、B 共同的调用约定；两个调度类对象必须同时存在，否则整机链接会失败（未定义的 `default_sched_class` 或 `stride_sched_class`）。
- **算法选择集中管理**：当前 `sched_init()` 选择的是 `default_sched_class`，即 RR：

  ```c
  sched_class = &default_sched_class;
  ```

  要运行 Stride，只需改成 `&stride_sched_class`；两个类对象都保留，测试也能同时找到它们。这个切换位置由 C 统一管理，A、B 都不在各自算法文件里改选择逻辑，避免两个人同时修改同一处。
- **基线修复单独处理**：A 联调时发现 `default_pmm.c` 缺少 `default_pmm_manager`，导致整机链接失败；这是前序实验迁移遗漏，不是 RR 的接口问题。A 补回定义并加“基线修复”注释，C 合并时确认保留或并入基线修复提交。

### 3.4 一次调度的完整流程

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

### 3.5 整体框架的接口契约与扩展点

| 框架位置 | 职责 | A/B/C 的边界 |
|---|---|---|
| `struct sched_class` | 定义五个策略接口和类名 | A 实现 RR，B 实现 Stride，C 负责选择和切换 |
| `struct run_queue` | 保存就绪队列、进程数、时间片上限；链表和斜堆共用 | 字段由框架定义，A/B 只使用自己需要的部分 |
| `sched_init()` | 绑定当前调度类、初始化 `__rq`、设置 `max_time_slice`、打印类名 | C 负责选择 `default_sched_class` 或 `stride_sched_class` |
| `wakeup_proc()` | 把非当前进程变为 `PROC_RUNNABLE` 并调用 `sched_class_enqueue()` | C 负责；A/B 依赖它把进程放进运行队列 |
| `schedule()` | 当前进程重新入队 → `pick_next` → `dequeue` → `proc_run` | C 负责；A/B 必须遵守“选择后由框架出队” |
| `sched_class_proc_tick()` | 把时钟节拍交给当前调度类；idleproc 直接置 `need_resched` | C 负责中断入口；A/B 实现各自 `proc_tick` |
| 扩展点 | 新增算法只需新增 `sched_class` 对象和五个接口，不改通用流程 | Challenge 1 由 C 在框架上扩展 |

这个表说明了本实验“整体框架”的核心：**A、B 提供策略，C 提供机制和选择**。任何一方试图在策略文件里改 `schedule()` 或选择逻辑，都会破坏三人的并行边界。

---

## 四、实验内容与实现：功能模块二 Round Robin 调度算法

**负责人：** 2413346-易响（A）

> 合并说明：C 合并最终报告时，可把本节保留为 `### 功能模块二：Round Robin 调度算法`，把 4.2.x 降为 `####`，与模块一、模块三并列。本节只包含 RR 模块；模块一、模块三和 Challenge 1 见各自报告。

### 4.2.1 模块功能描述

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

### 4.2.2 规格说明（spec）

#### 1. 全局约束

- 只填写 `code/kern/schedule/default_sched.c` 的 `//lab6 function2` 区域；保留原有头文件和其他注释。
- 保留 `//lab6` 标记，把 `YOUR CODE` 替换为学号 `2413346`。
- 不修改 `sched.c` 的算法选择、不修改 `default_sched_stride.c`、不修改 `sched.h`、`proc.h`、`list.h`、`trap.c` 和测试文件。
- `RR_init()` 必须对清零的临时 `run_queue` 也成立；`enqueue`/`dequeue` 必须在框架的关中断保护下调用，不自己加锁。
- 所有“把进程暴露给调度器”的动作必须和链表、`rq`、`proc_num` 同步完成，不能只改其中一个。

#### 2. `RR_init()`

| 项目 | 规格 |
|---|---|
| 输入 | 运行队列 `rq`，非空 |
| 输出 | 无返回值 |
| 状态约束 | `run_list` 初始化为空链表；`proc_num = 0`；`max_time_slice = MAX_TIME_SLICE` |
| 边界 | 测试会把 `memset` 清零的 `run_queue` 直接交给 `init`，不能假定 `max_time_slice` 已经设置 |
| 不修改 | `lab6_run_pool` 是 Stride 的堆根，RR 不碰它 |
| 验收 | `proc_num == 0`、`max_time_slice == MAX_TIME_SLICE`、`run_list` 为空 |

#### 3. `RR_enqueue()`

| 项目 | 规格 |
|---|---|
| 输入 | `rq`、待入队进程 `proc`，均非空 |
| 输出 | 无返回值 |
| 状态约束 | `proc->run_link` 挂到 `run_list` 队尾；`proc->rq = rq`；`rq->proc_num++` |
| 时间片 | `time_slice <= 0` 或 `time_slice > rq->max_time_slice` 时重置为 `rq->max_time_slice` |
| 重复入队 | `run_link` 非空时直接返回，不重复插入、不重复计数 |
| 验收 | mock 进程入队后 `proc_num == 1`、`time_slice == MAX_TIME_SLICE` |

#### 4. `RR_dequeue()`

| 项目 | 规格 |
|---|---|
| 输入 | `rq`、待出队进程 `proc`，均非空 |
| 输出 | 无返回值 |
| 状态约束 | 只有 `proc->rq == rq` 时才摘除；`proc_num--`；`proc->rq = NULL` |
| 重复出队 | `proc->rq != rq` 时直接返回，不再次 `list_del` |
| 验收 | mock 进程出队后 `proc_num == 0`，重复出队不 panic |

#### 5. `RR_pick_next()`

| 项目 | 规格 |
|---|---|
| 输入 | 运行队列 `rq`，非空 |
| 输出 | 队首进程；空队列返回 `NULL` |
| 状态约束 | 只选择，不删除；不修改 `proc_num`、`proc->rq`、`time_slice` |
| 验收 | mock 进程入队后返回该进程；空队列返回 `NULL` |

#### 6. `RR_proc_tick()`

| 项目 | 规格 |
|---|---|
| 输入 | `rq`、当前进程 `proc` |
| 输出 | 无返回值 |
| 状态约束 | `time_slice > 0` 时减一；`time_slice == 0` 时 `need_resched = 1` |
| 边界 | 不直接调用 `schedule()`；不修改其他进程；时间片已为 0 时仍保证 `need_resched = 1` |
| 验收 | `time_slice` 由 1 变 0 时 `need_resched == 1` |

#### 7. `default_sched_class`

| 项目 | 规格 |
|---|---|
| 输出 | 一个 `struct sched_class` 对象 |
| 类名 | `name = "RR_scheduler"`，大小写和拼写固定 |
| 绑定 | `init/enqueue/dequeue/pick_next/proc_tick` 分别指向上述五个函数 |
| 共存 | 保留 `stride_sched_class`，不删除、不改名 |
| 选择 | 不在本文件切换算法；`sched_init()` 由 C 负责 |

#### 8. 模块验收条件

- `code/kern/schedule/default_sched.c` 编译、链接通过；
- `tools/test_lab6.c` 的 `test_lab6_rr_scheduler()` 全部断言通过，输出 `[Test RR Scheduler] PASS`；
- `make grade` 的 RR Scheduler 组为 `OK`；
- QEMU 运行 `priority` 输出 `sched class: RR_scheduler`，`sched result` 接近 `1 1 1 1 1`；
- 保留 `//lab6 function2 2413346` 注释；
- 与 `stride_sched_class` 共存，两个类对象都能被测试找到。

### 4.2.3 提示词文件说明

本模块的完整提示词单独放在 `report/prompt_A.md`，报告正文不重复粘贴。`prompt_A.md` 按五个接口和 `default_sched_class` 分节，每个函数都包含任务、依赖、交付物、规格四段，并附有逐函数的“第一次迭代”结果和模块整体构建迭代。

提示词中的修改范围、真实接口、边界条件、验收条件分别对应本节的 spec：任务段限定只改 `default_sched.c`，依赖段给出 `run_queue`/`proc_struct` 的真实字段，交付物段锁定五个函数和类对象，规格段逐函数写清 Pre/Post、Case、Requirements 和验收。这样报告只保留 spec 和实现解释，提示词原文统一由 `prompt_A.md` 维护，避免两处内容不一致。

### 4.2.4 核心实现解释

最终实现如下（与 `code/kern/schedule/default_sched.c` 的 `//lab6 function2 2413346` 区域一致）：

**（1）初始化：空队列、计数清零、设置时间片上限**

```c
static void
RR_init(struct run_queue *rq)
{
    // 运行队列本身必须有效，这是后续所有链表操作的前提。
    assert(rq != NULL);

    list_init(&(rq->run_list));
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}
```

`list_init()` 让 `run_list.next` 和 `run_list.prev` 都指向自己，形成空链表的哨兵。`proc_num = 0` 表示没有就绪进程。`max_time_slice` 必须在这里设置：测试会把清零的 `run_queue` 直接交给 `init`，不能假定 `sched_init()` 已经设置过。

RR 不使用 `lab6_run_pool`，所以这里不改动它。这样在同一个 `run_queue` 上切换调度类时，不会误清空 Stride 的堆根。

**（2）入队：插入队尾、补充时间片、维护归属与计数**

```c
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
```

- `list_add_before(&rq->run_list, &proc->run_link)`：`run_list` 是哨兵，插到哨兵之前就是插到链表尾部。
- `list_empty(&proc->run_link)`：`run_link` 在未入队时指向自己（`alloc_proc()` 已 `list_init`）；如果非空，说明已经在队列中，直接返回，避免同一个结点被插入两次。
- `time_slice <= 0`：新建进程或刚耗尽时间片的进程需要补满；`> max_time_slice`：防止非法值让进程长期占用 CPU。
- `proc->rq = rq` 记录归属，`proc_num++` 维护队列长度；这两个状态必须和链表操作一起更新，否则后续 `dequeue` 和测试会不一致。

**（3）出队：归属检查、摘除结点、清理状态**

```c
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
```

- `proc->rq != rq`：进程不在本队列（例如已经被选中运行、`rq` 已置空）时直接返回，防止二次删除。
- `list_del_init()`：从链表摘除后把 `run_link` 重新指向自己，下一次 `list_empty()` 判断为真，可以安全地重新入队。
- `proc_num--` 和 `proc->rq = NULL` 与入队对称，保证队列状态一致。

**（4）选择：空队列返回 `NULL`，否则取队首**

```c
static struct proc_struct *
RR_pick_next(struct run_queue *rq)
{
    if (list_empty(&(rq->run_list)))
    {
        return NULL;
    }

    return le2proc(list_next(&(rq->run_list)), run_link);
}
```

`list_next(&rq->run_list)` 得到哨兵的下一个结点，也就是队首；`le2proc()` 把链表结点地址转换成 `proc_struct` 地址。这里只返回指针，不删除；`schedule()` 会在拿到 `next` 后调用 `sched_class_dequeue(next)`。如果队列为空，返回 `NULL`，由 `schedule()` 回退到 `idleproc`。

**（5）时钟节拍：递减时间片，耗尽时标记重调度**

```c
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
```

每个时钟中断调用一次。时间片大于 0 时减一；减到 0 时设置 `need_resched`，由内核在中断返回路径上调用 `schedule()`。这里不直接调用 `schedule()`，避免在中断上下文里嵌套调度；也不修改其他进程，保证 tick 处理只影响当前进程。

**（6）调度类：把五个接口接入框架**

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

类名 `RR_scheduler` 是评分脚本检查的固定值，不能改。五个函数指针把 RR 策略接入 `sched.c` 的通用流程；`sched_init()` 选择 `&default_sched_class` 后，进程唤醒、主动让出和时钟中断都会沿着这五个接口更新队列状态。

### 4.2.5 实现迭代过程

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

### 4.2.6 验证情况

#### 1. 检查项与结果

| 检查项 | 命令/方法 | 预期 | 实际 | 证据 |
|---|---|---|---|---|
| 编译与链接 | `cd code && make` | 成功，生成 `bin/kernel` | 成功 | `bin/kernel`、`bin/ucore.img` |
| RR 注入测试 | `make grade` 注入 `test_lab6.c` | `[Test RR Scheduler] PASS` | 通过 | `make grade` 输出 |
| Stride 兼容 | `make grade` | `Stride Scheduler: OK` | 通过 | 同上 |
| 评分 | `make grade` | RR/Stride/输出均 OK | `Total Score: 60/60` | 同上 |
| RR 实际运行 | QEMU 加载 `priority` | `sched class: RR_scheduler` | 一致 | QEMU 输出 |
| 调度现象 | QEMU `priority` | 五个子进程 `acc` 大致相等 | `1 1 1 1 1` | QEMU 输出 |

#### 2. RR 组测试的断言覆盖

`tools/test_lab6.c` 的 `test_lab6_rr_scheduler()` 在 `sched_init()` 末尾被注入调用，检查：

```c
assert(default_sched_class.name != NULL);
assert(strcmp(default_sched_class.name, "RR_scheduler") == 0);
assert(default_sched_class.init != NULL);
assert(default_sched_class.enqueue != NULL);
assert(default_sched_class.dequeue != NULL);
assert(default_sched_class.pick_next != NULL);
assert(default_sched_class.proc_tick != NULL);

struct run_queue test_rq;
memset(&test_rq, 0, sizeof(test_rq));
default_sched_class.init(&test_rq);
assert(test_rq.proc_num == 0);
assert(test_rq.max_time_slice == MAX_TIME_SLICE);

struct proc_struct mock_proc;
memset(&mock_proc, 0, sizeof(mock_proc));
list_init(&(mock_proc.run_link));
mock_proc.time_slice = 0;
mock_proc.pid = 100;

default_sched_class.enqueue(&test_rq, &mock_proc);
assert(test_rq.proc_num == 1);
assert(mock_proc.time_slice == MAX_TIME_SLICE);

struct proc_struct *p = default_sched_class.pick_next(&test_rq);
assert(p != NULL && p->pid == 100);

mock_proc.time_slice = 1;
mock_proc.need_resched = 0;
default_sched_class.proc_tick(&test_rq, &mock_proc);
assert(mock_proc.time_slice == 0);
assert(mock_proc.need_resched == 1);

default_sched_class.dequeue(&test_rq, &mock_proc);
assert(test_rq.proc_num == 0);
```

这些断言正好覆盖本模块最容易出错的五个状态：类名、清零队列的 `max_time_slice`、入队后的时间片、tick 后的 `need_resched`、出队后的 `proc_num`。

#### 3. 实际运行输出

`make grade`：

```text
lab6 injection complete
priority:                (3.7s)
  -check result:                               -RR Scheduler:                             OK
  -Stride Scheduler:                         OK
OK
  -check output:                             OK
Total Score: 60/60
```

QEMU 运行 `priority`（RR）：

```text
sched class: RR_scheduler
++ setup timer interrupts
this initproc, pid = 1, name = "init"
To U: "Hello world!!".
kernel_execve: pid = 2, name = "priority".
set priority to 6
set priority to 1
set priority to 2
main: fork ok,now need to wait pids.
set priority to 3
set priority to 4
set priority to 5
child pid 4, acc 244000, time 2010
child pid 5, acc 204000, time 2020
child pid 6, acc 200000, time 2030
child pid 7, acc 192000, time 2040
child pid 3, acc 260000, time 2050
main: pid 3, acc 260000, time 2070
main: pid 4, acc 244000, time 2070
main: pid 5, acc 204000, time 2070
main: pid 6, acc 200000, time 2070
main: pid 7, acc 192000, time 2070
main: wait pids over
sched result: 1 1 1 1 1
all user-mode processes have quit.
init check memory pass.
kernel panic at kern/process/proc.c:927:
    initproc exit.
```

#### 4. 仍需 C 在最终版本确认的内容

- [ ] 最终 `make grade` 截图（包含 RR、Stride、Total Score）；
- [ ] 分别选择 `default_sched_class` 和 `stride_sched_class` 的 `sched class:` 输出；
- [ ] 同一版本、同一 QEMU 配置下的 RR/Stride 对比数据；
- [ ] Challenge 1 的测试与定量结果。

> 以上是 A 在本机当前工作区的预验证结果；正式截图、最终总分和同一版本的数据以 C 的统一运行为准。

### 4.2.7 与 C 的框架衔接约定

#### 1. RR 与框架的接口契约

| 框架位置 | RR 的接口 | 约定 |
|---|---|---|
| `sched_init()` | 选择 `&default_sched_class` | 由 C 维护；A 不在 RR 文件里切换 |
| `wakeup_proc()` | `sched_class_enqueue(proc)` | RR 收到 `enqueue` 时，进程必须是 `PROC_RUNNABLE` 且 `run_link` 为空 |
| `schedule()` | `pick_next` 后 `dequeue(next)` | RR 的 `pick_next` 只返回、不删除；`dequeue` 必须能处理“进程已被选中”的路径 |
| `sched_class_proc_tick()` | `RR_proc_tick()` | 每次 tick 调用一次；RR 只递减时间片，不直接调度 |
| `idleproc` | 不经过 RR 的 `enqueue` | 框架排除 idleproc；空队列时 `schedule()` 直接回退到 idleproc |
| `stride_sched_class` | 与 RR 共存 | 不删除、不改名；C 可切换到 Stride |

#### 2. 从时钟中断到进程切换

```text
IRQ_S_TIMER
 → clock_set_next_event()
 → ticks++
 → sched_class_proc_tick(current)
     → RR_proc_tick(current)
         → time_slice--
         → time_slice == 0 ? need_resched = 1
 → trap 返回路径检查 need_resched
 → schedule()
     → current 仍 RUNNABLE ? enqueue(current)
     → next = pick_next()
     → next != NULL ? dequeue(next) : next = idleproc
     → next->runs++
     → next != current ? proc_run(next)
```

#### 3. 与 C 的算法选择/Stride 共存约定

- A 没有改 `sched_init()` 的类选择，当前仍运行 `default_sched_class`（RR）；
- 切换到 Stride 只需把 `sched_class = &default_sched_class;` 改成 `&stride_sched_class;`，由 C 统一完成；
- 两个类对象都保留，测试会同时检查 `RR_scheduler` 和 `stride_scheduler`；
- RR 的 `RR_init()` 不改 `lab6_run_pool`，避免在切换调度类时误清空 Stride 的堆根。

#### 4. 联调时最容易出现的四类错误

1. **在 `pick_next()` 里删除队首**：`schedule()` 会再次 `dequeue`，同一结点被删除两次，`proc_num` 变负或链表断裂。
2. **在 `proc_tick()` 里直接调用 `schedule()`**：在中断上下文嵌套调度，容易破坏栈和中断状态；正确做法是只设置 `need_resched`。
3. **`RR_init()` 不设置 `max_time_slice`**：测试用清零的 `run_queue` 直接调用 `init`，会得到 `max_time_slice == 0`，入队时间片重置失败。
4. **`enqueue`/`dequeue` 不同步 `rq`、`run_link`、`proc_num`**：链表和计数不一致，重复入队/出队时破坏状态；本模块用两个守卫和断言提前暴露问题。

---

### 模块二分析题：RR 调度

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

原始输出见 4.2.6。这里保留关键结果和现象解释。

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

**与 Stride 的对比（B 的结果，供参考）：** Stride 下 `priority` 的 `sched result` 会随优先级单调增大（B 的本地预验证为 `1 2 2 3 3`，尚未完全收敛到 1:2:3:4:5），说明 Stride 会按优先级分配份额；RR 的 `1 1 1 1 1` 与它形成对照，正好说明“RR 公平但不分权重”。两者不是谁对谁错，而是策略目标不同。

> 以上是 A 在本机当前工作区的预验证结果；最终统一运行的截图和同一版本的数据由 C 提供，合并时以 C 的结果为准。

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

当前实验只要求分析提示词和限制，不要求 A 实现多核调度器；以上是如果要让 AI 生成多核版本时，提示词必须补上的约束。

> 模块一（C）、模块三（B）、Challenge 1（C）的完整章节见各自报告，由 C 合并到本节的模块二之后。A 不在本文件中重写其他模块。

---

## 五、测试与验证（A 提供材料，供 C 并入）

### 5.A.1 RR 组检查覆盖的内容

`tools/test_lab6.c` 的 `test_lab6_rr_scheduler()` 会在 `sched_init()` 末尾被注入调用，检查：

1. `default_sched_class.name` 等于 `"RR_scheduler"`；
2. `init`/`enqueue`/`dequeue`/`pick_next`/`proc_tick` 五个函数指针都非空；
3. 对一个 `memset` 清零的 `run_queue` 调用 `init` 后，`proc_num == 0` 且 `max_time_slice == MAX_TIME_SLICE`；
4. 一个 `time_slice = 0` 的 mock 进程入队后，`proc_num == 1`，`time_slice == MAX_TIME_SLICE`；
5. `pick_next` 返回该 mock 进程；
6. `proc_tick` 在 `time_slice` 由 1 变 0 时置 `need_resched = 1`；
7. `dequeue` 后 `proc_num == 0`。

评分脚本检查的字符串是 `[Test RR Scheduler] PASS`，并在 `make grade` 中显示为 `RR Scheduler: OK`。

### 5.A.2 检查命令与真实记录

```bash
cd code
make
make grade
```

真实输出：

```text
lab6 injection complete
priority:                (3.7s)
  -check result:                               -RR Scheduler:                             OK
  -Stride Scheduler:                         OK
OK
  -check output:                             OK
Total Score: 60/60
```

QEMU 运行 `priority`（RR）：

```text
sched class: RR_scheduler
...
sched result: 1 1 1 1 1
all user-mode processes have quit.
init check memory pass.
```

### 5.A.3 交给 C 的合并注意

- 5.A 的内容可直接并入最终报告的“五、测试与验证”；
- 最终截图由 C 统一运行、放入 `report/images/`；
- 如果 C 在最终测试中额外运行 `forktree`，请注意：A 试跑时触发
  `initproc->cptr == NULL` 断言；A 在 `origin/lab5` 基线上复现了同样的失败，
  因此这不是 RR 引入的问题，而是 Lab5 遗留的“只 `wait` 指定子进程、未等待全部后代”
  的进程树回收语义问题。Lab6 的 `make grade` 只运行 `priority`，不检查 `forktree`。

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

#### 6.2.1 A 的经验

1. **先读测试和框架，再写提示词。** `tools/test_lab6.c` 里的 `max_time_slice == MAX_TIME_SLICE`、类名 `RR_scheduler`、mock 进程的时间片重置，都是文档里没有直接写死的验收条件。把这些条件写进 prompt，比生成后再猜“为什么测试不过”高效得多。
2. **把“策略”和“框架”分开。** A 只改 `default_sched.c`，不碰 `sched.c` 的算法选择，也不碰 B 的 Stride 文件。这样三个人可以并行，合并时冲突最少；`sched_init()` 的切换点由 C 统一管理。
3. **让不变量变成注释和断言。** `run_link` 只能在一个队列中、`pick_next` 不删除、`proc_tick` 不调度、`enqueue`/`dequeue` 后 `proc_num` 与链表一致——这些不变量写进注释和 spec，review 时一眼就能看出代码有没有违反。
4. **不要只信“编译通过”。** `make` 通过不代表调度正确；要用注入测试检查接口，用 QEMU 观察真实行为。`make grade` 的 60/60 也只覆盖评分脚本的项目，Challenge 1 和多核并不在其中。
5. **区分“代码 bug”和“基线/观测问题”。** 本次 RR 代码本身一次通过注入测试，真正卡住的是基线缺失 `default_pmm_manager` 导致链接失败；QEMU 里 `1 1 1 1 1` 也不是 bug，而是 RR 不按优先级分配的正确现象。遇到异常先定位层次，再改代码或改 prompt。
6. **注释是交付的一部分。** 每个函数、每个关键分支写清“输入/输出/状态变化/边界”，不仅方便 C 合并，也方便自己过几天后重新理解。A 的代码按段加了中文注释，基线修复也单独标注，避免被误认为 RR 模块的一部分。
7. **用真实数据说话。** 报告中的 `make grade`、QEMU 输出、`acc` 数值都来自本机实际运行；没有编造测试通过记录或迭代次数。最终数据以 C 的统一运行为准，A 只对自己的预验证负责。

#### 6.2.2 B 的经验（摘自 report_B.md）

1. **斜堆的复用要先读接口约定。** `skew_heap_insert()` 内部会先初始化新结点，`skew_heap_remove()` 需要正确的比较函数；把这些约定写进 prompt，避免手工改堆指针。
2. **无符号回绕要单独设计。** `lab6_stride` 是 32 位无符号数，直接比大小在回绕点会出错；B 用 `(int32_t)(a - b)` 判符号，并用 `BIG_STRIDE` 的取值保证差值落在 `int32_t` 范围。
3. **比例关系是长期性质。** `priority` 的测量窗口只有约 2 秒，子进程动态加入、父进程也参与调度，`1 2 2 3 3` 是“方向正确、尚未收敛”，不能当作算法错误。
4. **协议边界要写清楚。** `stride_sched_class` 与 RR 共存，B 只交付类对象，不修改 `sched_init()` 的选择，避免和 C 同时改绑定位置。

#### 6.2.3 C 的经验（从模块一/Challenge 1 的交付总结）

1. **先打通运行依赖，再并行算法。** C 先完成 `alloc_proc()` 的调度字段和 `interrupt_handler()` 的 tick 传递，A/B 才能联调 RR/Stride；顺序不是形式，而是“字段未初始化、时钟不送 tick”会直接导致算法不可用。
2. **框架衔接要核对 `schedule()`。** `wakeup_proc()` 必须入队，`schedule()` 必须走 `sched_class` 的入队/选择/出队，而不是继续扫描 `proc_list`；这是 Lab6 与 Lab5 的关键差异。
3. **扩展算法要保留基础接口。** Challenge 1 新增 FIFO/SJF/静态优先级时，仍然实现同一套 `sched_class` 接口，并保留 RR/Stride 的类对象和测试兼容性，否则基础评分会被破坏。
4. **最终测试要区分“接口测试”和“实际运行”。** `[Test RR Scheduler] PASS` 只说明类接口可用，还要用 `sched class:` 和 `priority` 输出确认系统实际选择的算法。

#### 6.2.4 小组共同经验

1. **接口先定，代码后写。** `sched.h` 的 `struct sched_class`/`struct run_queue` 是三个人共同的契约；A、B 不改框架，C 不改策略文件，合并冲突最少。
2. **每个人只改自己的文件。** A 改 `default_sched.c`，B 改 `default_sched_stride.c`，C 改 `proc.c`/`trap.c`/`sched.c` 和 Challenge 文件；需要跨文件时先沟通。
3. **基线问题单独记录。** 迁移遗漏的 `default_pmm_manager`、旧 `obj/` 残留等，不是某个算法模块的 bug；在报告和提交说明中单独标注，避免误判。
4. **用同一版本、同一配置做最终比较。** RR/Stride 的比例数据必须在相同 QEMU 配置、相同负载、相同测量窗口下采集；最终截图由 C 统一完成。
5. **不编造测试和迭代。** 只写真实运行的输出；如果某项还没做，就明确写“待 C 统一验证”，而不是补一个漂亮的数字。

---

## 附录：A 的交付对照与合并说明

### A.1 交付对照

| 类别 | 内容 | 位置 |
|---|---|---|
| 代码 | 模块二 RR 的五个接口与 `default_sched_class` | `code/kern/schedule/default_sched.c`，标记 `//lab6 function2 2413346` |
| 联调修复 | 补回基线缺失的 `default_pmm_manager` 定义（否则整机无法链接） | `code/kern/mm/default_pmm.c`，已加“基线修复”注释 |
| 报告 | 模块二完整报告、RR 六项分析题、公共章节 | 本文件 |
| 提示词 | 五个接口 + 类对象的逐函数 prompt 与迭代 | `report/prompt_A.md`，报告正文不重复 |
| 本地验证 | `make`、`make grade`、QEMU 下 RR 运行 `priority` 的真实输出 | 本文件 4.2.6、第五节 |

### A.2 合并说明

1. **代码合并**
   - A 的模块：`code/kern/schedule/default_sched.c`，标记 `//lab6 function2 2413346`；
   - 基线修复：`code/kern/mm/default_pmm.c` 中的 `default_pmm_manager` 定义，已加“基线修复”注释；请 C 确认保留或并入基线修复提交；
   - A 未改 `sched.c`、`default_sched_stride.c`、`proc.c`、`trap.c` 和测试文件。

2. **报告合并**
   - 本文件可直接取用的公共章节：实验基本信息、一、二、三、六；
   - 模块二与 RR 六项分析题：从 `## 四、实验内容与实现：功能模块二...` 到 `### 模块二分析题` 结束；
   - 合并时把 `## 四、...` 降为 `### 功能模块二：Round Robin 调度算法`，4.2.x 降为 `####`，与模块一、模块三并列；
   - 提示词：`report/prompt_A.md` 可直接并入最终 `prompt.md`；本报告正文不包含 prompt，不需要再从报告中摘取。

3. **待确认事项**
   - B、C 的 Lab6 AI 工具/模型是否与 Lab5 一致；
   - C 的最终 `make grade` 输出、RR/Stride 分别运行的截图；
   - Challenge 1 的结果和报告（C 负责）；
   - 基线 `default_pmm_manager` 修复的归属和提交方式。
