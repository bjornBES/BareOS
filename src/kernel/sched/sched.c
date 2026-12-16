/*
 * File: sched.c
 * File Created: 19 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 19 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "sched/sched.h"
#include "sched/sched_console.h"
#include "sched/sched_algorithm.h"

#include "thread/thread.h"

#include "asm/smp_arch.h"
#include "asm/cpu_arch.h"
#include "asm/irq_arch.h"
#include "asm/vectors_arch.h"
#include "asm/sched_arch.h"
#include "asm/context_arch.h"
#include "asm/frame_arch.h"
#include "asm/mmu_arch.h"

#include "timer/timer.h"

#include "ivt/ivt.h"
#include "irq/irq.h"
#include "smp/smp.h"

#include "sync/spinlock.h"

#include "debug/debug.h"

#include "memory.h"

#include <config.h>

#define MODULE            "sched"

#define SCHEDULER_TICK_NS 5000000ull // 5ms

#define current_thread    (cpu_get_current()->current)

sched_class_t algorithms_table[CONFIG_MAX_SCHED_ALGORITHMS];

const sched_class_t *sched_algorithms[1];
const sched_class_t *active_sched_class;

typedef struct
{
    spinlock_t lock;
    sched_class_t *sched_class;
    void *threads; // intrusive list_node_t, same pattern as your other lists
} global_runq_t;

typedef struct
{
    spinlock_t lock;
    list_t threads;
    int count; // cheap "is it worth checking" hint before taking the lock
} global_sleepq_t;

global_runq_t sched_runq;    // one instance, kernel-wide
global_sleepq_t sleep_queue; // one instance, kernel-wide

uint8_t sched_init_done;

uint32_t total_threads = 0;

// static uint32_t queue_size = 0;

static thread_t *blocked_queue[CONFIG_SCHED_MAX_THREADS] = {0};
static uint32_t blocked_queue_size = 0;

// static uint32_t queue_head = 0;

status_t sched_thread_reap(thread_t *t)
{
    if (t->cpu_affinity != NULL)
    {
        smp_arch_send_ipi(t->cpu_affinity->arch_id, IPI_RESCHEDULE_VECTOR);
    }

    if (current_thread == t)
    {
        t->state = THREAD_DEAD;
        return KERRNO_SUCCESS;
    }

    return thread_reap(t);
}

void scheduler_tick(void *_)
{
    if (sched_init_done == 0)
    {
        return;
    }
    // scheduler_wakeup_check();

    if (current_thread == NULL)
    {
        schedule(NULL);
        return;
    }

    uint32_t level_before = current_thread->priority;
    cpu_entry_t *entry = cpu_get_current();
    entry->sched_class->ops.tick(entry->runq_data, entry->current);

    if (entry->need_resched)
    {
        entry->need_resched = false;
        sched_preempt();
        return;
    }

    // rearm — next tick or next wakeup whichever sooner
    // uint64_t next = SCHEDULER_TICK_NS;
    // timer_set_oneshot(next, scheduler_tick);

    // sched_log_debug(MODULE, "scheduler_tick THISCPU @ %p, time = %u current_thread->state = %u", THISCPU(), current_thread->timeslice, current_thread->state);
    // sched_log_debug(MODULE, "total_threads = %u", total_threads);
    if (current_thread->state == THREAD_RUNNING)
    {
        if (current_thread->timeslice == 0 || current_thread->priority != level_before)
        {
            sched_preempt();
            return;
        }
    }
}

INTERNAL_INLINE cpu_entry_t *pick_steal_victim(cpu_entry_t *me)
{
    // ENTER_FUNC(MODULE, "%p", me);
    cpu_entry_t *busiest = NULL;
    int max_count = 0;

    for (size_t i = 0; i < cpu_get_count(); i++)
    {
        cpu_entry_t *entry = cpu_get_entry(i);
        if (entry == me)
        {
            continue;
        }
        if (entry == NULL)
        {
            continue;
        }

        int other_count = entry->sched_class->ops.thread_count(entry->runq_data);
        if (other_count > max_count)
        {
            max_count = other_count;
            busiest = entry;
        }
    }
    return (max_count > 1) ? busiest : NULL; // don't steal down to 0, leave victim something
}

INTERNAL_INLINE thread_t *sched_next()
{
    cpu_entry_t *entry_me = cpu_get_current();

    // 1. own local queue
    spinlock_acquire(&entry_me->local_runq_lock);
    thread_t *thread = entry_me->sched_class->ops.pick_next(entry_me->runq_data);
    if (thread != NULL)
    {
        total_threads--;
        // sched_log_debug(MODULE, "thread from cpu %u", entry_me->logical_id);
        // sched_print_thread_info(thread);
        spinlock_release(&entry_me->local_runq_lock);
        return thread;
    }
    spinlock_release(&entry_me->local_runq_lock);
    // sched_log_debug(MODULE, "next");

    // 2. global queue
    spinlock_acquire(&sched_runq.lock);
    thread = sched_runq.sched_class->ops.pick_next(sched_runq.threads);
    if (thread != NULL)
    {
        total_threads--;
        // sched_print_thread_info(thread);
        spinlock_release(&sched_runq.lock);
        return thread;
    }
    spinlock_release(&sched_runq.lock);
    // sched_log_debug(MODULE, "next");

    cpu_entry_t *other = pick_steal_victim(entry_me);
    if (other != NULL)
    {
        cpu_entry_t *first = (entry_me->logical_id < other->logical_id) ? entry_me : other;
        cpu_entry_t *second = (entry_me->logical_id < other->logical_id) ? other : entry_me;
        spinlock_acquire(&first->local_runq_lock);
        spinlock_acquire(&second->local_runq_lock);

        thread = other->sched_class->ops.steal_one(other->runq_data);

        spinlock_release(&second->local_runq_lock);
        spinlock_release(&first->local_runq_lock);

        if (thread != NULL)
        {
            total_threads--;
            return thread;
        }
    }

    // sched_log_debug(MODULE, "NULL");
    // sched_thread_info();
    return entry_me->idle; // caller goes idle (hlt)
}

INTERNAL NORETURN void schedule_switch(thread_t *next, intr_frame_t *frame)
{
    // sched_log_debug(MODULE, "current_thread = %p", current_thread);
    current_thread = next;
    current_thread->state = THREAD_RUNNING;
    current_thread->timeslice = current_thread->timeslice_reset;
    current_thread->in_queue = false;
    if (THIS_CPU_ENTRY() != NULL && current_thread != NULL)
    {
        THIS_CPU_ENTRY()->current_proc = current_thread->proc;
    }

    // sched_log_debug(MODULE, "here4");
    // spinlock_release(&schedule_lock);
    // vaddr_t stack_pointer = ctx_arch_get_sp(&current_thread->ctx);
    // page_table_t table;
    // mmu_arch_current_table(&table);
    // sched_log_debug(MODULE, "here5");

    cpu_arch_set_kernel_stack(cpu_arch_get_current(), (vaddr_t)current_thread->kstack);
    if (!current_thread->is_idle_thread)
    {
        sched_log_debug(MODULE, "switching to tid %u %p p %u\n", current_thread->tid, current_thread->kstack, current_thread->priority);
        // frame_arch_dump_frame(current_thread->ctx.regs);
        // frame_arch_dump_frame((intr_frame_t *)current_thread->ctx.sp);
    }

    context_arch_switch(current_thread->ctx.sp);

    sched_log_debug(MODULE, "something is wrong\n");
    KERNEL_PANIC(MODULE, "something is wrong\n");

    // loop
    for (;;);
}

spinlock_t schedule_lock = {0};

status_t schedule(intr_frame_t *regs)
{
    irq_arch_disable();
    // spinlock_acquire(&schedule_lock);
    if (sched_init_done == 0)
    {
        // spinlock_release(&schedule_lock);
        if (regs != NULL)
        {
            irq_eoi(regs->interrupt);
        }
        else
        {
            irq_eoi(0);
        }
        irq_arch_enable();
        return KERRNO_SUCCESS;
    }
    if (THISCPU()->disable)
    {
        irq_eoi(0);
        return KERRNO_SUCCESS;
    }
    if (total_threads == 0)
    {
        irq_eoi(0);
        irq_arch_enable();
        return KERRNO_SUCCESS;
    }
    if (current_thread != NULL && !current_thread->is_idle_thread)
    {
        // ENTER_FUNC("%p", regs);
    }
    cpu_entry_t *entry = THIS_CPU_ENTRY();

    if (entry->current)
    {
        // sched_log_debug(MODULE, "current_thread->state = %u", current_thread->state);
        current_thread->last_cpu = entry;
        if (current_thread->is_idle_thread)
        {
            current_thread->state = THREAD_READY;
        }
        else if (current_thread->state == THREAD_BLOCKED)
        {
            ;
        }
        else if (current_thread->state == THREAD_SLEEP)
        {
            ;
        }
        else if (current_thread->state == THREAD_REMAINS)
        {
        }
        else if (current_thread->state == THREAD_RUNNING)
        {
            current_thread->state = THREAD_READY;
            sched_add(current_thread);
        }
        else if (current_thread->state == THREAD_READY)
        {
            sched_add(current_thread);
        }
        else
        {
            sched_log_critical(MODULE, "don't know what to do with %u\n", current_thread->tid);
            // sched_print_thread_info(current_thread);
        }
    }
    // sched_log_debug(MODULE, "finding next now");
    // if (cpu->current == NULL)
    // {
    //     irq_eoi(0);
    // irq_arch_enable();
    //     return RETURN_FAILED;
    // }
try_again:
    thread_t *next = sched_next();
    if (!next->is_idle_thread)
    {
        // sched_log_debug(MODULE, "next = %p tid = %u", next, next->tid);
        // irq_arch_disable();
    }
    // sched_print_thread_info(next);
    if (next == NULL)
    {
        KERNEL_PANIC(MODULE, "sched next gave a NULL thread\n");
    }
    if (next->state == THREAD_REMAINS)
    {
        if (next != current_thread)
        {
            FUNC_NOT_IMPLEMENTED();
            // sched_thread_reap(next);
        }
        sched_add(next);
        goto try_again;
    }
    if (!next->in_queue && next->state != THREAD_READY)
    {
        goto try_again;
    }
    if (next->state != THREAD_READY)
    {
        sched_log_debug(MODULE, "thread not ready\n");
        // goto try_again;
    }

    /*     if (next->proc && next->proc->state == PROC_STATE_SUSPENDED)
        {
            fprintf(VFS_FD_DEBUG, "========== proc is suspended ==========");
            irq_arch_disable();
            current_thread->timeslice = current_thread->timeslice_reset; // reload
            irq_eoi(0);
            // spinlock_release(&schedule_lock);
            return RETURN_GOOD;
        } */
    if (current_thread && current_thread->state == THREAD_REMAINS)
    {
        // sched_log_debug(MODULE, "thread (%u) is gonna die soon", current_thread->tid);
        sched_add(current_thread);
    }

    if (regs != NULL && current_thread != NULL)
    {
        current_thread->ctx.regs = regs;
        if (!current_thread->is_idle_thread)
        {
        }
    }

    if (current_thread != NULL)
    {
        // sched_log_debug(MODULE, "current_thread = %p", current_thread);
        // sched_log_debug(MODULE, "current_thread->proc = %p", current_thread->proc);
        // sched_log_debug(MODULE, "next->proc = %p", next->proc);
        if (next->proc != current_thread->proc)
        {
            if (next->tid == 0 || next->proc == NULL)
            {
                // fprintf(VFS_FD_STDOUT, "switch to kernel");
                mmu_arch_load_table(&kernel_page);
            }
            else
            {
                // sched_log_debug(MODULE, "next->proc->pid = %u", next->proc->pid);
                // sched_log_debug(MODULE, "next->proc->vma = %p", next->proc->vma);
                // fprintf(VFS_FD_STDOUT, "switch to process %u", next->proc->pid);
                mmu_arch_copy_from_kernel(next->proc->vma->page_directory);
                mmu_arch_load_table(next->proc->vma->page_directory);
            }
            // sched_log_debug(MODULE, "here3");
        }
        current_thread->last_cpu = entry;
    }

    // spinlock_release(&schedule_lock);
    schedule_switch(next, regs);
    return KERRNO_SUCCESS;
}

