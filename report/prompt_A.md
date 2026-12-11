### 功能模块二：Round Robin 调度算法

**负责人：** 2413346-易响（A）

> 本文件按 Lab4 成员 B 的 prompt 格式组织：每个函数一节，包含 `[PROMPT]`、`[RELY]`、`[GUARANTEE]`、`[SPECIFICATION]` 四段，并附逐函数“第一次迭代”结果；最后补充模块整体构建迭代。
> 本文件记录功能模块二五个接口与 `default_sched_class` 实际使用的最终提示词和逐函数迭代过程，供 C 整合报告时核对。
> 代码位于 `code/kern/schedule/default_sched.c` 的 `//lab6 function2 2413346` 区域；报告见 `report_A.md`，报告正文不重复粘贴提示词。
> 五个接口在同一个代码区域，但职责不同，因此下面按函数分别给出提示词；最后补充模块级的构建与验证迭代。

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

本函数经历了 1 次代码生成，随后在静态核对时补充了 `assert` 和注释，未发生逻辑返工。

---

##### 第一次迭代

**最终结果：**

经过 1 次代码生成，本函数目前：

- 使用 `assert(rq != NULL)` 检查运行队列指针。
- 使用 `list_init(&(rq->run_list))` 建立空链表。
- 将 `proc_num` 置 0。
- 将 `max_time_slice` 设置为 `MAX_TIME_SLICE`，满足评分测试对清零临时队列的要求。
- 未改动 `lab6_run_pool`，保留 Stride 的堆根状态。
- 编译结果：编译成功；`[Test RR Scheduler]` 的 init 断言通过。

2. `RR_enqueue()`

以下是根据本次实现过程整理的最终提示词：

````markdown
[PROMPT]
我正在完成 ucore Lab6 的功能模块二，现在实现 kern/schedule/default_sched.c 中的 RR_enqueue()。

实现方式：
- 先读 sched.h、proc.h、list.h、sched.c 和 tools/test_lab6.c，确认入队时机、链表方向和测试对时间片的要求。
- 只填写 RR_enqueue()，保留 //lab6 function2 标记和学号 2413346。
- 输出完整函数，关键分支写中文注释。
- 完成后参与 make 和注入测试，确认入队后 proc_num、time_slice、rq 都正确。

[RELY]
可以依赖的东西：
- struct run_queue 的 run_list、proc_num、max_time_slice。
- struct proc_struct 的 rq、run_link、time_slice。
- list_empty(list_entry_t *list)、list_add_before(list_entry_t *listelm, list_entry_t *elm)，来自 libs/list.h。
- run_list 是哨兵，list_add_before(&rq->run_list, &proc->run_link) 等价于插入队尾。
- alloc_proc() 已经 list_init(&proc->run_link)，未入队时 run_link 指向自身。
- 框架在关中断的保护下调用 enqueue，本函数不自己加锁。
- tools/test_lab6.c 用 time_slice = 0 的 mock 进程入队，断言 proc_num == 1、time_slice == MAX_TIME_SLICE。

[GUARANTEE]
必须交付：
1. 完整的 static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc)。
2. 进程挂到 run_list 队尾，proc->rq = rq，rq->proc_num 加一。
3. 时间片为 0 或超过上限时重置为 rq->max_time_slice。
4. 重复入队直接返回，不重复插入、不重复计数。
5. 保留 //lab6 function2 注释和学号 2413346。

[SPECIFICATION]
RR_enqueue(rq, proc)
  Pre-Condition：
  - rq、proc 非空。
  - 调用时处于 rq_lock 或关中断保护下。
  - proc 未在队列中，run_link 为空。

  Post-Condition：
  - proc->run_link 挂在 rq->run_list 队尾。
  - proc->rq == rq。
  - rq->proc_num 加一。
  - proc->time_slice 在非法时被重置为 rq->max_time_slice。

  Case 1：run_link 非空（重复入队）。
  - 直接返回，不插入、不增加 proc_num、不修改 time_slice。

  Case 2：time_slice <= 0（新建或刚耗尽）。
  - 重置为 rq->max_time_slice。

  Case 3：time_slice > rq->max_time_slice。
  - 按上限重置，避免非法值让进程长期占用 CPU。

  Requirements：
  - 使用 list_add_before 插入队尾，不手写链表指针。
  - 正常路径下断言 proc->rq == NULL。
  - 按“插入链表 → 补时间片 → 设置 rq → proc_num++”的顺序维护状态。
  - 验收：mock 进程 time_slice 0 → MAX_TIME_SLICE，proc_num == 1。
