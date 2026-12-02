# 操作系统实验报告

## 实验基本信息

| 项目       | 内容                                 |
| -------- | ---------------------------------- |
| **实验名称** | Lab5 : \[用户程序]                  |
| **小组成员** | 2413330-张子馨、2410691-刘思岑、2411191-王可 |
| **完成日期** | 2026-11-30                         |

### 小组分工

| 成员          | 负责的模块                |
| ----------- | -------------------- |
| 2413330-张子馨 | 功能模块一 |
| 2410691-刘思岑 | 功能模块三和四 |
| 2411191-王可  | 功能模块二 |

---

## 一、实验目的



本实验的主要目的是：

1. 了解第一个用户进程创建过程
2. 了解系统调用框架的实现机制
3. 了解ucore如何实现系统调用sys_fork/sys_exec/sys_exit/sys_wait来进行进程管理

---

## 二、实验环境



| 成员 | AI 编程工具 | 底层模型 | 备注 |
|------|------------|---------|------|
| 2413330-张子馨| Cline（VS Code插件）|  DeepSeek-V4-Flash和DeepSeek-V4-pro| 勾选了计划和执行时使用不同的模型 |
| 2410691-刘思岑|Codex(VS Code插件)|ChatGPT-5.6 Sol| 无
| 2411191-王可| Codex（终端Agent）|GPT-6.1-Sol| 使用WSL环境运行Codex终端Agent|



---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

- 核心主题：在实验四内核线程的基础上，让程序第一次离开内核态、进入用户态运行，围绕“用户态如何获得内核服务”以及“用户进程如何被创建、复制与终止”展开，把 ucore 从只能运行内核线程推进到能够装载、调度和管理用户程序的阶段。

- 解决的问题：让用户程序真正运行在用户态，并在需要操作系统支持时通过系统调用进入内核获得服务。为此需要建立系统调用的入口与分发机制，创建并装载第一个用户进程，支持用户进程的复制，并实现退出、让出和终止等进程控制功能，从而形成“用户态发起请求—内核处理—返回用户态继续执行”的完整链路。

### 2.2 功能的逐步实现

本实验按照系统调用接入、首个用户进程启动、用户进程复制、进程退出控制四条主线推进，执行链可概括为 ecall 进入 exception_handler 到 syscall 分发到 sys_* 落地，再由 kernel_execve 与 load_icode 装载第一个用户程序，do_fork 派生新进程，最后由 do_exit、do_yield、do_kill 完成收尾。

1. 首先实现**用户态系统调用功能**（exception_handler、syscall 与各 sys_*）→ 系统调用是用户态进入内核的唯一入口，只有先打通 ecall 异常的分发与系统调用号到内核语义的映射，后续的用户进程才有获得内核服务的手段。
2. 接着完成**第一个用户进程的创建与加载**（proc_init、init_main、user_main、kernel_execve、do_execve、load_icode）→ 有了系统调用入口后，需要把执行流真正从内核线程送入用户态，通过解析 ELF、替换地址空间、创建用户栈和 trapframe，让 CPU 首次从用户程序入口开始执行。
3. 然后实现**用户进程复制**（do_fork、copy_mm、dup_mmap、copy_range）→ 第一个进程跑起来之后必须能够派生新进程，按 vma 和页粒度复制父进程的用户地址空间，使子进程在继承父进程的同时拥有独立的执行实体。
4. 最后补充**退出、让出与终止**（do_exit、do_yield、do_kill，配合 do_wait）→ 进程生命周期还缺少收尾环节，只有完成资源回收、重新调度和终止通知，并与父进程等待配合，才能形成完整闭环。

---

## 四、实验内容与实现

### 功能模块一：用户态系统调用功能

**负责人：** 2413330-张子馨

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/trap/trap.c
void exception_handler(struct trapframe *tf);