INTERNAL ALWAYS_INLINE void sched_algorithm_enqueue(sched_class_t *class, void *runq_data, thread_t *t)
{
    if (t->in_queue)
    {
        total_threads--;
        sched_log_warning(MODULE, "thread %u is already in queue\n", t->tid);
        return;
    }
    class->ops.enqueue(runq_data, t);
}

status_t sched_add(thread_t *t)
{
    // ENTER_FUNC("%p", t);
    // sched_log_debug(MODULE, "adding thread %u/%p", t->tid, t);
    // sched_log_debug(MODULE, "total_threads = %u", total_threads);
    // sched_log_debug(MODULE, "in_queue = %u", t->in_queue);
    if (t->is_idle_thread)
    {
        // sched_log_debug(MODULE, "ignore %u", t->tid);
        return 1;
    }

    // if (current_thread == t && t->state != THREAD_READY)
    // {
    //     trace_crit(MODULE, "same thread current_thread == t running");
    //     return KERRNO_SUCCESSES;
    // }

    cpu_entry_t *entry_target = THIS_CPU_ENTRY();

    if (t->cpu_affinity)
    {
        entry_target = t->cpu_affinity;
    }
    else if (t->last_cpu)
    {
        entry_target = t->last_cpu;
    }

    // if (current_thread == t && total_threads == 0)
    // {
    //     if (t->timeslice > 0)
    //     {
    //         t->state = THREAD_RUNNING;
    //         trace_crit(MODULE, "same thread running");
    //         return KERRNO_SUCCESSES;
    //     }
    // }

    if (entry_target)
    {
        // sched_log_debug(MODULE, "in cpu %u", entry_target->arch_id);
        spinlock_acquire(&entry_target->local_runq_lock);
        sched_algorithm_enqueue(entry_target->sched_class, entry_target->runq_data, t);
        // list_push_tail(&entry_target->local_runq, &t->node);
        // entry_target->local_count++;
        total_threads++;
        spinlock_release(&entry_target->local_runq_lock);

        if (entry_target != THIS_CPU_ENTRY())
        {
            if (entry_target->current->tid != t->tid)
            {
                smp_arch_send_ipi(entry_target->arch_id, IPI_RESCHEDULE_VECTOR);
            }
        }
    }
    else
    {
        // sched_log_debug(MODULE, "in global");
        spinlock_acquire(&sched_runq.lock);
        sched_algorithm_enqueue(sched_runq.sched_class, sched_runq.threads, t);
        total_threads++;
        // list_push_tail(&sched_runq.threads, &t->node);
        // sched_runq.count++;
        spinlock_release(&sched_runq.lock);
    }
    // sched_log_debug(MODULE, "total_threads = %u", total_threads);
    return KERRNO_SUCCESS;
}

