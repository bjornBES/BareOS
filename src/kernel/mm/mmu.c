/*
 * File: mmu.c
 * File Created: 04 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 04 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "mm/mmu.h"

#include "asm/mmu_arch.h"
#include "asm/page_arch.h"

#include "debug/debug.h"

#include "mm/memdefs.h"

#include "process/process.h"

#include "memory.h"

#include "align.h"

#define DEF_FLAGS(name, pre, r, w, exec_code, is_user, cac, glo, grow_down) \
    mmu_flags_t name = {.present = pre,                                     \
                        .read = r,                                          \
                        .write = w,                                         \
                        .exec = exec_code,                                  \
                        .user = is_user,                                    \
                        .cached = cac,                                      \
                        .global = glo,                                      \
                        .grows_down = grow_down,                            \
                        .cow = 0,                                           \
                        .allocatable = 0}

#define DEFINE_FLAGS_READ_ONLY(name, exec, user) DEF_FLAGS(name, 1, 1, 0, exec, user, 0, !user, 0)
#define DEFINE_FLAGS_WRITE_ONLY(name, user)      DEF_FLAGS(name, 1, 0, 1, 0, user, 0, !user, 0)
#define DEFINE_FLAGS_RW(name, exec, user)        DEF_FLAGS(name, 1, 1, 1, exec, user, 0, !user, 0)
#define DEFINE_FLAGS_STACK(name, user)           DEF_FLAGS(name, 1, 1, 1, 0, user, 0, !user, 1)
#define DEFINE_FLAGS_MMIO(name)                  DEF_FLAGS(name, 1, 1, 1, 0, 0, 1, 0, 0)

#define MODULE                                   "mmu"

mmu_flags_t flags_none = {0};

// kernel .text
DEFINE_FLAGS_RW(kernel_text_flags, /* exec */ 1, /* user */ 0);

// kernel .data / heap
DEFINE_FLAGS_RW(kernel_data_flags, 0, 0);

// smp trampoline mapping
DEFINE_FLAGS_RW(trampoline_flags, /* exec */ 1, /* user */ 0);

// vdso segment
DEFINE_FLAGS_READ_ONLY(vdso_text_flags, /* exec */ 1, /* user */ 1);

// kernel stack
DEFINE_FLAGS_STACK(kernel_stack_flags, 0);

// user .text
mmu_flags_t text_flags = {.present = 1, .read = 1, .write = 0, .exec = 1, .user = 1, .cached = 0, .global = 0, .grows_down = 0, .cow = 0, .allocatable = 0, .large = 0};

// user stack
DEFINE_FLAGS_STACK(stack_flags, 1);

// user .data / heap
mmu_flags_t data_flags = {.present = 1, .read = 1, .write = 1, .exec = 0, .user = 1, .cached = 0, .global = 0, .grows_down = 0, .cow = 0, .allocatable = 0, .large = 0};

// user .rodata
DEFINE_FLAGS_READ_ONLY(rodata_flags, /* exec */ 0, /* user */ 1);

// MMIO
DEFINE_FLAGS_MMIO(mmio_flags);

status_t mmu_page_fault_handler(intr_frame_t *frame, mmu_fault_info_t *info)
{
    if (info->fault_addr <= USER_NULL_ZONE_SIZE)
    {
        // Null exception
        pr_err("NULL pointer dereference\n");
        pr_err("need signals for this\n");
        // TODO need signals
        FUNC_NOT_IMPLEMENTED();
    }
    if (info->fault_addr < MEMORY_DIRECT_MAP_VIRT_BASE)
    {
        // within user space
        if (info->user)
        {
            // user mode fault
            return proc_page_fault(info);
        }
    }
    return KERRNO_UNSUCCESS;
}

spinlock_t page_copy_lock = {0};

void mmu_copy_contents(paddr_t src, paddr_t dst)
{
    spinlock_acquire(&page_copy_lock);

    // map src and dst into scratch windows
    mmu_arch_map_page(&kernel_page, MEMORY_PHYS_COPY_SRC, src, kernel_data_flags, NULL);
    mmu_arch_map_page(&kernel_page, MEMORY_PHYS_COPY_DST, dst, kernel_data_flags, NULL);

    // flush TLB for both
    mmu_arch_flush_page(MEMORY_PHYS_COPY_SRC);
    mmu_arch_flush_page(MEMORY_PHYS_COPY_DST);

    memset((void *)MEMORY_PHYS_COPY_DST, 0, PAGE_SIZE);
    memcpy((void *)MEMORY_PHYS_COPY_DST, (void *)MEMORY_PHYS_COPY_SRC, PAGE_SIZE);

    // unmap scratch windows
    mmu_arch_unmap(&kernel_page, MEMORY_PHYS_COPY_SRC, NULL);
    mmu_arch_unmap(&kernel_page, MEMORY_PHYS_COPY_DST, NULL);

    spinlock_release(&page_copy_lock);
}

status_t mmu_map_region(page_table_t *table, vaddr_t _virt, paddr_t _phys, size_t size, mmu_flags_t flags, size_t *out_size)
{
    ENTER_FUNC("%p, %p, %p, %p, 0x%x, %p", table, _virt, _phys, size, flags, out_size);
    vaddr_t virt = _virt;
    paddr_t phys = _phys;

    // Round up to page boundary
    size_t pages = PAGE_ALIGN_UP(size) / PAGE_SIZE;
    if (!mmu_arch_is_prints_disable())
    {
        trace_info(MODULE, "mapping region [v%p-v%p] to [p%p-p%p] size in pages is %u with 0x%lx to %p\n", virt, virt + pages * PAGE_SIZE, phys, phys + pages * PAGE_SIZE, pages, flags, table->page_dir);
    }

    bool prints = mmu_arch_is_prints_disable();
    mmu_arch_disable_prints();
    // mmu_arch_enable_prints();
    size_t total_size = 0;
    for (size_t i = 0; i < pages; i++)
    {
        size_t mapped_size;
        status_t ret = mmu_arch_map_page(table, virt, phys, flags, &mapped_size);
        if (ret)
        {
            for (; i > 0; i--)
            {
                ret = mmu_arch_unmap(table, virt, NULL);
                if (ret)
                {
                    KERNEL_PANIC(MODULE, "shit is wrong\n");
                }
            }
            LOG_RETURN(ret);
        }
        mmu_arch_flush_page(virt);
        virt += mapped_size;
        phys += mapped_size;
        total_size += mapped_size;
    }
    mmu_arch_set_prints(prints);

    if (out_size)
    {
        *out_size = total_size;
    }
    return KERRNO_SUCCESS;
}

status_t mmu_free_region(page_table_t *table, vaddr_t _virt, size_t size)
{
    vaddr_t virt = _virt;
    // error things maybe?

    // Round up to page boundary
    size_t pages = PAGE_ALIGN_UP(size) / PAGE_SIZE;

    for (size_t i = 0; i < pages; i++)
    {
        mmu_arch_unmap(table, virt, NULL);
        virt += PAGE_SIZE;
    }
    return KERRNO_SUCCESS;
}