// kern/syscall/syscall.c
void syscall(void);
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);
```

**功能说明：**

本模块负责把用户态通过 `ecall` 发起的请求接入内核，并把处理结果写回用户可见的寄存器，是用户程序获得内核服务的第一道入口。

- 在系统中的作用：`exception_handler` 只额外关注 `CAUSE_USER_ECALL`，识别后调用 `syscall` 并把 `epc` 前移 4 字节，避免返回后重复执行同一条 `ecall`；`syscall` 按 `a0` 中的系统调用号查表分发，`a1~a5` 组成参数数组；各 `sys_*` 再把统一编号翻译成具体内核语义，最终调用 `do_exit`、`do_fork`、`do_wait`、`do_execve`、`do_yield`、`do_kill` 或直接读写内核资源。
- 主要场景：`sys_getpid`、`sys_putc` 直接返回或在控制台输出；`sys_fork` 以当前 `trapframe` 和用户栈指针复制子进程；`sys_wait` 与 `sys_exec` 需要先用 `user_mem_check` 检查用户指针；编号越界或对应表项为空时按 `-E_INVAL` 处理。
- 与其他模块的交互：向下依赖模块二至四提供的 `do_*` 进程管理函数；向上与 `user/libs/syscall.c` 的封装约定保持一致（`a0` 放编号，`a1~a5` 放参数，返回值写回 `a0`）；`current->tf` 是取参与写回结果的唯一来源。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

````markdown

请完成 Lab 5 功能模块一：用户态系统调用功能。只修改 `kern/trap/trap.c` 的 `exception_handler()`，以及 `kern/syscall/syscall.c` 中系统调用入口相关部分（`syscalls[]` 数组前的原型声明和标有 `lab5 function1` 的位置），保留原有注释，不要实现其他功能模块。

[RELY]
- `struct trapframe` 见 `kern/trap/trap.h`：`gpr.a0` 为系统调用号，`gpr.a1~a5` 为参数，`epc` 为陷入地址，`cause` 为异常原因。
- 用户态封装见 `user/libs/syscall.c`：先 `ld a0, num`，再 `ld a1~a5` 放参数，`ecall` 后从 `a0` 取返回值。
- 内核语义入口为 `do_exit`、`do_fork`、`do_wait`、`do_execve`、`do_yield`、`do_kill`，声明在 `kern/process/proc.h`。
- 用户指针检查用 `user_mem_check(mm, addr, len, write)`，声明在 `kern/mm/vmm.h`；字符输出用 `cputchar`。

[SPECIFICATION]
1. `exception_handler` 增加 `CAUSE_USER_ECALL` 分支：调用 `syscall()`，然后执行 `tf->epc += 4`。
2. `syscall` 从 `current->tf` 读取编号与参数；编号必须满足 `0 < num < NUM_SYSCALLS` 且 `syscalls[num] != NULL`，否则只向 `a0` 写入 `-E_INVAL`，不输出调试信息。
3. 合法调用时把返回值写回 `tf->gpr.a0`。
4. `sys_exit` 转调 `do_exit((int)arg[0])`；`sys_yield`、`sys_kill` 分别转调 `do_yield()`、`do_kill((int)arg[0])`。
5. `sys_fork` 传 `do_fork(0, tf->gpr.sp, current->tf)`；`sys_wait` 的 `code_store` 非空时必须按可写检查，通过后转调 `do_wait(pid, code_store)`；`sys_exec` 的 `name` 与 `binary` 必须按只读检查，通过后转调 `do_execve(name, len, binary, size)`，任一检查失败返回 `-E_INVAL`。
6. `sys_putc` 调用 `cputchar((int)arg[0])` 后返回 0，`sys_getpid` 返回 `current->pid`；`sys_pgdir` 在框架未提供 `print_pgdir` 实现时直接返回 0。

[CONSTRAINT]
- `syscalls[]` 数组位于函数定义之前，必须先在该数组前补 `static` 前向声明，并包含 `<vmm.h>`、`<error.h>`；该声明是唯一允许写在标记之外的新增代码。
- 只保留功能逻辑，不添加调试输出或验证代码。
- 不修改系统调用号和参数顺序；不信任任何用户指针；保留 `lab5 function1` 注释。

````

#### 实现迭代过程

本模块的实现经历了 2 次迭代，过程如下：

---

##### 第一次迭代

**遇到的问题：**
- 问题1：`syscalls[]` 数组在函数定义之前引用 `sys_exit` 等符号，编译报 `undeclared here (not in a function)`。
- 问题2：`sys_wait`/`sys_exec` 使用了 `user_mem_check` 与 `E_INVAL`，但未声明对应头文件，编译报隐式声明和未定义错误。

**问题解决策略：**
- 针对问题1：在提示词 `[CONSTRAINT]` 中要求先在 `syscalls[]` 前补 `static` 前向声明。
- 针对问题2：在提示词 `[RELY]` 中补充 `kern/mm/vmm.h`、`libs/error.h`、`kern/process/proc.h` 等接口声明位置，并要求包含对应头文件。

---

##### 第二次迭代

**遇到的问题：**
- 问题1：`sys_pgdir` 调用未实现的 `print_pgdir()`，链接报 `undefined reference to 'print_pgdir'`。
- 问题2：非法编号分支输出 `unknown syscall` 调试信息，不符合“只保留功能逻辑”的要求。

**问题解决策略：**
- 针对问题1：在提示词 `[SPECIFICATION]` 中明确“框架未提供 `print_pgdir` 实现时，`sys_pgdir` 直接返回 0”。
- 针对问题2：在提示词 `[SPECIFICATION]`、`[CONSTRAINT]` 中明确非法编号只写回 `-E_INVAL`，不添加调试输出或验证代码。

**最终结果：**

经过 2 次迭代，该模块最终：
- `trap.c` 与 `syscall.c` 编译通过，无错误无警告
- 模块一相关测试点符合预期：`epc += 4`、`getpid` 返回值写回、非法编号返回 `-E_INVAL`
- 功能符合预期，且不再依赖框架未实现的 `print_pgdir`

**关键改进点总结：**
1. `[RELY]` 补齐 trapframe、用户态封装、错误码和进程管理接口的声明位置。
2. `[SPECIFICATION]` 明确编号、参数、返回值的寄存器约定，以及 `sys_pgdir` 在缺少 `print_pgdir` 时的行为。
3. `[CONSTRAINT]` 明确前置声明、必要头文件和“只保留功能逻辑、不加调试输出”的边界。


---

### 功能模块二：创建加载第一个用户进程功能

**负责人：** 2411191-王可

#### 模块功能描述

**需要实现/修改的函数：**

```c
static int init_main(void *arg);
static struct proc_struct *alloc_proc(void);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
int do_wait(int pid, int *code_store);
static int user_main(void *arg);
static int kernel_execve(const char *name, unsigned char *binary, size_t size);
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size);
static int load_icode(unsigned char *binary, size_t size);
void proc_init(void);
static void copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf);
```

**功能说明：**

系统作用：建立从内核线程到第一个用户进程的启动流程，完成ELF装载、用户地址空间和执行上下文初始化，并通过异常返回进入用户态。
主要场景：处理启动程序选择、地址空间替换、代码与数据段装载、BSS清零、用户栈建立，以及父进程等待和回收退出的子进程；同时检查非法参数并清理装载失败时分配的资源。
模块交互：依赖进程创建与调度模块建立、运行线程；调用内存管理接口建立页表和用户映射；复用`forkrets → __trapret → sret`完成特权级切换；通过`do_wait`与退出模块的僵尸状态和父进程唤醒机制配合完成回收。


#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

````markdown

[PROMPT]

你正在VS Code终端agent环境中协助我完成RISC-V64 ucore Lab5。

实验指导书已经提供。当前工作区是实验代码，功能模块一已经实现。本次任务是按照指导书完成功能模块二：“创建加载第一个用户进程功能”。

请先阅读指导书中功能模块二、“用户进程管理”和“第一次进入用户态”的相关内容，再检查当前代码，然后直接进行修改，不要只给出示例代码或实现建议。

目标调用链为：
proc_init
→ kernel_thread(init_main)
→ init_main
→ kernel_thread(user_main)
→ user_main
→ kernel_execve
→ do_execve
→ load_icode
→ __trapret
→ sret
→ 用户程序入口。

父进程通过do_wait等待并回收退出的子进程。

修改以kern/process/proc.c 为主，保留功能模块一的已有实现、函数接口、实验标记和项目风格。不要重复定义已有函数，不要直接套用其他版本ucore的代码。

本次不实现功能模块三、四、COW或双重GDB分支任务，也不自动提交或推送仓库。

开始修改前，检查模块二的前置依赖：
1. 区分真正已有实现、仅有函数声明和留空占位的函数。
2. 对proc_init、copy_thread等缺失的Lab4基础功能，允许补齐本模块必需的最小实现，并在最终说明中单独列出。
3. 对do_fork、copy_mm等模块三函数，以及do_exit等模块四函数，如尚未实现，应明确记录为跨模块依赖，不要擅自完成，也不要用空函数、固定成功返回值或注释掉调用的方式绕过。
4. 即使完整运行被其他模块阻塞，也应先完成本次模块二中能够独立完成的实现和检查，再准确报告剩余阻塞。


[RELY]

所有接口、字段、宏和调用约定以当前工作区的实际代码为准。指导书用于确定实验目标；其中旧版本代码、说明性示例不能替代当前仓库的接口定义。

重点阅读：

1. 进程及调度
- kern/process/proc.c
- kern/process/proc.h
- kern/process/entry.S
- kern/process/switch.S
- kern/schedule/sched.c
- kern/sync/sync.h

可使用current、idleproc、initproc、proc_list、hash_list，
以及 setup_kstack、put_kstack、setup_pgdir、put_pgdir、
get_pid、hash_proc、unhash_proc、set_links、remove_links、
set_proc_name、find_proc、wakeup_proc、schedule等已有辅助接口。

2. 虚拟内存
- kern/mm/vmm.c、vmm.h
- kern/mm/pmm.c、pmm.h
- kern/mm/memlayout.h、mmu.h

可使用mm_create、mm_map、exit_mmap、mm_destroy、
mm_count_inc、mm_count_dec、pgdir_alloc_page、
page2kva、PADDR、user_mem_check等实际存在的接口。

注意区分：
- mm->pgdir所使用的内核虚拟地址；
- proc->pgdir所保存的页表物理地址；
- satp 所需的页表页号和模式位。

3. ELF与异常返回
- libs/elf.h
- libs/riscv.h
- kern/trap/trap.h
- kern/trap/trapentry.S

使用仓库定义的elfhdr、proghdr、trapframe、
ELF_PT_LOAD、ELF_PF_R/W/X、
SSTATUS_SPP、SSTATUS_SPIE、SSTATUS_SIE、
PTE_U、PTE_R/W/X/V等。

异常返回已有__trapret、forkrets等入口，应检查其真实行为后复用。
内核线程入口kernel_thread_entry使用哪些寄存器传递fn和arg，
必须以当前entry.S为准。

4. 用户程序及构建
- user/hello.c、user/exit.c、user/testbss.c
- user/libs/initcode.S、ulib.c、syscall.c
- Makefile
- tools/user.ld
- tools/test_lab5.c、inject.py、grade.sh

复用现有KERNEL_EXECVE、KERNEL_EXECVE2宏和用户程序二进制符号。
保留Makefile中TEST、TESTSTART、TESTSIZE的测试程序选择机制。

注意：wait()的用户库封装传入 pid=0。
不能根据现有注释中“pid=-1 表示任意子进程”的说法，
擅自改成Linux的waitpid约定。


[GUARANTEE]

按指导书实现或完善kern/process/proc.c中以下8个函数，保持签名：

1. static int init_main(void *arg)
2. static struct proc_struct *alloc_proc(void)
3. int kernel_thread(int (*fn)(void *), void *arg,
                     uint32_t clone_flags)
4. int do_wait(int pid, int *code_store)
5. static int user_main(void *arg)
6. static int kernel_execve(const char *name,
                            unsigned char *binary, size_t size)
7. int do_execve(const char *name, size_t len,
                 unsigned char *binary, size_t size)
8. static int load_icode(unsigned char *binary, size_t size)

必要时增加局部辅助函数和前置声明。

保留lab5 function2等实验注释。学号标注沿用项目中已经填写的学号；
如果无法确定，应保留待填写标记，不要编造。

完成后交付：
- 实际代码修改；
- 修改文件和函数清单；
- 启动、装载、进入用户态和等待回收的调用链说明；
- 实际执行的检查命令及结果；
- 尚未完成的跨模块依赖和环境限制。

不能把“代码已填写”“编译通过”“用户态运行通过”
和“整个 Lab5 通过”混为一谈。


[SPECIFICATION]

1. alloc_proc

- 分配失败返回NULL。
- 保留Lab4已有字段的正确初始化。
- 初始化Lab5新增的exit_code、wait_state、cptr、yptr、optr。
- 初始化需要初始化的链表节点，避免未初始化字段进入进程管理逻辑。
- 新进程应处于PROC_UNINIT，尚未分配有效PID、用户地址空间或内核栈。
- 页表字段沿用当前工程的启动页表表示方式。

2. kernel_thread

- 构造并清零临时trapframe。
- 按 kernel_thread_entry 的寄存器约定设置fn和arg。
- 设置内核线程入口地址和适合返回S模式的状态位。
- 正确设置SPP、SPIE和SIE，不能使新内核线程误入U模式。
- 通过do_fork 创建线程，保留传入clone_flags，并按工程约定添加CLONE_VM。
- 返回创建结果，不吞掉错误。

3. init_main

- 通过kernel_thread创建执行user_main的子线程，检查创建结果。
- 循环调用do_wait(0, NULL)，等待并回收所有子进程，包括后续交由initproc收养的子进程。
- 不应把一次被唤醒或一次等待返回当成全部子进程结束。
- 子进程全部回收后，按照项目测试要求输出结束信息并检查进程、链表及内存状态。
- 若进行空闲页数量检查，应选择一致的统计时点，并考虑当前工程实际存在的持久分配。
- initproc不应通过正常返回意外进入do_exit。

4. user_main

- 存在TEST等测试宏时，通过KERNEL_EXECVE2选择对应二进制。
- 普通构建可默认选择hello，便于首先验证基础装载和用户态输出。
- 不要把某个用户程序硬编码到所有构建路径。
- exec成功后不应继续执行原来的内核线程业务；失败路径应明确处理或报告错误。

5. kernel_execve

- 内核线程已经运行于S模式，不能照搬用户态ecall包装来发起首次exec。
- 调用do_execve完成程序映像准备后，必须真正接入异常返回路径。
- 成功路径应使sp指向有效的目标trapframe，再转入__trapret，或使用当前工程等价的forkrets入口，最终执行sret。
- 成功后不应作为普通C函数返回user_main。
- trapframe的准备位置及切换过程必须安全：不能覆盖当前仍在使用的C调用栈帧、返回地址或局部变量。
- 处理好current->tf、内核栈和失败返回路径的关系。
- 如使用内联汇编，应正确声明约束、寄存器和memory clobber，不能依赖优化器偶然生成正确代码。
- 优先复用现有返回入口，不额外修改模块一的异常分发逻辑。

6. do_execve

- 正确处理程序名及长度；设置进程名前先保存为有界且以零结尾的内核缓冲区，不能假设用户字符串已经终止。
- 区分内核启动路径中的可信内核指针与用户态传入的指针；用户指针须按当前工程接口进行检查。
- 在释放旧mm前，保证后续仍要读取的name和binary数据仍然有效。
- 特别注意：仅通过user_mem_check，并不能保证释放旧mm后binary仍可访问。
- 对来自旧用户地址空间的ELF数据，应在销毁旧映像前安全保存，或采用等价且明确说明的有效生命周期方案。
- 当前进程有旧mm时，先切换到安全的内核页表，再按引用计数释放旧地址空间。
- 仅在旧mm引用计数归零时销毁它，并正确更新current->mm 和 current->pgdir。
- 调用load_icode装载新映像，成功后更新进程名。
- 明确处理装载失败：
  旧映像仍有效时可以返回错误；
  旧映像已销毁时不得返回原用户程序继续执行，应按项目约定进入失败退出路径。
- 释放错误路径中的临时缓冲区，避免泄漏和重复释放。
- 如失败退出依赖未完成的模块四，应如实标注依赖，不能以无限循环或伪造成功替代。

7. load_icode

- 建立新mm和页表，保留必要的内核映射。
- 检查ELF魔数、头部和程序头表是否位于binary的size范围内。
- 使用仓库实际定义的ELF字段。
- 检查p_filesz <= p_memsz，以及文件偏移、段地址和长度计算是否越界或溢出。
- 只装载ELF_PT_LOAD段；正确处理空段、非页对齐边界和跨页复制。
- 根据ELF段属性建立VMA，并设置合法的RISC-V用户页权限；不能把所有段统一设成可写可执行。
- 正确分配页面、复制文件内容，并清零BSS，即p_memsz超出p_filesz的部分。
- 避免重复清零或重复映射导致同页已有段内容被破坏。
- 在[USTACKTOP-USTACKSIZE, USTACKTOP)建立用户栈VMA，按工程约定提供可用的栈页并保留栈保护语义。
- 栈指针使用工程定义的USTACKTOP，并满足ABI对齐要求。
- 正确关联mm、页表和当前进程，设置引用计数、satp，并执行必要的TLB和指令缓存同步。
- 清零并设置目标trapframe：
  epc = ELF 入口；
  gpr.sp = 用户栈顶；
  SPP清零，返回 U 模式；
  SPIE按约定置位；
  SIE在恢复过程中保持关闭。
- 失败时回收已经建立的用户映射、页表、VMA和mm，避免泄漏或留下部分提交的进程状态。

8. do_wait

- pid=0：等待任意一个直接子进程。
- pid>0：仅等待指定的直接子进程，不能回收无亲子关系的进程。
- 其他pid按当前工程约定返回错误；无匹配子进程时返回-E_BAD_PROC。
- code_store非NULL时，检查目标地址可写，不能直接信任用户指针。
- 找到僵尸子进程后，保存退出码，从PID哈希表和进程关系中摘除，再释放其内核栈和PCB。
- 只能回收一次，不能在kfree后继续访问该进程。
- 有匹配子进程但尚未退出时，将当前进程设置为PROC_SLEEPING、WT_CHILD，再调用schedule。
- 扫描子进程、设置等待状态和回收操作应正确配合临界区，避免丢失唤醒。
- 被唤醒后重新检查条件。
- 正确处理PF_EXITING等待中断情形，并与do_exit的父进程唤醒约定一致。

9. 异常返回衔接

- 检查已有SAVE_ALL、RESTORE_ALL是否满足：
  内核运行时sscratch=0；
  返回用户态前sscratch保存有效内核栈顶；
  用户态陷入时能够切换到内核栈。
- 首次用户态启动与后续用户态系统调用都应使用一致的 trapframe 布局。
- 已有实现正确时直接复用；确有问题时才做最小修复，并说明原因。

10. 验证

- 先确认实际构建目录、工具链、QEMU和构建目标。
- 执行可用的编译和静态检查。
- 依赖齐全时，优先使用hello验证：
  用户程序入口可达；
  确实运行于 U 模式；
  用户态系统调用输出可以返回并继续执行。
- 再使用 testbss 检查数据段与 BSS；相关依赖完成后使用exit验证等待和回收。
- 完整make grade包含模块三、四以及其他异常处理的测试。依赖未完成时，不能把完整评分通过作为本次已达成的结果。
- 不修改评分脚本、删除断言或伪造 PASS 输出来获得通过。
- 若因环境或跨模块缺失无法运行，列出具体命令、错误和阻塞函数，明确哪些行为只完成了代码检查、尚未运行验证。

最后用中文说明实现结果，重点解释：
为什么kernel_execve 不能只调用do_execve，
以及用户栈、内核栈、trapframe、sscratch和sret
如何共同完成第一次进入用户态。


````

#### 实现迭代过程

本模块的实现经历了 [0] 次迭代。

**最终结果：**

经过 [0] 次迭代，该模块最终：
- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期


---



### 功能模块三：复制用户进程功能

**负责人：** 2410691-刘思岑

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/mm/pmm.c
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);

// kern/mm/vmm.c
int dup_mmap(struct mm_struct *to, struct mm_struct *from);

// kern/process/proc.c
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
```