````

#### 实现迭代过程

本函数经历了 1 次代码生成，随后在静态核对时补充了重复入队守卫、`assert` 和注释，未发生逻辑返工。

---

##### 第一次迭代

**最终结果：**

经过 1 次代码生成，本函数目前：

- 用 `list_empty(&(proc->run_link))` 判断进程是否已在队列中；非空直接返回。
- 用 `list_add_before(&(rq->run_list), &(proc->run_link))` 插入队尾。
- 在 `time_slice <= 0 || time_slice > rq->max_time_slice` 时重置为 `rq->max_time_slice`。
- 设置 `proc->rq = rq`，并执行 `rq->proc_num++`。
- 正常路径断言 `proc->rq == NULL`，防止状态不一致被静默放过。
- 编译结果：编译成功；mock 进程入队后 `proc_num == 1`、`time_slice == MAX_TIME_SLICE`。

3. `RR_dequeue()`

以下是根据本次实现过程整理的最终提示词：

````markdown
[PROMPT]
我正在完成 ucore Lab6 的功能模块二，现在实现 kern/schedule/default_sched.c 中的 RR_dequeue()。

实现方式：
- 先读 sched.h、proc.h、list.h、sched.c 和 tools/test_lab6.c，确认 schedule() 在选择后立即调用 dequeue。
- 只填写 RR_dequeue()，保留 //lab6 function2 标记和学号 2413346。
- 输出完整函数，重点说明归属检查和 list_del_init 的作用。
- 完成后参与 make 和注入测试，确认 proc_num 递减且进程可以再次入队。

[RELY]
可以依赖的东西：
- struct proc_struct 的 rq、run_link。
- struct run_queue 的 run_list、proc_num。
- list_del_init(list_entry_t *listelm)、list_empty(list_entry_t *list)，来自 libs/list.h。
- list_del_init 会把 run_link 重新指向自身，下一次 list_empty() 为真。
- proc->rq 在入队时被设置为 rq，在出队后应清为 NULL。
- schedule() 在 pick_next 返回后调用 sched_class_dequeue(next)，所以 dequeue 必须能处理“进程已被选中”的正常路径。
- tools/test_lab6.c 在 dequeue 后断言 proc_num == 0。

[GUARANTEE]
必须交付：
1. 完整的 static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc)。
2. 只有 proc->rq == rq 时才从 run_list 摘除。
3. 摘除后 rq->proc_num 减一，proc->rq = NULL。
4. 重复出队直接返回，不破坏链表。
5. 保留 //lab6 function2 注释和学号 2413346。

[SPECIFICATION]
RR_dequeue(rq, proc)
  Pre-Condition：
  - rq、proc 非空。
  - 调用时处于 rq_lock 或关中断保护下。

  Post-Condition：
  - 若 proc->rq == rq：run_link 从 run_list 摘除并回到自环，proc_num 减一，proc->rq = NULL。
  - 若 proc->rq != rq：不做任何修改。

  Case 1：正常出队（进程在队列中）。
  - 使用 list_del_init，保证下一次入队时 list_empty 判断正确。

  Case 2：重复出队（进程已经运行或已经出队）。
  - proc->rq 已经为 NULL 或不是本队列，直接返回，不能再次 list_del。

  Case 3：rq 指向本队列但 run_link 为空。
  - 说明状态不一致，用 assert 暴露问题，而不是继续操作链表。

  Requirements：
  - 用 proc->rq != rq 做归属检查。
  - 使用 list_del_init，不用 list_del 留下悬空结点。
  - proc_num-- 和 proc->rq = NULL 必须与链表摘除同时完成。
  - 验收：mock 进程出队后 proc_num == 0，重复出队不 panic。
