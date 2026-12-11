### 功能模块：调度器框架准备、代码更新与理解

**负责人：** 2411033-季艾佳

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

