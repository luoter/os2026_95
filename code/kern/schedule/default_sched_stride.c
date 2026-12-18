#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

//lab6 function3 2413330

#define BIG_STRIDE 0x7FFFFFFF

// proc_stride_comp_f - 比较两个进程的 stride，供斜堆维护最小堆性质
static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);
    // 使用有符号差值比较，保证 uint32_t 回绕后仍能得到正确的先后关系
    int32_t c = (int32_t)(p->lab6_stride - q->lab6_stride);
    if (c > 0)
    {
        return 1;
    }
    else if (c == 0)
    {
        return 0;
    }
    else
    {
        return -1;
    }
}

static void
stride_init(struct run_queue *rq)
{
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    // max_time_slice 由 sched_init() 统一设置，此处保留
}

static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc != idleproc);
    assert(proc->rq == NULL);
    // 优先级为 0 时按 1 处理，避免后续除零
    if (proc->lab6_priority == 0)
    {
        proc->lab6_priority = 1;
    }
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }
    proc->rq = rq;
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool, &proc->lab6_run_pool, proc_stride_comp_f);
    rq->proc_num++;
}

static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq->proc_num > 0);
    assert(proc->rq == rq);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool, &proc->lab6_run_pool, proc_stride_comp_f);
    rq->proc_num--;
    proc->rq = NULL;
}

static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    skew_heap_entry_t *le = rq->lab6_run_pool;
    if (le == NULL)
    {
        return NULL;
    }
    struct proc_struct *proc = le2proc(le, lab6_run_pool);
    // 优先级越大，stride 增长越慢，被选中的次数越多
    uint32_t priority = proc->lab6_priority;
    if (priority == 0)
    {
        priority = 1;
    }
    proc->lab6_stride += BIG_STRIDE / priority;
    return proc;
}

static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    if (proc->time_slice <= 0)
    {
        proc->need_resched = 1;
    }
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