````

#### 实现迭代过程

本函数经历了 1 次代码生成，随后在静态核对时补充了归属检查、`assert` 和注释，未发生逻辑返工。

---

##### 第一次迭代

**最终结果：**

经过 1 次代码生成，本函数目前：

- 用 `proc->rq != rq` 判断进程是否属于本队列；不属于则直接返回。
- 用 `assert(!list_empty(&(proc->run_link)))` 检查状态一致性。
- 用 `list_del_init(&(proc->run_link))` 摘除结点，使 run_link 回到自环。
- 执行 `rq->proc_num--` 和 `proc->rq = NULL`。
- 编译结果：编译成功；mock 进程 dequeue 后 `proc_num == 0`。

4. `RR_pick_next()`

以下是根据本次实现过程整理的最终提示词：

````markdown
[PROMPT]
我正在完成 ucore Lab6 的功能模块二，现在实现 kern/schedule/default_sched.c 中的 RR_pick_next()。

实现方式：
- 先读 sched.h、proc.h、list.h、sched.c 和 tools/test_lab6.c，确认 schedule() 在 pick_next 之后会立刻 dequeue。
- 只填写 RR_pick_next()，保留 //lab6 function2 标记和学号 2413346。
- 输出完整函数，说明为什么不能在这里删除队首。
- 完成后参与 make 和注入测试，确认空队列返回 NULL、非空队列返回队首。

[RELY]
可以依赖的东西：
- struct run_queue 的 run_list。
- struct proc_struct 的 run_link。
- list_empty(list_entry_t *list)、list_next(list_entry_t *listelm)，来自 libs/list.h。
- le2proc(le, member) 宏来自 proc.h，用于把链表结点转回 proc_struct。
- run_list 是哨兵，list_next(&rq->run_list) 是队首结点。
- schedule() 的调用顺序：next = pick_next(); 若 next != NULL，再 sched_class_dequeue(next); 因此 pick_next 只选择。
- 队列为空时 schedule() 会回退到 idleproc，所以 pick_next 必须返回 NULL。

[GUARANTEE]
必须交付：
1. 完整的 static struct proc_struct *RR_pick_next(struct run_queue *rq)。
2. 空队列返回 NULL。
3. 非空队列返回 list_next(&rq->run_list) 对应的 proc_struct。
4. 不删除结点、不修改 proc_num、不修改 time_slice。
5. 保留 //lab6 function2 注释和学号 2413346。

[SPECIFICATION]
RR_pick_next(rq)
  Pre-Condition：
  - rq 非空。

  Post-Condition：
  - 队列为空：返回 NULL。
  - 队列非空：返回队首进程的 proc_struct 指针。

  Case 1：空队列。
  - 返回 NULL，由 schedule() 选择 idleproc。

  Case 2：非空队列。
  - 返回 le2proc(list_next(&rq->run_list), run_link)。

  Requirements：
  - 只选择，不删除；删除由 schedule() 调用 dequeue 完成。
  - 不修改 run_list、proc_num、proc->rq、time_slice。
  - 空队列不得解引用任何结点。
  - 验收：mock 进程入队后 pick_next 返回该进程；空队列返回 NULL。
````

#### 实现迭代过程

本函数经历了 1 次代码生成，随后在静态核对时补充了注释，未发生逻辑返工。

---

##### 第一次迭代

**最终结果：**

经过 1 次代码生成，本函数目前：

- 用 `list_empty(&(rq->run_list))` 判断空队列，空队列返回 `NULL`。
- 非空时返回 `le2proc(list_next(&(rq->run_list)), run_link)`。
- 函数内部没有 `list_del`、没有 `proc_num--`，把删除留给 `schedule()`。
- 编译结果：编译成功；mock 进程入队后 `pick_next` 返回该进程。

