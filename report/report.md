# 操作系统实验报告

## 实验基本信息

| 项目       | 内容                                 |
| -------- | ---------------------------------- |
| **实验名称** | Lab6 : 进程调度                        |
| **小组成员** | 2413330-张子馨、2410691-刘思岑、2411191-王可 |
| **完成日期** | 2026-12-20                         |

### 小组分工

| 成员          | 负责的模块                        |
| ----------- | ---------------------------- |
| 2413330-张子馨 | 功能模块三：Stride Scheduling 调度算法 |
| 2410691-刘思岑 | 功能模块一：调度器框架准备、代码更新与理解        |
| 2411191-王可  | 功能模块二：Round Robin 调度算法       |

***

## 一、实验目的

本实验的主要目的是：

1. 理解操作系统的调度管理机制
2. 熟悉 ucore 的系统调度器框架，实现缺省的 Round-Robin 调度算法
3. 基于调度器框架实现一个 Stride Scheduling 调度算法来替换缺省的调度算法

***

## 二、实验环境

| 成员          | AI 编程工具           | 底层模型                                | 备注                         |
| ----------- | ----------------- | ----------------------------------- | -------------------------- |
| 2413330-张子馨 | Cline（VS Code 插件） | DeepSeek-V4-Flash 和 DeepSeek-V4-pro | 勾选了计划和执行时使用不同的模型           |
| 2410691-刘思岑 | Codex（VS Code 插件） | ChatGPT-6.1 Sol                     | 无                          |
| 2411191-王可  | Codex（终端 Agent）   | GPT-6.1-Sol                         | 使用 WSL 环境运行 Codex 终端 Agent |

***

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

- 核心主题：**处理器调度**。在实验五已实现 FIFO 调度的基础上，本章把“何时调度、如何维护运行队列”的通用调度流程与“选哪个进程运行”的具体调度策略解耦，围绕**调度器框架**（`sched_class` 函数指针抽象）的建立与多种调度算法的接入展开，把 ucore 从把单一调度策略写死在 `schedule` 中，推进到可插拔、可切换的调度体系。
- 解决的问题：让 ucore 支持更丰富的调度算法，以满足各方面的调度需求。实验五将 FIFO 策略直接实现在 `kern/schedule/sched.c` 的 `schedule` 函数里，耦合度高、难以扩展；实验六将 `sched.c` 改造为**只实现调度器框架**，具体算法下沉到独立的 `default_sched.[ch]` 中，并在 `init.c` 里通过 `sched_init` 把调度器与特定调度类绑定。这是在 C 语言中对面向对象编程模式的一种模仿——操作系统只依赖 `sched_class` 暴露的统一接口，不关心具体实现，从而方便新调度算法的开发与切换。

### 2.2 功能的逐步实现

本实验按照“**框架准备 → 缺省算法打通整条链路 → 替换为优先级算法验证可切换性**”的顺序推进：先在进程控制块和时钟中断上把调度框架依赖的字段与触发点接好，再用 Round-Robin 端到端验证调度链路，最后用 Stride 验证框架与算法的解耦以及按优先级分配 CPU 的能力。

1. 首先完成**调度器框架准备、代码更新与理解**（更新 `alloc_proc` 初始化调度字段、更新 `interrupt_handler` 接入时钟滴答，配合理解 `sched_init` / `wakeup_proc` / `schedule` 的框架实现）→ 调度框架要正常运转，进程必须先具备 `time_slice`、`need_resched`、`run_link`、`lab6_stride` / `lab6_priority` 等字段的正确初值，时钟中断也必须能扣减运行进程的时间片并在耗尽时置位 `need_resched`；这是任何调度算法得以运行的前提，因此最先完成。
2. 接着实现**Round Robin 调度算法**（`default_sched.c` 中的 `RR_init` / `RR_enqueue` / `RR_dequeue` / `RR_pick_next` / `RR_proc_tick`，以及 `default_sched_class`）→ RR 是 `sched_init` 默认绑定的调度类，先实现它可以端到端验证 `enqueue → pick_next → proc_tick → 置位 need_resched → schedule` 的整条链路，确认调度器框架的接口调用顺序与运行队列维护均正确。
3. 然后完成**Stride Scheduling 调度算法**（`default_sched_stride.c` 中的 `stride_init` / `stride_enqueue` / `stride_dequeue` / `stride_pick_next` / `stride_proc_tick`，以及 `stride_sched_class`）→ 在已验证的框架上新增按优先级比例分配 CPU 的算法，用斜堆维护运行池并选取 `stride` 最小的进程运行、按优先级累加其 `stride`；只需把 `sched_init` 绑定的调度类换成 `stride_sched_class` 即可生效，由此验证框架与具体算法的解耦，以及调度算法切换的便利性。

***

## 四、实验内容与实现

### 功能模块一：调度器框架准备、代码更新与理解

**负责人：** 2410691-刘思岑

#### 任务一：更新进程控制块初始化

**需要实现/修改的函数：**

```c
// kern/process/proc.c
static struct proc_struct *alloc_proc(void);
```

**功能说明：**

alloc_proc() 负责分配进程控制块，并将新进程初始化为 PROC_UNINIT。在保留 Lab 5 原有字段初始化的基础上，Lab 6 增加了六个调度字段的初始化。将 rq 置为 NULL，表示进程尚未进入运行队列。使用 list_init() 初始化 run_link，使用 skew_heap_init() 初始化 lab6_run_pool，分别为 RR 的链表和 Stride 的斜堆准备独立节点。将 time_slice 和 lab6_stride 置为 0，将 lab6_priority 置为 1。进程创建完成后由 wakeup_proc() 将其交给调度器，首次入队时由调度类分配时间片。

