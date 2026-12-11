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