5. `RR_proc_tick()`

以下是根据本次实现过程整理的最终提示词：

````markdown
[PROMPT]
我正在完成 ucore Lab6 的功能模块二，现在实现 kern/schedule/default_sched.c 中的 RR_proc_tick()。

实现方式：
- 先读 sched.h、proc.h、sched.c、trap.c 和 tools/test_lab6.c，确认 tick 只做时间片记账，不直接调度。
- 只填写 RR_proc_tick()，保留 //lab6 function2 标记和学号 2413346。
- 输出完整函数，说明 time_slice 和 need_resched 的关系。
- 完成后参与 make 和注入测试，确认 time_slice 由 1 变 0 时 need_resched == 1。

[RELY]
可以依赖的东西：
- struct proc_struct 的 time_slice、need_resched。
- struct run_queue 指针 rq（本函数不使用其字段，但签名要求保留）。
- 时钟中断路径：interrupt_handler → sched_class_proc_tick(current) → 当前调度类的 proc_tick。
- sched_class_proc_tick 对 idleproc 特殊处理（直接置 need_resched），不会调用本函数。
- schedule() 在 trap 返回路径上根据 need_resched 决定是否调度。
- tools/test_lab6.c 设置 time_slice = 1、need_resched = 0，调用 proc_tick 后断言 time_slice == 0、need_resched == 1。

[GUARANTEE]
必须交付：
1. 完整的 static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)。
2. time_slice > 0 时减一。
3. time_slice == 0 时设置 proc->need_resched = 1。
4. 不直接调用 schedule()，不修改其他进程。
5. 保留 //lab6 function2 注释和学号 2413346。

[SPECIFICATION]
RR_proc_tick(rq, proc)
  Pre-Condition：
  - rq、proc 非空。
  - 由时钟中断路径调用，一次 tick 一次。

  Post-Condition：
  - 若 time_slice > 0：time_slice 减一。
  - 若 time_slice == 0：proc->need_resched = 1。

  Case 1：time_slice 由 1 变 0。
  - 同一次调用中设置 need_resched = 1。

  Case 2：time_slice 已经为 0。
  - 不再减成负数，但仍保证 need_resched = 1。

  Requirements：
  - 不在 tick 中调用 schedule()，避免中断上下文嵌套调度。
  - 不修改其他进程的 time_slice 或 need_resched。
  - 不修改队列结构。
  - 验收：time_slice 1 → 0，need_resched == 1。
````

#### 实现迭代过程

本函数经历了 1 次代码生成，随后在静态核对时补充了注释，未发生逻辑返工。

---

##### 第一次迭代

**最终结果：**

经过 1 次代码生成，本函数目前：

- 在 `time_slice > 0` 时执行 `proc->time_slice--`，避免出现负数。
- 在 `time_slice == 0` 时设置 `proc->need_resched = 1`。
- 不调用 `schedule()`，不修改其他进程。
- 编译结果：编译成功；`time_slice` 由 1 变 0 时 `need_resched == 1`。

6. `default_sched_class`

以下是根据本次实现过程整理的最终提示词：

````markdown
[PROMPT]
我正在完成 ucore Lab6 的功能模块二，现在定义 kern/schedule/default_sched.c 中的 default_sched_class。

实现方式：
- 先读 sched.h、default_sched.h、sched.c 和 tools/test_lab6.c，确认类名、五个函数指针和框架的选择方式。
- 只填写 default_sched_class，保留 //lab6 function2 标记和学号 2413346。
- 输出完整的 struct sched_class 定义，说明每个字段绑定的函数。
- 完成后参与 make、注入测试和 make grade，确认类名和接口检查通过。