**功能说明：**

本模块负责实现用户进程的 `fork()`。内核为子进程建立独立的进程控制块和内核栈，准备地址空间与执行现场，再把子进程加入进程树并设为可运行状态。调用成功后，父进程获得子进程的 PID，子进程获得返回值 `0`。

- `copy_range()` 按页扫描父进程的指定区间，跳过未映射的地址。普通 `fork()` 为每个已映射页分配新物理页，复制整页内容，保留原页的读、写、执行和用户访问权限，再在子页表中按原虚拟地址建立映射。父子进程因此能读到相同的初始内容，随后各自的写入互不影响。
- `dup_mmap()` 遍历父进程的 VMA 链表，复制每个区间的起止地址和标志。先登记子进程的 VMA，再调用 `copy_range()`，使复制中途失败时仍能按 VMA 范围回收已有映射。
- `copy_mm()` 根据父进程的 `mm` 和 `CLONE_VM` 区分三条路径。内核线程沿用内核页表，共享路径复用父进程的地址空间并增加引用计数，普通 `fork()` 创建新页表并复制地址空间。复制完成后才把新地址空间交给子进程。
- `do_fork()` 检查进程数上限，分配 PCB 和内核栈，调用 `copy_mm()` 与已有的 `copy_thread()`。随后在关中断的临界区内分配 PID、登记 PID 哈希表，并用 `set_links()` 挂接父子关系。登记完成后唤醒子进程。创建失败时按资源申请的逆序回收。

