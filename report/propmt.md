## [2410691-刘思岑] 功能模块一：调度器框架准备、代码更新与理解

### 最终提示词

````markdown
[PROMPT]

请阅读我上传的《riscv64-ucore-lab6-guide.pdf》，在当前 Lab 6 工程中完成功能模块一。请直接检查项目、修改代码并运行验证，在关键改动处添加中文注释，最后说明改动和实际验证结果。

主要修改位置：
1. kern/process/proc.c 中标有 //lab6 function1-1 的 alloc_proc()。
2. kern/trap/trap.c 中标有 //lab6 function1-2 的 interrupt_handler()。

开始修改前，请阅读指导书中功能模块一的三项任务，并检查 kern/process/proc.h、kern/process/proc.c、kern/trap/trap.c、kern/driver/clock.c、kern/schedule/sched.h、kern/schedule/sched.c 和 kern/init/init.c。对照已有 Lab 4、Lab 5 项目，确认本工程缺失的前序代码和已有的初始化约定。

本次代码实现聚焦功能模块一。若缺少进入调度器所需的前序实现，按实际调用关系补回必要代码，并说明恢复内容和原因。保留现有 RR、Stride 调度类及其绑定。


[RELY]

可以依赖并复用项目已有的结构、接口和流程：

1. struct proc_struct、struct run_queue 和 struct sched_class 的现有定义。
2. kmalloc()、list_init() 和 skew_heap_init()，分别用于分配进程控制块和初始化两种调度节点。
3. clock_set_next_event()、ticks、IRQ_S_TIMER 和 current，用于处理监督态时钟节拍。
4. sched_class_proc_tick() 用于把节拍交给当前调度类，空闲进程由框架按既有规则处理。
5. wakeup_proc() 和 schedule() 负责入队、选取和出队。trap() 在返回用户态前检查 need_resched，实际进程切换由调度框架完成。
6. 已有 Lab 4、Lab 5 的进程管理、启动页表和中断处理代码。补回时以本工程的结构体、函数签名及调用顺序为准。


[GUARANTEE]

完成功能模块一要求的两个函数，保持现有签名：

static struct proc_struct *alloc_proc(void);
void interrupt_handler(struct trapframe *tf);

实现必须保证：
1. 保留前序实验已有的进程控制块初始化。分配失败时返回 NULL，新进程分配成功后处于未入队状态。
2. 正确初始化 rq、run_link、time_slice、lab6_run_pool、lab6_stride 和 lab6_priority 六个调度字段。
3. 每次监督态时钟中断重新设置下一次事件并更新 ticks。current 有效时把节拍交给 sched_class_proc_tick()。
4. 保留其他中断类型的原有分派。时间片扣减和重调度标志由调度框架及当前调度类处理，实际调度沿用现有返回路径。
5. 对模块一的关键修改和必要的前置恢复添加中文注释。执行构建和可用测试，按实际结果记录通过项和阻塞点。


[SPECIFICATION]

1. alloc_proc(void)

- 使用 kmalloc() 分配 struct proc_struct，失败时返回 NULL。
- 保留 Lab 5 的原有初始化，包括初始进程状态、PID、内核栈、上下文、页表和父子关系等字段。
- 将 proc->rq 置为 NULL，将 proc->time_slice 置为 0，表示尚未入队、尚未分配时间片。
- 使用 list_init(&proc->run_link) 初始化 RR 链表节点，使用 skew_heap_init(&proc->lab6_run_pool) 初始化 Stride 斜堆节点。
- 将 proc->lab6_stride 置为 0，将 proc->lab6_priority 置为 1。
- 进程控制块分配阶段不执行入队。后续由 wakeup_proc() 将可运行进程交给调度器，由调度类分配时间片。

2. interrupt_handler(struct trapframe *tf)

- 从 tf->cause 中取得中断原因，保留已有的软件中断、其他时钟中断、外部中断及默认分支。
- 在 IRQ_S_TIMER 分支先调用 clock_set_next_event()，再递增 ticks。
- current != NULL 时调用 sched_class_proc_tick(current)。使用统一接口，由框架处理空闲进程，由当前调度类处理普通进程。
- 保留每 100 个节拍的计数输出，移除旧实验在第 100 个节拍提前终止内核的评分钩子，使 priority 程序可以继续运行。
- 由 trap() 在返回用户态前检查 need_resched。中断分派函数不直接执行 schedule() 或 proc_run()。

3. 调度框架理解

- 说明 struct sched_class 中五个函数指针各自的作用、调用时机，以及统一接口如何让 RR 和 Stride 接入框架。
- 比较 Lab 5 遍历 proc_list 和 Lab 6 使用 struct run_queue 的方式，说明 RR 链表、Stride 斜堆以及共有的计数和时间片字段。
- 说明 sched_init()、wakeup_proc() 和 schedule() 的调用过程，并结合实际代码说明当前绑定的调度类。
- 梳理从 kern_init() 初始化调度器到进入 cpu_idle() 的顺序，解释 default_sched_class 与框架的绑定关系。
- 绘制调度流程图，标明时钟节拍、proc_tick()、need_resched、schedule() 和各调度接口的调用顺序，并体现空闲进程与用户态返回的调度入口。
- 说明新增或切换调度算法时需要实现和绑定的接口。把以上分析整理为可用于实验报告的文字和流程图。

4. 验证与最终交付

- 编译并链接 RISC-V 内核。在可用的 QEMU 环境中单独运行 priority，检查时钟提示是否持续出现、五个子进程是否正常退出、父进程是否完成等待，以及内核是否输出 init check memory pass.。
- 尝试执行项目已有的 make grade。若评分停在启动、环境或其他模块的断言处，记录实际位置和原因，分别说明完整评分和单独运行的结果。
- 最终提供修改文件、关键函数、注释说明及实际验证结果。报告分析应与当前仓库的代码和调度类绑定一致。

````

## [2411191-王可] 功能模块二：Round Robin 调度算法

### 最终提示词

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

## [2413330-张子馨] 功能模块三：Stride Scheduling 调度算法

### 最终提示词

````markdown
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

````