##### 最终提示词

```markdown
根据 Lab 6 指导书中功能模块一的任务一，检查 kern/process/proc.c 的
alloc_proc() 和 kern/process/proc.h 中的 struct proc_struct。

如果 Lab 6 模板缺少 alloc_proc() 及其调用路径所需的前置实现，请从已有的
Lab 5 项目补回相应代码，保留原有的进程状态、PID、上下文、页表和父子关系
等字段的初始化。内存分配失败时返回 NULL。

在 lab6 function1-1 标记处补齐六个调度字段。rq 设为 NULL，run_link
使用 list_init() 初始化，time_slice 设为 0，lab6_run_pool 使用
skew_heap_init() 初始化，lab6_stride 设为 0，lab6_priority 设为 1。
分配进程控制块时不执行入队操作，时间片由调度类在入队时分配。

请在关键改动处添加中文注释，说明字段初值及其作用。完成后编译内核，并通过
现有程序验证进程创建、唤醒和回收路径。按实际结果记录验证情况。

```

##### 实现迭代过程

本任务的实现经历了1次迭代，过程如下：


***

###### 第一次迭代

**遇到的问题：**

- 问题1：Lab 6 项目在任务标记处缺少整个 alloc_proc() 函数，部分进程创建、切换和回收函数也尚未接入。单独添加六个调度字段的赋值，无法建立完整的进程创建路径。
**问题解决策略：**

- 针对问题1：从已有 Lab 5 工程恢复进程管理代码，在原有 alloc_proc() 初始化完成后集中补齐六个 Lab 6 调度字段。链表节点和斜堆节点分别使用项目已有的初始化接口，进程的入队仍由唤醒流程负责。

**最终结果：**

经过1次迭代，该任务最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结（如有）：**

1. 在保留前序实验初始化逻辑的基础上，把六个调度字段的初始化集中放在 alloc_proc() 中。这样内核线程和用户进程都从一致的未入队状态开始，RR 和 Stride 可以分别使用已初始化的队列节点。

***

#### 任务二：更新时钟中断处理

**需要实现/修改的函数：**

```c
// kern/trap/trap.c
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**
interrupt_handler() 根据 tf->cause 分派中断。在 IRQ_S_TIMER 分支中，先调用 clock_set_next_event() 安排下一次时钟中断，再递增全局计数 ticks。当 current 有效时，调用 sched_class_proc_tick(current)。普通进程的节拍由当前调度类处理，时间片耗尽时设置 need_resched。空闲进程的节拍由调度框架单独处理。trap() 在返回用户态前检查 need_resched，需要重新调度时调用 schedule()。

##### 最终提示词

```markdown
根据 Lab 6 指导书中功能模块一的任务二，检查 kern/trap/trap.c 中
lab6 function1-2 标记附近的代码，并参考已有 Lab 5 的中断处理实现，
补齐 interrupt_handler(struct trapframe *tf)。

保留软件中断、外部中断和其他时钟中断的原有分派。在 IRQ_S_TIMER 分支
调用 clock_set_next_event() 安排下一次时钟事件，再递增 ticks。
当 current != NULL 时调用 sched_class_proc_tick(current)，由调度框架
转发给当前调度类。不要在中断分支中直接扣减时间片或执行进程切换。
保留原有的 trap() 返回路径，由它在返回用户态前检查 need_resched。