本模块由模块一的 `sys_fork()` 调用。子进程退出时，模块四的 `do_exit()` 和模块二的 `do_wait()` 会使用本模块建立的父子关系来完成唤醒、等待和回收。

#### 最终提示词



````markdown
[ROLE]
你是一名 RISC-V 64 位 ucore 内核开发者，负责 Lab 5 的用户进程复制功能。

[任务]
在 kern/mm/pmm.c、kern/mm/vmm.c 和 kern/process/proc.c 的模块三标注处
实现 copy_range、dup_mmap、copy_mm 和 do_fork。沿用现有函数签名和接口，
用中文注释说明页复制、引用计数、进程登记和失败回收。

[已知条件]
- sys_fork 将当前进程的 trapframe 和用户栈指针交给 do_fork。
- copy_thread 已负责准备子进程的 trapframe 和首次调度上下文，并将 a0 置零。
- page_insert 管理映射及页引用计数，set_links 管理进程链表、父子关系和进程总数。

[要求]
1. 普通 fork 复制已映射页并保留原虚拟地址和权限。父进程获得子进程 PID，
   子进程获得 0。保留内核线程与 CLONE_VM 共享地址空间的路径。
2. 在关中断的临界区内完成 PID 分配、哈希登记和父子关系挂接，登记完成后
   再唤醒子进程。
