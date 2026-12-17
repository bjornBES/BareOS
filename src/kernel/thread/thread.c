/*
 * File: thread.c
 * File Created: 19 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 19 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "thread/thread.h"
#include "thread/threadt.h"

#include "asm/thread_arch.h"
#include "asm/cpu_arch.h"

#include "mm/allocator/kstack_allocator.h"

#include "kerrno.h"
#include "memory.h"
#include "panic.h"

#define MODULE "thread"

INTERNAL tid_t next_tid = 0;

thread_t *thread_get_current()
{
    return THIS_CPU_ENTRY()->current;
}

INTERNAL ALWAYS_INLINE tid_t get_tid()
{
    return next_tid++;
}

INTERNAL_INLINE thread_t *thread_allocate()
{
    thread_t *t = kzmalloc(sizeof(thread_t));
    if (t == NULL)
    {
        KERNEL_PANIC(MODULE, "OOM");
    }
    memset(t, 0, sizeof(thread_t));
    return t;
}

void thread_set_priority(thread_t *t, int priority)
{
    t->priority = priority;
    t->timeslice_reset = priority_to_timeslice(priority);
    t->timeslice = t->timeslice_reset;
}

status_t thread_create_kernel(thread_func_t entry, uintptr_t arg, uint32_t flags, thread_t **out)
{
    ENTER_FUNC("%p, %p, 0x%x", entry, arg, flags);
    thread_t *t = thread_allocate();
    vaddr_t kstack;
    status_t ret = kstack_alloc(&t->kernel_stack, &kstack);
    if (ret)
    {
        kfree(t);
        LOG_RETURN(ret);
    }

    t->kstack = thread_arch_ctx_init(t, entry, kstack, arg);

    t->tid = get_tid();
    t->state = THREAD_READY;
    thread_set_priority(t, PRIORITY_NORMAL_SHORT);
    *out = t;
    return KERRNO_SUCCESS;
}

status_t thread_create_user(process_t *proc, vaddr_t ustack, uint32_t flags, thread_t **out)
{
    ENTER_FUNC("%p, %p, 0x%x", proc, ustack, flags);
    thread_t *t = thread_allocate();

    vaddr_t kstack;
    status_t ret = kstack_alloc(&t->kernel_stack, &kstack);
    if (ret)
    {
        kfree(t);
        LOG_RETURN(ret);
    }

    // fake iretq frame — CPU pops these on iretq
    t->kstack = thread_arch_user_ctx_init(t, proc->loader_data.entry, kstack, ustack, 0);
    t->tid = get_tid();
    thread_set_priority(t, PRIORITY_NORMAL);
    t->is_user_thread = true;
    t->state = THREAD_READY;
    t->proc = proc;

    *out = t;
    return KERRNO_SUCCESS;
}

status_t thread_create_and_copy(thread_t *src, process_t *proc, thread_t **out_t)
{
    thread_t *t = thread_allocate();
    *out_t = t;
    memcpy(t, src, sizeof(thread_t));

    vaddr_t kstack;
    status_t ret = kstack_alloc(&t->kernel_stack, &kstack);
    if (ret)
    {
        kfree(t);
        LOG_RETURN(ret);
    }

    // fake iretq frame — CPU pops these on iretq
    t->kstack = thread_arch_user_ctx_init(t, proc->loader_data.entry, kstack, proc->vma->start_stack, 0);

    t->proc = NULL;
    t->tid = get_tid();
    t->is_main_thread = 0;
    t->state = THREAD_READY;

    return KERRNO_SUCCESS;
}

status_t thread_create(thread_func_t entry, uintptr_t arg, uint32_t flags, thread_t **out)
{
    ENTER_FUNC("%p, %p, 0x%x", entry, arg, flags);
    thread_t *t = thread_allocate();

    vaddr_t kstack;
    status_t ret = kstack_alloc(&t->kernel_stack, &kstack);
    if (ret)
    {
        kfree(t);
        LOG_RETURN(ret);
    }

    t->kstack = thread_arch_ctx_init(t, entry, kstack, arg);

    t->tid = get_tid();
    t->state = THREAD_READY;
    thread_set_priority(t, PRIORITY_NORMAL_SHORT);

    *out = t;
    return KERRNO_SUCCESS;
}

status_t thread_reap(thread_t *t)
{
    t->state = THREAD_DEAD;
    t->tid = INVALID_TID;
    kstack_free(t->kernel_stack.stack_top);
    return kfree(t);
}