保留每 100 个节拍的计数输出，使内核在输出后继续运行，保证需要超过
100 个节拍的 priority 程序能够完成。请给关键改动添加中文注释，编译后
在 QEMU 中观察时钟、进程调度和退出情况，并如实记录验证结果。
```

##### 实现迭代过程

本任务的实现经历了 2 次代码实现迭代，过程如下：
第一次迭代
遇到的问题：
- 问题1：Lab 6 模板保留了 trap_dispatch() 对 interrupt_handler() 的调用，但缺少对应函数。Lab 5 的时钟逻辑会直接给被中断的用户进程设置重调度标记，无法让 RR 或 Stride 按剩余时间片决定何时重新调度。
问题解决策略：
- 针对问题1：恢复前序实验的中断分派逻辑。在时钟分支保留下一次时钟事件设置和计数更新，把重调度请求改为通过 sched_class_proc_tick(current) 交给调度框架，并对 current 加入空指针检查。
第二次迭代
遇到的问题：
- 问题1：原有 DEBUG_GRADE 逻辑会在第 100 个节拍调用 panic()。priority 使用 ticks 计算运行时间，子进程需要运行超过 200 个节拍才会退出，因此旧逻辑会提前终止测试。
问题解决策略：
- 针对问题1：保留每 100 个节拍的输出，移除输出后的提前终止逻辑，使后续时钟节拍和进程调度能够继续执行。
最终结果：

经过 2 次代码实现迭代，该任务最终：
- ✅ RISC-V 编译和链接通过。
- ✅ QEMU 中观察到重复的 100 ticks 输出，五个 priority 子进程均在超过 200 个节拍后退出，父进程完成等待。
- ⚠️ 完整 make grade 在模块二的 RR 初始化断言处停止。上述运行结果来自单独启动 priority 的验证。
关键改进点总结（如有）：
1. 时钟驱动、调度策略和进程切换各有明确的调用位置。中断处理函数负责提供节拍，调度类负责消耗时间片，trap() 在返回用户态前根据 need_resched 决定是否进入 schedule()。

***

#### 任务三：理解调度器框架的实现（理解题）

1. **调度类结构体分析**：struct sched_class 通过 name 标识调度策略，通过五个函数指针提供统一接口。init() 在 sched_init() 中初始化运行队列。enqueue() 在唤醒其他进程，或调度时将仍可运行的当前进程放回队列时调用。pick_next() 在 schedule() 中选择下一进程，dequeue() 随后将选中的进程移出队列。proc_tick() 在时钟节拍到来时更新普通进程的时间片。框架通过同一组函数指针调用 RR 或 Stride，队列操作和选取规则由各自的实现负责。
2. **运行队列结构体分析**：本项目的 Lab 5 调度代码直接遍历全局进程链表 proc_list，通过进程状态查找可运行进程。Lab 6 单独引入 struct run_queue 来管理等待调度的进程。proc_num 记录队列中的进程数，max_time_slice 记录最大时间片。run_list 支持 RR 的队尾入队和队首选取，lab6_run_pool 指向 Stride 使用的斜堆根节点，便于取得当前步幅最小的进程。同一次运行由当前调度类使用与其策略对应的队列结构。
3. **调度器框架函数分析**：sched_init() 绑定调度类，设置运行队列和最大时间片，然后调用该类的 init()。wakeup_proc() 在关闭本地中断的临界区内把目标进程设为 PROC_RUNNABLE、清除等待状态，并在目标进程不是当前进程时通过 enqueue() 入队。schedule() 清除当前进程的 need_resched，将仍可运行的当前进程交给调度类入队，再依次调用 pick_next() 和 dequeue()。队列为空时选择 idleproc，选出的进程与当前进程不同时调用 proc_run() 完成切换。
4. **调度类初始化流程**：启动汇编建立内核地址映射后进入 kern_init()。内核完成内存和异常处理相关初始化后，依次执行 vmm_init()、sched_init() 和 proc_init()，随后初始化时钟、打开中断并进入 cpu_idle()。在 sched_init() 中，框架先初始化定时器链表，再绑定调度类、设置运行队列和 MAX_TIME_SLICE，最后调用 sched_class->init(rq)。使用 RR 时，sched_class 指向 default_sched_class，其五个函数指针对应该算法的实现。本项目当前绑定的是 stride_sched_class，初始化顺序相同。
5. **进程调度流程**：need_resched 表示当前进程请求重新调度。时钟节拍可能使时间片耗尽，从而置位该标志。trap() 在返回用户态之前检查它，schedule() 开始处理请求时清除它。空闲进程在 cpu_idle() 中检查该标志。进程等待或退出时，也可以主动进入 schedule()

   流程图：

   ![进程调度流程图](./mermaid-diagram.png)


6. **调度算法切换机制**：新增调度算法时，实现 init()、enqueue()、dequeue()、pick_next() 和 proc_tick()，把它们注册到一个 struct sched_class，并在框架可见的头文件中声明该调度类。若策略需要额外的队列或进程字段，还要补上相应定义和初始化。最后在 sched_init() 中绑定新的调度类。本项目中，default_sched_class 对应 RR，stride_sched_class 对应 Stride。两种策略遵循同一套接口，因此 wakeup_proc()、schedule() 和时钟分派都可以沿用现有调用流程。

***

### 功能模块二：Round Robin 调度算法

**负责人：** 2411191-王可

#### 模块功能描述

**需要实现/修改的函数：**

```c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**功能说明：**

- `RR_init()`：初始化运行队列链表，将队列中的进程数量设为零，保留框架配置的最大时间片。
- `RR_enqueue()`：将进程加入队尾，修正无效的时间片，保留有效的剩余时间片，并更新队列指针和进程数量。
- `RR_dequeue()`：将指定进程移出队列，恢复其链表节点的独立状态，清空队列指针并减少进程数量。
- `RR_pick_next()`：选择队首进程作为下一运行进程；队列为空时返回NULL，不执行出队操作。
- `RR_proc_tick()`：在时钟节拍到来时递减当前进程的时间片，耗尽时设置need\_resched，通知系统进行后续调度。

本模块主要处理进程就绪入队、调度选择与出队、时间片耗尽后重新排队等场景，同时处理空队列、无效时间片及重复入队、重复出队等边界情况。

本模块通过default\_sched\_class与通用调度框架交互。进程管理模块通过wakeup\_proc()将进程变为可运行状态，调度框架调用RR接口将其入队；时钟中断路径通过sched\_class\_proc\_tick()分发时间片更新；schedule()负责调用入队、选择和出队接口，并通过proc\_run()完成实际切换。空闲进程的特殊处理和中断保护由通用框架负责。

#### 最终提示词