3. 分配或映射失败时，回收已分配的物理页、页表、VMA、内核栈和 PCB。
   检查多个 VMA 共用下级页目录时的回收行为。
4. 与模块一核对 ecall 的返回地址推进次序，确保子进程从 ecall 的下一条指令
   恢复执行。保留已有模块的分工，单独说明联调需要的改动。

[输出]
说明核心实现、失败路径和联调要点。记录实际运行的编译和测试结果。
````

#### 实现迭代过程

##### 第一次迭代

**遇到的问题：**

- **问题 1 · 子进程会继承错误的系统调用返回地址。** 实现前检查 `trap.c` 时发现，框架先调用 `syscall()`，再把 `epc` 前移 4 字节。由于 `do_fork()` 在分发期间复制 trapframe，子进程会继承仍指向原 `ecall` 的地址，恢复后可能再发起一次 `fork()`。
- **问题 2 · 多个 VMA 共用一个下级页目录时，回收可能提前释放目录。** 原 `exit_range()` 只检查当前区间涉及的部分表项。即使当前区间已经清空，同一目录下仍可能存在其他 VMA 的页表。提前释放目录会导致这些页表失去引用，影响部分复制失败后的回滚。

**问题解决策略：**

- **针对问题 1**，在提示词的 `[要求]` 中明确先将 `epc` 移到 `ecall` 的下一条指令，再分发系统调用。验收时同时检查父进程返回 PID、子进程返回 `0`，以及父子 trapframe 的恢复地址。
- **针对问题 2**，在提示词的回收要求中补充两个条件。先登记目标 VMA，再复制页面，使失败时能找回已建立的映射。释放共用下级页目录前，必须扫描整个目录并确认其中没有有效项。