[RELY]
可以依赖的东西：
- struct sched_class 定义于 sched.h，字段为 name、init、enqueue、dequeue、pick_next、proc_tick。
- 已经实现的 RR_init、RR_enqueue、RR_dequeue、RR_pick_next、RR_proc_tick。
- default_sched.h 中已有 extern struct sched_class default_sched_class 和 stride_sched_class。
- sched.c 的 sched_init() 当前选择 &default_sched_class；切换算法由 C 统一管理。
- tools/test_lab6.c 断言 default_sched_class.name 等于 "RR_scheduler"，五个函数指针非空。
- stride_sched_class 必须保留，测试会同时检查两个类。

[GUARANTEE]
必须交付：
1. 完整的 struct sched_class default_sched_class。
2. name = "RR_scheduler"。
3. 五个函数指针全部绑定到 RR 的实现。
4. 不删除、不改名 stride_sched_class，不改 sched_init() 的选择。
5. 保留 //lab6 function2 注释和学号 2413346。

[SPECIFICATION]
default_sched_class
  Post-Condition：
  - .name 指向字符串 "RR_scheduler"。
  - .init = RR_init。
  - .enqueue = RR_enqueue。
  - .dequeue = RR_dequeue。
  - .pick_next = RR_pick_next。
  - .proc_tick = RR_proc_tick。

  Case 1：注入测试检查类名。
  - name 必须与 "RR_scheduler" 完全一致，大小写和拼写不能变。

  Case 2：测试检查函数指针。
  - 五个指针都必须非空，且指向本文件的 static 函数。

  Requirements：
  - 不在本文件切换 sched_class，选择由 sched_init() 负责。
  - 不删除或改名 stride_sched_class，两个类对象共存。
  - 验收：`[Test RR Scheduler] PASS`，`make grade` 的 RR Scheduler 为 OK。
````

#### 实现迭代过程

本类对象经历了 1 次代码生成，未发生逻辑修订。

---

##### 第一次迭代

**最终结果：**

经过 1 次代码生成，本类对象目前：

- 类名为 `"RR_scheduler"`，与评分脚本检查的字符串一致。
- 五个函数指针分别绑定 `RR_init`、`RR_enqueue`、`RR_dequeue`、`RR_pick_next`、`RR_proc_tick`。
- 没有修改 `sched_init()` 的选择逻辑，当前系统仍选择 `default_sched_class`。
- 没有删除或改名 `stride_sched_class`。
- 编译和注入测试结果：`[Test RR Scheduler] PASS`。

---

#### 模块整体构建迭代补充

五个接口和类对象的逻辑均一次成型，构建与验证阶段遇到两个问题，记录如下：

1. **基线缺少 `default_pmm_manager`，整机链接失败。**

   - **现象**：`make` 在链接阶段报
     `undefined reference to 'default_pmm_manager'`，无法生成 `bin/kernel`。
   - **原因**：Lab6 迁移时 `kern/mm/default_pmm.c` 只拷回了 `best_fit_*` 函数，遗漏了
     `const struct pmm_manager default_pmm_manager` 对象；`kern/mm/pmm.c` 的 `init_pmm_manager()` 会引用它。
     这是前序实验迁移遗漏，不是 RR 模块的逻辑错误。
   - **解决**：按 Lab5 的同一组 best-fit 函数补回 `default_pmm_manager`，加“基线修复”注释；
     随后 `make` 和 `make grade` 通过。
   - **提示词同步**：在 `[PROMPT]` 中明确“基线问题单独修复并加注释”，避免把内存管理符号混进 RR 实现。

2. **QEMU 的 `sched result: 1 1 1 1 1` 不是优先级 bug。**

   - **现象**：`priority` 把子进程优先级设为 1～5，但 RR 下五个子进程的 `acc` 大致相等，
     `sched result` 为 `1 1 1 1 1`。
   - **原因**：RR 不读取 `lab6_priority`，每个进程一个时间片、机会均等；优先级只在 Stride 中
     参与 `BIG_STRIDE / priority` 的步长计算。
   - **处理**：不需要修改代码；在报告 4.2.5/4.2.6 和分析题 4 中把它解释为 RR 的正确现象。

**最终验证：**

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

`make grade`：RR Scheduler、Stride Scheduler、check output 全 OK，`Total Score: 60/60`。