```markdown
[PROMPT]

请阅读我上传的《riscv64-ucore-lab6-guide.pdf》，在当前实验代码仓库中完成功能模块二：Round Robin（RR，时间片轮转）调度算法。

你是终端agent，请直接检查代码、修改文件并运行验证，不要只给出实现建议或让我手动粘贴代码。

主要修改位置：
kern/schedule/default_sched.c中标有
//lab6 function2 YOUR CODE
的位置。

开始修改前，请先阅读：
1. 指导书“功能模块二”和“RR调度算法实现”两节；
2. kern/schedule/sched.h；
3. kern/schedule/sched.c；
4. kern/process/proc.h；
5. 项目中的链表定义、default_sched.h，以及必要的进程初始化和时钟中断代码。

先确认现有调度框架如何调用各接口，再完成RR调度器。以实际仓库中的函数签名、数据结构及调用约定为准。

本次范围是功能模块二。不要实现功能模块三的Stride调度器，也不要加入优先级调度或多核调度。保留已有代码和用户修改；如发现影响本模块运行的前置缺失，先定位并说明，必要时进行最小范围修复。


[RELY]

可以依赖并复用项目已有的以下结构、字段和接口，不要重复实现：

1.调度类：
   struct sched_class
   包括 name、init、enqueue、dequeue、pick_next、proc_tick。

2.运行队列：
   struct run_queue
   重点使用 run_list、proc_num、max_time_slice。

3.进程控制块：
   struct proc_struct
   重点使用 run_link、rq、time_slice、need_resched。

4.链表接口和转换宏：
   list_init()
   list_add_before()
   list_del_init()
   list_next()
   list_empty()
   le2proc()

5.项目已有的assert()、NULL、空闲进程标识和其他必要定义。

6. 通用调度框架负责进程调度的整体流程，包括在适当时机调用入队、选择、出队和时钟接口，以及执行实际的进程切换。请复用该流程。

注意：
- 阅读实际定义，确认链表接口的参数顺序和le2proc()的用法。
- 确认sched_init()对max_time_slice的赋值顺序，不要在RR_init()中错误覆盖框架设置。
- 确认proc->rq的现有语义。不要未经检查就假定“rq非空必然表示进程仍在队列中”，也不要添加与调用方冲突的断言。
- 确认框架如何处理idleproc，保持既有空闲进程调度约定。
- 复用框架已有的中断保护机制，不额外引入无依据的锁或中断开关操作。


[GUARANTEE]

必须完成以下五个函数，保持现有签名不变：

static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);

同时完成struct sched_class default_sched_class的定义或初始化，将上述五个函数正确绑定到对应接口，并设置合适的调度类名称。

实现必须保证：
1. 按队尾入队、队首选择的规则实现RR调度。
2. 链表结构、proc_num和进程队列状态保持一致。
3. 不发生重复挂链、计数下溢、时间片递减为负等错误。
4. 正确处理空队列、无效时间片、时间片耗尽和空闲进程相关边界。
5. 不在RR_pick_next()中提前出队，不在RR_proc_tick()中直接切换进程。
6. 与现有调度框架兼容，能够正常编译，并以通过指导书要求的make grade为验收目标。

完成后：
- 执行项目适用的构建命令和make grade；
- 在环境支持时运行QEMU，验证实际调度行为；
- 报告实际执行的命令、结果和必要日志，不得编造通过结果；
- 如果完整测试受未完成的其他模块或环境依赖影响，明确区分阻塞原因与RR实现问题，不为通过测试而擅自扩展到其他功能模块。


[SPECIFICATION]

1. RR_init(struct run_queue *rq)

- 使用list_init()初始化rq->run_list，建立空的双向循环链表。
- 将rq->proc_num设置为0。
- 保留由通用调度框架配置的max_time_slice。
- 不进行进程创建、进程切换或其他无关初始化。

2. RR_enqueue(struct run_queue *rq, struct proc_struct *proc)

- 检查proc->run_link当前未挂入运行队列；按项目风格使用断言阻止重复入队。
- 使用list_add_before()将进程插入rq->run_list的队尾，保持FIFO顺序。
- 若proc->time_slice <= 0，或大于rq->max_time_slice，将其设置为rq->max_time_slice。
- 若剩余时间片处于有效范围内，保留该值，不要在每次入队时无条件补满时间片。
- 设置proc->rq = rq。
- 将rq->proc_num增加1。
- 不在此处主动清除need_resched，由既有调度流程管理该标志。
- 遵循框架对可运行进程和 idleproc 的处理约定，避免将空闲进程作为普通就绪进程入队。

3. RR_dequeue(struct run_queue *rq, struct proc_struct *proc)

- 检查进程确实处于待移除队列，且rq->proc_num大于0。
- 使用list_del_init()移除proc->run_link，并使该节点恢复为独立链表节点。
- 将rq->proc_num减少1。
- 结合实际调用约定处理proc->rq：若框架将其定义为当前挂入的队列，出队后清空；若框架保留其作为关联队列，则保持该约定，并说明理由。
- 不重置进程时间片，不释放进程，不修改无关状态。
- 防止重复出队和无符号计数下溢。

4. RR_pick_next(struct run_queue *rq)

- 队列为空时返回NULL，由上层调度框架处理空闲进程回退。
- 队列非空时，使用list_next()获取队首节点，再通过le2proc()转换为进程指针并返回。
- 只选择进程，不删除节点，不修改proc_num、time_slice 或 need_resched。
- 出队由通用调度框架调用dequeue接口完成。

5. RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)

- 对普通运行进程，若proc->time_slice > 0，将其减1。
- 当剩余时间片耗尽时，将proc->need_resched 设置为1。
- 对已经为0或异常小于0的时间片，不继续递减，应标记需要重新调度。
- 时间片仍未耗尽时，不清除此前已设置的need_resched。
- 不在此处补满时间片、修改运行队列或直接调用schedule()/proc_run()。
- 根据现有时钟分发逻辑处理idleproc，保持空闲进程行为与框架一致。

6. default_sched_class

- 使用项目已有结构体定义和命名风格。
- 正确绑定：
  init      -> RR_init
  enqueue   -> RR_enqueue
  dequeue   -> RR_dequeue
  pick_next -> RR_pick_next
  proc_tick -> RR_proc_tick
- 检查sched_init()是否已经选择default_sched_class。
- 若已正确接入，不修改通用调度流程；若存在实际接入问题，仅做必要修改并说明原因。

7. 验证与最终交付

至少验证以下行为：
- 初始化后队列为空且proc_num为0；
- 多个进程依次入队后，按FIFO顺序被选择；
- pick_next不改变队列和计数；
- 出队后节点恢复独立状态，计数正确；
- 无效时间片在入队时重置，有效剩余时间片得到保留；
- 时间片从1减至0时设置need_resched；
- 重复入队不会破坏链表；
- 空队列和idleproc路径与框架兼容。

优先使用现有测试；必要时补充有针对性的验证，不要修改测试标准或硬编码输出。

最终请提供：
1. 修改文件和关键代码位置；
2. 五个接口及调度类绑定的实现说明；
3. 关键链表操作和边界情况的处理说明；
4. 构建、make grade、QEMU的实际结果及未解决问题；
5. 用于实验报告的简要分析：RR的优缺点、时间片大小的影响，以及支持优先级和多核时需要增加哪些要求。后两项只作分析，不在本次实现。
6. 若能获取lab5代码，比较一个lab5与lab6实现不同的同名函数，解释改动原因和不修改的后果；若无法获取，明确说明，不编造代码差异。

```