**最终结果：**

- ✅ 本模块修改的源文件通过 RISC-V 交叉编译。
- ✅ QEMU 隔离测试验证了父子返回值与恢复地址、页面内容和权限、父子内存隔离、`CLONE_VM` 引用计数，以及七种分配失败场景下的资源回收。
- ⏳ 正式评分用例待整组联调后运行。

**关键改进点总结：**

1. 在 `[已知条件]` 中明确了 trapframe 的调用方与复制时点，使返回地址能通过测试直接核对。
2. 在 `[要求]` 中补充了部分失败的验证方法，通过限制每次可用的分配次数，检查失败后空闲页数和进程登记是否恢复。

---

### 功能模块四：其余系统调用功能

**负责人：** 2410691-刘思岑

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/process/proc.c
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
```

**功能说明：**

本模块实现用户进程的退出、主动让出 CPU 和终止请求。模块一的 `sys_exit()`、`sys_yield()` 和 `sys_kill()` 将请求交给本模块，调度器和模块二的 `do_wait()` 接续处理进程切换及最终回收。

- `do_exit()` 保护 `idleproc` 和 `initproc`。有用户地址空间的进程先切回内核页表，再减少地址空间引用计数，最后一个引用释放时才回收映射和页表。随后记录退出码，将进程置为 `PROC_ZOMBIE`，唤醒正在等待的父进程，并把现有子进程重新挂到 `initproc` 名下。进程随后交出 CPU，内核栈和 PCB 留给父进程在 `do_wait()` 中回收。
- `do_yield()` 设置当前进程的 `need_resched`。异常返回路径据此调用调度器，进程仍保持可运行状态，下次获得 CPU 时可以继续执行。
- `do_kill()` 按 PID 查找目标，在关中断的临界区内设置 `PF_EXITING`，并唤醒处于可中断等待的目标。目标在陷阱返回前检查退出标志，进入 `do_exit(-E_KILLED)`。无效 PID 或受保护的进程返回 `-E_INVAL`，已被请求终止或已经退出的目标返回 `-E_KILLED`。

**配套修改：** `kern/trap/trap.c` 的时钟中断处理会给从 U 态陷入的进程设置 `need_resched`。这为一直忙等的用户进程提供调度点，使其他进程有机会运行并调用 `kill()`。

#### 最终提示词


````markdown
[ROLE]
你是一名 RISC-V 64 位 ucore 内核开发者，负责 Lab 5 功能模块四。

[任务]
在 kern/process/proc.c 中实现 do_exit、do_yield 和 do_kill，复用现有的
调度器、地址空间回收接口和进程关系字段。在每段改动上方添加 //cslab4。

[要求]
1. do_exit 保护 idleproc 和 initproc。先切换到内核页表，再减少地址空间
   引用计数。仅在最后一个引用释放时回收用户页和页表。
2. 在同一临界区内发布退出码、僵尸状态和父子关系的变化。唤醒等子进程
   的父进程，把现有子进程交给 initproc；内核栈和 PCB 由 do_wait 回收。
3. do_yield 设置 need_resched。do_kill 按 PID 设置 PF_EXITING，只唤醒
   正在可中断等待的目标，处理无效 PID、受保护进程和重复终止请求。
4. 核对 trap 返回路径及用户态忙等场景。时钟中断为用户进程提供调度点，
   让其他进程能够获得 CPU 并发送终止请求。
5. 记录实际运行的验证及结果，说明完整联调还依赖哪些模块接口。
````

#### 实现迭代过程

##### 第一次迭代

**遇到的问题：**

- **问题 1 · 只实现 `yield()` 时，持续忙等的子进程可能占住 CPU。** 对照框架的 `spin` 用例和原定时器分支发现，父进程主动让出后，子进程执行 `while (1)`，不会主动让出。原时钟中断只更新计时，没有设置 `need_resched`，因此父进程可能无法再次得到 CPU 去调用 `kill()`。该问题是在实现前审查调度路径时发现的。
- **问题 2 · 首次整项目构建在链接阶段受阻。** RISC-V 编译器已生成模块四的目标文件，链接器仍报出 `undefined reference to init_main`、`do_execve` 和 `do_wait`。这三个接口属于待合并的模块二，整项目当时无法生成可供正式评分的内核。

**问题解决策略：**

- **针对问题 1**，在提示词的 `[要求]` 中加入 U 态时钟调度条件。从 U 态进入时钟中断时设置当前进程的 `need_resched`，沿用现有异常返回路径调度。用真正运行在 U 态的忙等进程验证其被抢占后，其他进程能够发出终止请求。
- **针对问题 2**，在提示词中把验证分为源文件交叉编译、QEMU 隔离测试和整项目评分。隔离测试在临时副本里提供测试入口和必要的启动适配，检查模块四行为。正式的 `do_wait()` 回收流程留待模块二合并后联调。

**最终结果：**

- ✅ `proc.c` 和 `trap.c` 通过 RISC-V 交叉编译。
- ✅ QEMU 隔离测试验证了退出码和父进程唤醒、主动让出、共享地址空间的引用计数、私有地址空间的回收、孤儿进程接管，以及可中断和不可中断等待的处理。实际运行在 U 态的忙等进程也成功被时钟抢占并终止。
- ⏳ `exit`、`yield`、`spin` 等正式评分用例待整组联调后运行。

**关键改进点总结：**

1. 把退出的两个阶段明确写入 `[要求]`。当前进程处理地址空间、退出码和进程关系，父进程负责最终回收内核栈和 PCB。
2. 在测试中加入无效 PID、受保护进程和重复终止请求，同时验证 `kill()` 只主动唤醒可中断等待的目标。

---
### 分支任务：gdb 调试系统调用以及返回

#### 操作步骤

##### 1. 三终端搭建

- 终端1：`cd code && make debug`
- 终端2：
  ```
  pgrep -f qemu-system-riscv64
  sudo gdb -p <PID>
  (gdb) handle SIGPIPE nostop noprint
  (gdb) symbol-file /home/os/qemu-4.1.1/riscv64-softmmu/qemu-system-riscv64
  (gdb) b riscv_cpu_do_interrupt
  (gdb) b helper_sret
  (gdb) c
  ```
- 终端3：
  ```
  make gdb
  (gdb) add-symbol-file obj/__user_exit.out
  (gdb) b kern_init
  (gdb) c
  ```

##### 2. 让RISC-V gdb停在ecall指令上

kern_init停住后，在用户态syscall函数的内联汇编里断ecall指令地址，然后让程序跑。

- 终端3：
  ```
  (gdb) b *0x800104
  (gdb) c
  (gdb) i r $pc
  ```

##### 3. 观察QEMU处理ecall

RISC-V gdb停在ecall上后，执行指令，同时原生gdb命中riscv_cpu_do_interrupt。此时ecall已发生，QEMU正在异常入口写CSR寄存器模拟硬件trap。

- 终端3（执行ecall）：`(gdb) si`
- 终端2（命中断点后观察）：
  ```
  (gdb) p/x cause
  (gdb) p/x env->priv
  (gdb) p/x env->pc
  (gdb) p/x env->sepc
  (gdb) p/x env->priv
  (gdb) p/x env->pc
  ```

##### 4. 观察QEMU处理sret

删掉ecall断点让内核跑完syscall，在trap收尾的sret指令前停住，执行sret后原生gdb命中helper_sret。

- 终端2：`(gdb) delete breakpoints`
- 终端3：
  ```
  (gdb) b kern/trap/trapentry.S:135
  (gdb) c
  (gdb) si
  ```
- 终端2（自动命中helper_sret后观察）：
  ```
  (gdb) p/x retpc
  (gdb) p/x env->priv
  ```

#### 遇到的问题

1. **exit.c:9 断点长时间不命中**：发现内核默认跑 `KERNEL_EXECVE(hello)` 不是 exit。改 `proc.c` 里 `user_main` 把 hello 换成 exit，重编译解决。

2. **原生 gdb 报 "Function riscv_cpu_do_interrupt not defined"**：QEMU 是 PIE 二进制，ASLR 后符号地址重定位，gdb attach 时没正确加载。手动 `symbol-file /path/to


