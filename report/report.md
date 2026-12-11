# 操作系统实验报告

## 实验基本信息

| 项目       | 内容                                 |
| -------- | ---------------------------------- |
| **实验名称** | Lab6 : 进程调度                        |
| **小组成员** | 2413330-张子馨、2410691-刘思岑、2411191-王可 |
| **完成日期** | 2026-MM-DD                         |

### 小组分工

| 成员          | 负责的模块                            |
| ----------- | -------------------------------- |
| 2413330-张子馨 | 功能模块三：Stride Scheduling 调度算法      |
| 2410691-刘思岑 | 功能模块一：调度器框架准备、代码更新与理解            |
| 2411191-王可  | 功能模块二：Round Robin 调度算法             |

---

## 一、实验目的

本实验的主要目的是：

1. 理解操作系统的调度管理机制
2. 熟悉 ucore 的系统调度器框架，实现缺省的 Round-Robin 调度算法
3. 基于调度器框架实现一个 Stride Scheduling 调度算法来替换缺省的调度算法

---

## 二、实验环境

| 成员 | AI 编程工具 | 底层模型 | 备注 |
|------|------------|---------|------|
| 2413330-张子馨 | Cline（VS Code 插件） | DeepSeek-V4-Flash 和 DeepSeek-V4-pro | 勾选了计划和执行时使用不同的模型 |
| 2410691-刘思岑 | Codex（VS Code 插件） | ChatGPT-5.6 Sol | 无 |
| 2411191-王可 | Codex（终端 Agent） | GPT-6.1-Sol | 使用 WSL 环境运行 Codex 终端 Agent |

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

- 核心主题：**处理器调度**。在实验五已实现 FIFO 调度的基础上，本章把“何时调度、如何维护运行队列”的通用调度流程与“选哪个进程运行”的具体调度策略解耦，围绕**调度器框架**（`sched_class` 函数指针抽象）的建立与多种调度算法的接入展开，把 ucore 从把单一调度策略写死在 `schedule` 中，推进到可插拔、可切换的调度体系。
- 解决的问题：让 ucore 支持更丰富的调度算法，以满足各方面的调度需求。实验五将 FIFO 策略直接实现在 `kern/schedule/sched.c` 的 `schedule` 函数里，耦合度高、难以扩展；实验六将 `sched.c` 改造为**只实现调度器框架**，具体算法下沉到独立的 `default_sched.[ch]` 中，并在 `init.c` 里通过 `sched_init` 把调度器与特定调度类绑定。这是在 C 语言中对面向对象编程模式的一种模仿——操作系统只依赖 `sched_class` 暴露的统一接口，不关心具体实现，从而方便新调度算法的开发与切换。

### 2.2 功能的逐步实现

本实验按照“**框架准备 → 缺省算法打通整条链路 → 替换为优先级算法验证可切换性**”的顺序推进：先在进程控制块和时钟中断上把调度框架依赖的字段与触发点接好，再用 Round-Robin 端到端验证调度链路，最后用 Stride 验证框架与算法的解耦以及按优先级分配 CPU 的能力。

1. 首先完成**调度器框架准备、代码更新与理解**（更新 `alloc_proc` 初始化调度字段、更新 `interrupt_handler` 接入时钟滴答，配合理解 `sched_init` / `wakeup_proc` / `schedule` 的框架实现）→ 调度框架要正常运转，进程必须先具备 `time_slice`、`need_resched`、`run_link`、`lab6_stride` / `lab6_priority` 等字段的正确初值，时钟中断也必须能扣减运行进程的时间片并在耗尽时置位 `need_resched`；这是任何调度算法得以运行的前提，因此最先完成。
2. 接着实现**Round Robin 调度算法**（`default_sched.c` 中的 `RR_init` / `RR_enqueue` / `RR_dequeue` / `RR_pick_next` / `RR_proc_tick`，以及 `default_sched_class`）→ RR 是 `sched_init` 默认绑定的调度类，先实现它可以端到端验证 `enqueue → pick_next → proc_tick → 置位 need_resched → schedule` 的整条链路，确认调度器框架的接口调用顺序与运行队列维护均正确。
3. 然后完成**Stride Scheduling 调度算法**（`default_sched_stride.c` 中的 `stride_init` / `stride_enqueue` / `stride_dequeue` / `stride_pick_next` / `stride_proc_tick`，以及 `stride_sched_class`）→ 在已验证的框架上新增按优先级比例分配 CPU 的算法，用斜堆维护运行池并选取 `stride` 最小的进程运行、按优先级累加其 `stride`；只需把 `sched_init` 绑定的调度类换成 `stride_sched_class` 即可生效，由此验证框架与具体算法的解耦，以及调度算法切换的便利性。

---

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

[待填写]

##### 最终提示词

````markdown
[待填写]
````

##### 实现迭代过程