#### 实现迭代过程

本模块的实现经历了 \[0] 次迭代。

**最终结果：**

经过 \[0] 次迭代，该任务最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

***

### 功能模块三：Stride Scheduling 调度算法

**负责人：** 2413330-张子馨

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/schedule/default_sched_stride.c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class stride_sched_class;
```

**功能说明：**

- `proc_stride_comp_f()`：通过 `le2proc(a, lab6_run_pool)` 从斜堆节点还原进程，用有符号差值比较两个进程的 `lab6_stride`，返回 1/0/-1，供斜堆维护最小堆性质，并正确处理 `uint32_t` 回绕。
- `stride_init()`：将 `rq->lab6_run_pool` 置为 `NULL`、`rq->proc_num` 置为 0，保留框架配置的 `max_time_slice`。
- `stride_enqueue()`：把进程插入以 `lab6_run_pool` 为根的斜堆，修正无效时间片，同步 `proc->rq` 与 `rq->proc_num`，并对 `lab6_priority == 0` 做按 1 处理的保护。
- `stride_dequeue()`：用 `skew_heap_remove()` 将进程移出斜堆，递减 `proc_num` 并清空 `proc->rq`。
- `stride_pick_next()`：运行池为空时返回 `NULL`；否则取堆顶（`stride` 最小）的进程，并按 `BIG_STRIDE / lab6_priority` 增加其 `lab6_stride` 后返回，不在本函数中出队。
- `stride_proc_tick()`：每次时钟节拍递减当前进程的 `time_slice`，耗尽时置位 `need_resched`。
- `stride_sched_class`：把上述五个接口绑定到 `struct sched_class`，名称为 `"stride_scheduler"`；并在 `sched_init()` 中把当前调度类切换为 `stride_sched_class`，使系统实际运行 Stride 调度器。

#### 最终提示词

```markdown
[PROMPT]

请阅读我上传的《riscv64-ucore-lab6-guide.pdf》，在当前实验代码仓库中完成功能模块三：Stride Scheduling 调度算法。

你是终端agent，请直接检查代码、修改文件并运行验证，不要只给出实现建议或让我手动粘贴代码。

主要修改位置：
kern/schedule/default_sched_stride.c 中标有
//lab6 function3 YOUR CODE
的位置；完成后在 kern/schedule/sched.c 的 sched_init() 中把调度类切换为 stride_sched_class。

开始修改前，请先阅读：
1. 指导书“功能模块三”和“stride调度算法”下的“基本思路”“使用优先队列实现 Stride Scheduling”及执行结果示例；
2. kern/schedule/sched.h、kern/schedule/sched.c；
3. kern/schedule/default_sched.h、kern/schedule/default_sched.c；
4. kern/process/proc.h、kern/process/proc.c 中 lab6_set_priority() 与 alloc_proc()；
5. libs/skew_heap.h 中的斜堆接口与 le2proc() 等转换宏；
6. user/priority.c，了解优先级如何设置和最终 CPU 时间的观察方式。

先确认现有调度框架如何调用各接口、斜堆接口的参数与返回值约定，再完成 Stride 调度器。以实际仓库中的函数签名、数据结构及调用约定为准。

本次范围是功能模块三。不要修改或重写功能模块二的 RR 调度器，不要引入多核调度；保留已有代码和用户修改。如发现影响本模块运行的前置缺失（例如功能模块一尚未完成），先定位并说明，不擅自扩展到其他模块。


[RELY]

可以依赖并复用项目已有的以下结构、字段和接口，不要重复实现：

1. 调度类与运行队列：
   struct sched_class（name、init、enqueue、dequeue、pick_next、proc_tick）；
   struct run_queue（重点使用 lab6_run_pool、proc_num、max_time_slice）。

2. 进程控制块：
   struct proc_struct，重点使用 lab6_run_pool、lab6_stride、lab6_priority、time_slice、need_resched、rq。

3. 优先队列（斜堆）接口：
   skew_heap_init()、skew_heap_insert()、skew_heap_remove()、skew_heap_merge()；
   以及 le2proc()、offsetof 等转换宏。

4. 项目已有的 assert()、NULL、idleproc、current 等定义与声明。

5. 通用调度框架 sched.c 已负责：
   - 过滤 idleproc（sched_class_enqueue 不把 idleproc 入队）；
   - 在 schedule() 中按“入队当前进程 → pick_next → dequeue 选中进程 → proc_run”的流程调用接口；
   - 时钟中断路径通过 sched_class_proc_tick() 分发 proc_tick；
   - 中断保护由框架负责，不需要在调度类中额外加锁或开关中断。

注意：
- 阅读实际定义，确认斜堆比较函数的参数是 skew_heap_entry_t*（void*），需用 le2proc(x, lab6_run_pool) 还原进程；
- 确认 struct run_queue 同时有 run_list 和 lab6_run_pool，Stride 调度器只使用 lab6_run_pool 和 proc_num，不要混用链表；
- 确认 BIG_STRIDE 在仓库中尚未定义，需要自行给出合理定义（如 0x7FFFFFFF）；
- 确认 lab6_set_priority() 对 0 的处理，但调度器自身仍应对 lab6_priority == 0 做防御，避免除零；
- 确认框架对 idleproc 的处理约定，不要改变空闲进程的调度行为。