---

## 五、测试与验证

**测试截图：**

![测试结果截图](./images/make_grade.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 本实验的重要知识点及其与 OS 原理的对应关系：
   - 系统调用与特权级切换：ucore 通过 `ecall` 触发异常，经 `exception_handler` 交给 `syscall` 按系统调用号分发，再由 `sys_*` 落到内核语义。对应 OS 原理中的“用户态/内核态转换与陷阱机制”，二者都依靠硬件的中断/异常入口完成受控切换；差异在于本实验只处理 `CAUSE_USER_ECALL` 这一类异常，逻辑是教学简化版。
   - 用户进程创建与 ELF 装载：`kernel_execve`、`do_execve`、`load_icode` 负责回收旧地址空间、解析 ELF、建立新映射、创建用户栈并设置 trapframe。对应原理中的“程序装入与地址空间建立”；本实验在装载时一次性完成映射，没有实现按需分页。
   - 进程复制：`do_fork`、`copy_mm`、`dup_mmap`、`copy_range` 按 vma 和页粒度复制父进程的用户地址空间。对应原理中的 `fork` 与地址空间隔离；本实验采用直接复制，而非写时复制（COW）。
   - 进程退出、让出与终止：`do_exit` 释放资源并转入僵尸态、`do_yield` 触发重新调度、`do_kill` 终止目标进程，与 `do_wait` 配合完成回收。对应原理中的进程生命周期与父子进程回收机制。
2. OS 原理中重要但本实验未覆盖的内容：文件系统与持久化存储、设备驱动与完整的 I/O 管理、缺页异常驱动的按需分页与页面置换、多核调度与并发同步、死锁处理、网络协议栈，以及用户权限与安全隔离等。

### AI 协作开发的经验

在本次实验中，我们体会到提示词要明确函数接口、修改范围和预期行为，AI 才能生成可用的代码；系统调用链路跨越用户库、异常入口和内核处理多个层次，AI 可以帮助梳理调用关系和补全样板代码，但 trapframe 布局、地址空间切换和资源回收等关键点仍需我们对照手册自行核对。遇到编译错误或 QEMU 运行异常时，把完整报错和上下文反馈给 AI 再迭代，比一次性给出大段需求更有效。

---
