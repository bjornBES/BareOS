/*
 * File: process.c
 * File Created: 04 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 04 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include "process/processt.h"
#include "process/process.h"
#include "process/pid.h"

#include "mm/pmm/pmm.h"

#include "mm/vma/vma.h"

#include "asm/cpu_arch.h"

#include "sched/sched.h"

#include "sync/spinlock.h"

#include "memory.h"

#define MODULE "process"

ALWAYS_INLINE INTERNAL void process_lock(process_t *proc)
{
    spinlock_acquire(&proc->pdb_lock);
}

ALWAYS_INLINE INTERNAL void process_unlock(process_t *proc)
{
    spinlock_release(&proc->pdb_lock);
}

#define LOCK_NAME proc_lock
DEF_LOCK(LOCK_NAME);

status_t proc_page_fault(mmu_fault_info_t *info)
{
    process_t *current_proc;
    status_t ret = process_get_current(&current_proc);

    vma_t *vma;
    ret = vma_find(current_proc->vma, info->fault_addr, &vma);
    if (ret)
    {
        // no vma
        pr_err("need signals for this\n");
        // TODO need signals
        FUNC_NOT_IMPLEMENTED();
    }

    paddr_t phys_addr;
    mmu_arch_virt_to_phys(&info->page_directory, info->fault_addr, &phys_addr);

    if (vma->flags.write)
    {
        if (info->write && info->present && info->is_cow)
        {
            pr_info("Fault was a COW\n");
            paddr_t new_phys;
            pmm_alloc_frame(&new_phys);

            mmu_copy_contents(phys_addr, new_phys);
            pmm_deref_frame(phys_addr); // decrement old frame's refcount
            mmu_arch_unmap(current_proc->vma->page_directory, PAGE_ALIGN_DOWN(info->fault_addr), NULL);

            // remap this VA to new_phys with write=1, cow=0
            mmu_flags_t new_flags = info->entry_flags;
            new_flags.write = 1;
            new_flags.cow = 0;
            new_flags.user = 1;
            ret = mmu_arch_map_page(current_proc->vma->page_directory, PAGE_ALIGN_DOWN(info->fault_addr), new_phys, new_flags, NULL);
            mmu_arch_flush_page(info->fault_addr);
            return ret;
        }
        else if (info->read && info->present && info->is_cow)
        {
            // no vma
            KERNEL_PANIC(MODULE, "That should not happen\n");
        }
    }

    return KERRNO_UNSUCCESS;
}

status_t proc_allocate(process_t *parent, process_t **out_proc)
{
    ENTER_FUNC("%p, %p", parent, out_proc);
    process_t *proc = kzmalloc(sizeof(process_t));
    *out_proc = proc;
    if (parent)
    {
        proc->parent = parent;
        proc->pid_blk = parent->pid_blk;
    }
    status_t ret = pid_allocate(proc);
    KERRNO_CHECK_RETURN(ret);
    list_initialize(&proc->children);
    list_initialize(&proc->threads);
    return ret;
    // sched_add(main_thread);
}

status_t proc_add_thread(process_t *proc, thread_t *t)
{
    t->proc = proc;
    sched_add(t);
    if (!proc->main_thread && t->is_main_thread)
    {
        proc->main_thread = t;
    }
    return ADD_THIS_TO_LIST(proc->threads, t);
}

status_t proc_add(process_t *parent, process_t *child)
{
    ADD_THIS_TO_LIST(parent->children, child);
    child->parent = parent;
    return KERRNO_SUCCESS;
}

status_t proc_run(process_t *proc)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

status_t process_get_current(process_t **out_proc)
{
    *out_proc = THIS_CPU_ENTRY()->current_proc;
    return KERRNO_SUCCESS;
}