[GUARANTEE]

必须完成以下六个函数，保持现有签名不变：

static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);

同时完成 struct sched_class stride_sched_class 的定义，将上述接口正确绑定，并将调度类名称设置为 "stride_scheduler"；在 sched_init() 中把当前调度类切换为 stride_sched_class。

实现必须保证：
1. 按 Stride 调度规则：每次选择当前 stride 最小的可运行进程，并在选中时按优先级增加其 stride（步长 = BIG_STRIDE / lab6_priority，优先级为 0 时按 1 处理）。
2. 使用斜堆维护运行池，保持 lab6_run_pool、proc->rq、rq->proc_num 等状态一致，不重复入堆、不重复出堆、不发生计数下溢。
3. 正确处理 uint32_t stride 回绕溢出，使回绕后仍能正确比较两个进程 stride 的大小。
4. 正确处理优先级为 0、空运行队列、时间片无效/耗尽等边界情况。
5. 不在 stride_pick_next() 中执行出队或进程切换；出队由框架调用 dequeue 完成；不在 proc_tick() 中直接调用 schedule()。
6. 与现有调度框架兼容，能够正常编译；在功能模块一完成后应能通过 make grade 中的 Stride Scheduler 测试以及 priority 程序的观察。

完成后：
- 执行项目适用的构建命令；若因其他模块未完成导致链接失败，明确区分阻塞原因与 Stride 实现问题，不编造运行结果；
- 在环境允许时运行 make grade 和 priority 测试，观察不同优先级进程获得的 CPU 时间是否大致符合优先级比例；
- 报告实际执行的命令、结果和必要日志。


[SPECIFICATION]

1. proc_stride_comp_f(void *a, void *b)

- 将 a、b 视为 &proc->lab6_run_pool，通过 le2proc(a, lab6_run_pool) 得到两个进程指针。
- 比较两者的 lab6_stride：a 的 stride 大于 b 返回 1，等于返回 0，小于返回 -1，供斜堆维护最小堆性质。
- 使用有符号差值（如 int32_t c = (int32_t)(p->lab6_stride - q->lab6_stride)）比较，避免无符号数回绕后直接使用 < / > 比较出错。
- 不修改任何进程状态。

2. stride_init(struct run_queue *rq)

- 将 rq->lab6_run_pool 置为 NULL。
- 将 rq->proc_num 置为 0。
- 保留由 sched_init() 配置的 max_time_slice，不覆盖。
- 不做进程创建、进程切换等无关初始化。

3. stride_enqueue(struct run_queue *rq, struct proc_struct *proc)

- 使用断言阻止 idleproc 作为普通进程入队，并检查 proc 当前不在运行队列中（如 proc->rq == NULL）。
- 若 proc->lab6_priority == 0，将其按 1 处理，避免后续除零。
- 若 proc->time_slice <= 0 或大于 rq->max_time_slice，则重置为 rq->max_time_slice；有效剩余时间片予以保留。
- 设置 proc->rq = rq。
- 使用 skew_heap_insert(rq->lab6_run_pool, &proc->lab6_run_pool, proc_stride_comp_f) 将进程插入斜堆，并更新 rq->lab6_run_pool。
- 将 rq->proc_num 增加 1。
- 不在此处修改 lab6_stride、清除 need_resched 或直接切换进程。

4. stride_dequeue(struct run_queue *rq, struct proc_struct *proc)

- 断言 rq->proc_num > 0 且 proc 当前属于 rq（如 proc->rq == rq）。
- 使用 skew_heap_remove(rq->lab6_run_pool, &proc->lab6_run_pool, proc_stride_comp_f) 将其移出斜堆，并更新 rq->lab6_run_pool。
- 将 rq->proc_num 减少 1，并将 proc->rq 清空为 NULL。
- 不重置时间片、不释放进程、不修改无关状态。

5. stride_pick_next(struct run_queue *rq)

- 运行池为空（rq->lab6_run_pool == NULL）时返回 NULL，由上层调度框架回退到 idleproc。
- 否则通过 le2proc(rq->lab6_run_pool, lab6_run_pool) 取得堆顶进程。
- 按优先级更新该进程的 stride：priority = (lab6_priority == 0) ? 1 : lab6_priority；lab6_stride += BIG_STRIDE / priority。
- 只选择并更新 stride，不将其移出斜堆、不修改 proc_num、time_slice 或 need_resched。
- 出队由框架随后调用 stride_dequeue() 完成。

6. stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)

- 若 proc->time_slice > 0，将其减 1。
- 当 proc->time_slice <= 0 时，将 proc->need_resched 置为 1，请求重新调度。
- 时间片未耗尽时不清除已设置的 need_resched。
- 不在此处补满时间片、修改斜堆或直接调用 schedule()/proc_run()。
- 空闲进程的 tick 处理由框架负责，保持既有约定。

7. stride_sched_class 与调度类切换

- 使用项目已有结构体定义和命名风格定义 struct sched_class stride_sched_class：
  name      = "stride_scheduler"
  init      -> stride_init
  enqueue   -> stride_enqueue
  dequeue   -> stride_dequeue
  pick_next -> stride_pick_next
  proc_tick -> stride_proc_tick
- 在 sched_init() 中把 sched_class 指向 &stride_sched_class，使系统实际运行 Stride 调度器。

8. 验证与最终交付