status_t sched_has_work(cpu_entry_t *entry)
{
    spinlock_acquire(&sched_runq.lock);
    if (sched_runq.sched_class->ops.thread_count(sched_runq.threads) > 0)
    {
        // sched_thread_info();
        spinlock_release(&sched_runq.lock);
        return KERRNO_SUCCESS;
    }
    spinlock_release(&sched_runq.lock);
    spinlock_acquire(&entry->local_runq_lock);
    if (entry->sched_class->ops.thread_count(entry->runq_data) > 0)
    {
        // sched_thread_info();
        spinlock_release(&entry->local_runq_lock);
        return KERRNO_SUCCESS;
    }
    spinlock_release(&entry->local_runq_lock);
    return 1;
}

status_t sched_yield()
{
    // sched_thread_info();
    cpu_entry_t *entry = THIS_CPU_ENTRY();
    if (entry == NULL)
    {
        return KERRNO_SUCCESS;
    }
    if (entry->sched_class == NULL || entry->runq_data == NULL)
    {
        return KERRNO_SUCCESS;
    }
    entry->sched_class->ops.yield(entry->runq_data, entry->current);
    if (total_threads == 0)
    {
        entry->current->timeslice = entry->current->timeslice_reset;
        return KERRNO_SUCCESS;
    }
    // ENTER_FUNC(MODULE, "", "");
    sched_preempt();
    return KERRNO_SUCCESS;
}