本任务的实现经历了 [N] 次迭代，过程如下：

---

###### 第一次迭代

**遇到的问题：**
- 问题1：[待填写]

**问题解决策略：**
- 针对问题1：[待填写]

**最终结果：**

经过 [N] 次迭代，该任务最终：
- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结（如有）：**
1. [待填写]

---

#### 任务二：更新时钟中断处理

**需要实现/修改的函数：**

```c
// kern/trap/trap.c
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**

[待填写]

##### 最终提示词

````markdown
[待填写]
````

##### 实现迭代过程

[按照任务一相同的格式]

---

#### 任务三：理解调度器框架的实现（理解题）

1. **调度类结构体分析**：[待填写]
2. **运行队列结构体分析**：[待填写]
3. **调度器框架函数分析**：[待填写]
4. **调度类初始化流程**：[待填写]
5. **进程调度流程**：[待填写，含流程图]
6. **调度算法切换机制**：[待填写]

---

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
- `RR_proc_tick()`：在时钟节拍到来时递减当前进程的时间片，耗尽时设置need_resched，通知系统进行后续调度。

本模块主要处理进程就绪入队、调度选择与出队、时间片耗尽后重新排队等场景，同时处理空队列、无效时间片及重复入队、重复出队等边界情况。

本模块通过default_sched_class与通用调度框架交互。进程管理模块通过wakeup_proc()将进程变为可运行状态，调度框架调用RR接口将其入队；时钟中断路径通过sched_class_proc_tick()分发时间片更新；schedule()负责调用入队、选择和出队接口，并通过proc_run()完成实际切换。空闲进程的特殊处理和中断保护由通用框架负责。

#### 最终提示词

````markdown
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

````

#### 实现迭代过程

本模块的实现经历了 [0] 次迭代。

**最终结果：**

经过 [0] 次迭代，该任务最终：
- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

---

### 功能模块三：Stride Scheduling 调度算法

**负责人：** 2413330-张子馨

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/schedule/default_sched_stride.c
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class stride_sched_class;
```

**功能说明：**

[待填写]

#### 最终提示词

````markdown
[待填写]
````

#### 实现迭代过程

本模块的实现经历了 [N] 次迭代，过程如下：

---

##### 第一次迭代

[按照模板中“实现迭代过程”的格式填写]

---

## 五、测试与验证

**测试截图：**

![测试结果截图](./images/test_result.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 本实验的重要知识点及其与 OS 原理的对应关系：
   - 调度机制与策略分离：`sched_class` 用函数指针封装 `init` / `enqueue` / `dequeue` / `pick_next` / `proc_tick`，`sched.c` 只依赖这套统一接口，具体算法下沉到 `default_sched.[ch]`。对应 OS 原理中的“调度机制（mechanism）与策略（policy）分离”，二者都把“何时调度、如何维护就绪队列”与“选谁运行”解耦；差异在于 ucore 是单 CPU 教学实现，没有原理中 SMP 的每 CPU 运行队列与负载均衡。
   - 时间片轮转（Round-Robin）：`proc_tick` 在每次时钟中断扣减运行进程的 `time_slice`，耗尽后置位 `need_resched`，由 `schedule` 重新选取下一个进程。对应原理中的“时间片轮转调度”；差异在于本实验时间片固定为 `MAX_TIME_SLICE`，没有原理中根据进程行为动态调整时间片的机制。
   - Stride 调度与按比例分配：每次选取 `stride` 最小的进程运行，并按其优先级累加 `stride`，使 CPU 时间按优先级比例分配，运行池用斜堆（`lab6_run_pool`）维护。对应原理中的“按比例共享处理器”思想（与彩票调度同类）；差异在于本实验用确定性的 stride 而非随机彩票，且 stride 的溢出处理、大优先级下的精度都是教学简化。
   - 就绪队列的数据结构：`run_queue` 同时提供链表 `run_list` 与斜堆 `lab6_run_pool`。对应原理中的“就绪队列组织”；差异在于真实系统（如 Linux CFS）会用红黑树等更复杂结构来兼顾插入、删除与取最小的效率。
   - 调度时机与 `need_resched` 标志：时钟中断在 `proc_tick` 中置位 `need_resched`，`trap` 返回用户态前检查该标志并调用 `schedule()`。对应原理中的“抢占式调度与调度时机选择”；差异在于本实验仅在返回用户态时调度，内核态是非抢占的。
2. OS 原理中重要但本实验未覆盖的内容：多核 SMP 调度与负载均衡、实时调度（如 EDF / RMS）与可调度性分析、优先级反转及其继承/封顶协议、Linux CFS 之类的完全公平调度、I/O 消耗型与 CPU 消耗型进程的动态优先级调整、组调度与带宽控制，以及调度延迟、吞吐量、公平性之间的量化权衡等。

### AI 协作开发的经验



---