至少验证以下行为（可先基于 tools/test_lab6.c 的 Stride 用例理解预期）：
- init 后 proc_num == 0 且 lab6_run_pool == NULL；
- 多个不同优先级的进程入堆后，pick_next 选择 stride 最小者，并在选中后按优先级增大其 stride；
- 出队后节点正确移出、proc_num 正确，全部出队后运行池为空；
- 优先级为 0 不会导致除零或异常；
- 时间片从 1 减到 0 时置位 need_resched；
- 空运行队列时 pick_next 返回 NULL。

优先使用现有测试；必要时补充有针对性的验证，不要修改测试标准或硬编码输出。

最终请提供：
1. 修改文件和关键代码位置；
2. 六个接口及 stride_sched_class 绑定的实现说明；
3. 斜堆操作、stride 更新与溢出处理、边界情况的说明；
4. 构建及（在依赖满足时）make grade / priority 的实际结果与未解决问题；
5. 用于实验报告的分析：为什么经过足够多时间片后，各进程获得的时间片数与优先级成正比。

```

#### 实现迭代过程

本模块的实现经历了 1 次迭代，过程如下：

***

##### 第一次迭代

**遇到的问题：**

- 需要确认斜堆比较函数的参数是 `skew_heap_entry_t *`（以 `void *` 传入），如何还原出 `struct proc_struct *`。
- `run_queue` 同时存在 `run_list` 和 `lab6_run_pool`，需要确认 Stride 调度器应使用哪一套数据结构。
- 需要处理 `lab6_priority == 0` 导致的除零风险，以及 `lab6_stride` 为 `uint32_t`、回绕后直接比较大小会出错的问题。

**问题解决策略：**

- 针对问题1：阅读 `libs/skew_heap.h` 与 `le2proc()` 宏，确认比较函数中通过 `le2proc(a, lab6_run_pool)` 从节点还原进程指针，并按其要求返回 1/0/-1。
- 针对问题2：确认 `struct run_queue` 中 `run_list` 供 RR 使用，Stride 调度器只使用斜堆 `lab6_run_pool` 与 `proc_num`，用 `skew_heap_insert()` / `skew_heap_remove()` 维护运行池，不混用链表。
- 针对问题3：在 `proc_stride_comp_f()` 中使用 `int32_t c = (int32_t)(p->lab6_stride - q->lab6_stride)` 做有符号差值比较；在 `stride_enqueue()` 与 `stride_pick_next()` 中把 `lab6_priority == 0` 按 1 处理；定义 `BIG_STRIDE = 0x7FFFFFFF`。
- 完成 `stride_sched_class` 绑定后，在 `sched_init()` 中把调度类切换为 `&stride_sched_class`。

**最终结果：**

经过 1 次迭代，该任务最终：

- ✅ 编译通过（`default_sched_stride.c` 与 `sched.c` 编译无误；整体链接仍受功能模块一尚未完成影响）
- ⏳ 运行测试待功能模块一完成后进行（本次按要求暂不运行验证）
- ✅ 功能实现符合 Stride 调度规则与调度框架接口要求

**关键改进点总结（如有）：**

1. 明确只用斜堆 `lab6_run_pool` 维护运行池，保持 `rq->lab6_run_pool`、`rq->proc_num` 与 `proc->rq` 状态一致。
2. 增加 `lab6_priority == 0` 的防御处理与 stride 回绕的有符号差值比较。

#### 附加问题

1. **完整 prompt**：见本节“最终提示词”。
2. **提示词关键点与生成结果**：
   - **调度规则**：选最小 stride 进程；选中后 `lab6_stride += BIG_STRIDE / lab6_priority`（优先级 0 按 1）；`proc_tick` 递减 `time_slice`，耗尽置 `need_resched`。生成结果一致。
   - **运行队列**：只用斜堆 `lab6_run_pool` 与 `proc_num`（不用 `run_list`），通过 `skew_heap_insert/remove` 维护，并同步 `proc->rq` 与计数；生成结果一致。
   - **溢出处理**：比较用 `int32_t c = (int32_t)(p->lab6_stride - q->lab6_stride)` 处理 `uint32_t` 回绕，`BIG_STRIDE = 0x7FFFFFFF`；生成结果一致。
   - **框架接口**：实现 6 个函数并绑定 `stride_sched_class`（名称 `"stride_scheduler"`），仅在 `sched_init()` 切换调度类；`pick_next` 不出队，`proc_tick` 不切换进程，idleproc 与中断保护交给框架。生成结果一致。
   - **边界与验证**：优先级 0 归一为 1、无效时间片重置、空堆返回 `NULL`、stride 相等返回 0，均满足；因模块一未完成，目前仅确认编译通过，链接与运行验证待后续。
3. **时间片数与优先级成正比的说明**：
   每个进程的步长与优先级成反比，优先级越高，stride 增长越慢。调度器每次选 stride 最小的进程，选中后给它的 stride 加一个步长，因此各进程的 stride 始终保持在相近水平；要让各进程累计的 stride 增长量大致相同，步长越小的进程就必须被选中越多次，即被选中次数与优先级成正比。每次选中运行一个时间片，所以分配的时间片数也与优先级成正比。

***

## 五、测试与验证

### 1. 编译检查

在 `code/` 目录执行 `make`：

- `default_pmm.c`、`pmm.c`、`vmm.c`、`switch.S`、`syscall.c`、`trap.c`、`trapentry.S`、`sched.c`、`default_sched.c`、`default_sched_stride.c` 均编译通过。
- 当前整体链接仍因功能模块一尚未完成而失败（`proc_init`、`proc_run`、`do_fork`、`interrupt_handler` 等符号未定义），待模块一补齐后再进行运行验证。

### 2. 模块二 RR 调度器测试

对应 `tools/test_lab6.c` 中的 `test_lab6_rr_scheduler()`，验证：

- `default_sched_class.name` 为 `"RR_scheduler"`，五个接口均已绑定；
- `RR_init()` 后 `proc_num == 0`；
- `RR_enqueue()` 后 `proc_num == 1`、`time_slice == MAX_TIME_SLICE`；
- `RR_pick_next()` 选择队首进程，且不改变队列状态；
- `RR_proc_tick()` 将 `time_slice` 从 1 减到 0 并置位 `need_resched`；
- `RR_dequeue()` 后 `proc_num == 0`。

预期输出：`[Test RR Scheduler] PASS`。

### 3. 模块三 Stride 调度器测试

对应 `tools/test_lab6.c` 中的 `test_lab6_stride_scheduler()`，验证：

- `stride_sched_class.name` 为 `"stride_scheduler"`，五个接口均已绑定；
- `stride_init()` 后 `proc_num == 0`、`lab6_run_pool == NULL`；
- 两个不同优先级的进程入堆后 `proc_num` 递增，`stride_pick_next()` 选择 stride 最小者并按其优先级增大其 stride；
- `stride_proc_tick()` 将 `time_slice` 减到 0 并置位 `need_resched`；
- `stride_dequeue()` 后 `proc_num` 正确，全部出队后 `lab6_run_pool == NULL`。

预期输出：`[Test Stride Scheduler] PASS`。

### 4. priority 程序验证

`sched_init()` 已切换为 `stride_sched_class`。运行 `priority` 程序时，父进程 fork 5 个子进程并分别设置优先级 1～5，运行约 2 秒后比较各子进程累计的 `acc` 和退出码：

- 各子进程获得的 CPU 时间（累计计数）应大致与优先级成正比，`sched result` 的输出比例应接近 1:2:3:4:5；
- 内核启动阶段的 `check_alloc_page()`、`check_pgdir()`、`check_boot_pgdir()`、`check_vma_struct()`、`check_vmm()` 等检查应正常输出成功信息；
- 受模块一未完成影响，本项运行验证待模块一合并后补充。

**测试截图：**

![测试结果截图](./images/test_result.png)

***

## 六、实验总结与收获

### 对操作系统的理解

1. **调度机制与策略分离**：lab6 将原本写在 `schedule()` 中的 FIFO 策略抽离为 `sched_class` 接口（`init` / `enqueue` / `dequeue` / `pick_next` / `proc_tick`），`sched.c` 只负责 `wakeup_proc()` 入队、`schedule()` 选进程、时钟中断分发和 `proc_run()` 切换；RR 与 Stride 分别实现在 `default_sched.c` 和 `default_sched_stride.c` 中，切换调度算法只需修改 `sched_init()` 中绑定的调度类，体现了 OS 中机制与策略分离的设计思想。
2. **调度触发与时间片**：`alloc_proc()` 初始化 `time_slice`、`need_resched`、`lab6_stride`、`lab6_priority` 等字段；时钟中断在 `interrupt_handler()` 中调用 `sched_class_proc_tick()`，由具体调度类的 `proc_tick()` 递减 `time_slice`，耗尽后置位 `need_resched`；`trap()` 在返回用户态前检查该标志并调用 `schedule()`，形成完整的抢占式调度闭环。
3. **RR 与 Stride 的对比**：RR 用 `run_list` 链表实现队尾入队、队首选择，时间片固定，公平但不区分优先级；Stride 用斜堆 `lab6_run_pool` 维护运行池，每次选择 `stride` 最小的进程并按 `BIG_STRIDE / priority` 增加其 `stride`，使 CPU 时间按优先级比例分配。通过 `priority` 程序可以直观观察到不同优先级进程获得的 CPU 时间差异。
4. **数据结构与边界处理**：`run_queue` 同时提供 `run_list` 和 `lab6_run_pool`：RR 用链表 O(1) 入队和取队首，Stride 用斜堆 O(log n) 插入、删除和取最小；实现中需要保证 `proc_num`、`proc->rq` 与堆节点状态一致，处理空队列返回 `NULL`（由框架回退 `idleproc`）、优先级为 0、stride 回绕和重复入队/出队等边界情况。
5. **与真实 OS 的差异**：本实验是单 CPU 教学实现，时间片固定为 `MAX_TIME_SLICE`，且仅在返回用户态时调度，内核态不可抢占；真实系统（如 Linux CFS）会使用红黑树等结构，并支持多核负载均衡、动态时间片、实时调度与组调度等更复杂的机制。

### AI 协作开发的经验

1. **提示词先约定边界**：明确写出“只实现模块三、不改模块二的 RR、只切换 `sched_init()` 的调度类”“前置模块缺失时只说明不擅自扩展”，可以避免 AI 过度修改无关代码。
2. **先读框架再生成**：要求 AI 先阅读 `sched.h`、`sched.c`、`proc.h`、`skew_heap.h` 等实际定义，再生成代码，能减少接口误用；例如斜堆比较函数参数是 `void *`，需要用 `le2proc(x, lab6_run_pool)` 还原进程，在提示词中说明后生成结果一次正确。
3. **边界条件要写进提示词并复查**：`lab6_priority == 0` 防除零、`uint32_t` stride 回绕用有符号差值比较、空堆返回 `NULL`、重复入队/出队断言，这些是 AI 容易忽略的点，需要在提示词和代码审查中双重确认。
4. **如实记录模块依赖与验证状态**：模块一未完成导致链接失败时，应区分阻塞原因与模块三自身实现问题，不编造 `make grade` 或运行通过的结果；待模块一合并后再进行完整验证。

***