status_t sched_preempt()
{
    scheduler_arch_yield();
    return KERRNO_SUCCESS;
}

NORETURN void sched_thread_exit(uintptr_t ret)
{
    sched_log_debug(MODULE, "marking t%u as dead\n", current_thread->tid);
    current_thread->return_value = ret;
    current_thread->state = THREAD_REMAINS;
    schedule(NULL); // never returns

    KERNEL_PANIC(MODULE, "thread didn't get scheduled again\n");
    while (true)
    {
        ;
    }
}

status_t sched_init(thread_t *main_thread)
{
    sched_init_done = 0;
    int active_sched_index = 0;
    if (sched_algorithm_get_algorithm(algorithms_table, &active_sched_index) != KERRNO_SUCCESS)
    {
        KERRNO_NO_RETURN(KERRNO_NOT_ALLOWED, "Can't get an algorithm for the scheduler\n");
        KERNEL_PANIC(MODULE, "Can't get an algorithm\n");
    }
    active_sched_class = &algorithms_table[active_sched_index];
    sched_runq.sched_class = (sched_class_t *)active_sched_class;
    sched_runq.threads = sched_runq.sched_class->ops.init(sched_runq.threads);
    sleep_queue.count = 0;
    list_initialize(&sleep_queue.threads);

    memcpy(main_thread->name, "MAIN\0", 4);
    sched_log_info(MODULE, "setting T%u (%s) as the main thread\n", main_thread->tid, main_thread->name);

    thread_set_priority(main_thread, PRIORITY_LOW);

    cpu_t *cpu = cpu_arch_get_current();
    main_thread->state = THREAD_READY;
    main_thread->cpu_affinity = cpu->entry;
    main_thread->is_main_thread = true;

    ivt_set_handler(SCHED_SCHEDULE, schedule);
    // sched_log_debug(MODULE, "here 0");
    periodic_function_args_t *args = kmalloc(sizeof(periodic_function_args_t));
    for (size_t i = cpu_get_count(); i != -1; i--)
    {
        cpu_entry_t *entry = cpu_get_entry(i);
        if (entry == NULL)
        {
            continue;
        }
        cpu_t *other_cpu = entry->cpu;
        entry->disable = 1;
        sched_log_debug(MODULE, "here 1 cpu = %p\n", other_cpu);
        sched_log_debug(MODULE, "here 2 args = %p\n", args);
        args->cb = scheduler_tick;
        args->source = other_cpu->cpu_timer_dev;
        args->ns = SCHEDULER_TICK_NS;
        sched_log_debug(MODULE, "set periodic on cpu %u\n", entry->logical_id);
        if (other_cpu == cpu)
        {
            // sched_log_info(MODULE, "cpu->cpu_timer_dev = %p", cpu->cpu_timer_dev);
            // sched_log_info(MODULE, "cpu->cpu_timer_dev->arm_oneshot = %p", cpu->cpu_timer_dev->arm_oneshot);
            cpu->cpu_timer_dev->arm_periodic(cpu->cpu_timer_dev, SCHEDULER_TICK_NS, scheduler_tick);
        }
        else
        {
            smp_arch_call_function(i, timer_set_device_periodic_wrapper, (uintptr_t)args);
            while (entry->func_pending != NULL)
            {
            }
        }

        extern uintptr_t THREAD_CALL_FUNC(smp_arch_idle_thread)(uintptr_t _);
        thread_create_kernel(THREAD_CALL_FUNC(smp_arch_idle_thread), 0, 0, &entry->idle);
        thread_set_priority(entry->idle, PRIORITY_MIDDLE_SHORT);
        entry->idle->is_idle_thread = true;

        entry->sched_class = (sched_class_t *)active_sched_class;
        entry->runq_data = entry->sched_class->ops.init(entry->runq_data);
        sched_log_debug(MODULE, "done init for cpu%u\n", entry->logical_id);
    }

    kfree(args);
    sched_add(main_thread);
    main_thread->cpu_affinity->disable = 0;

    sched_init_done = 1;
    return KERRNO_SUCCESS;
}
