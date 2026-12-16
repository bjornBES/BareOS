/*
 * File: paging.c
 * File Created: 31 Aug 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 31 Aug 2026
 * Modified By: BjornBEs
 * -----
 */

#include "asm/mmu_arch.h"
#include "asm/frame_arch.h"
#include "asm/ivt_arch.h"
#include "asm/vectors_arch.h"

#include "mm/pmm/pmm.h"
#include "mm/memdefs.h"

#include "debug/debug.h"

#include "ivt/ivt.h"

#include "align.h"
#include "memory.h"
#include "string.h"
#include "kernel/paging/paging.h"
#include "panic.h"
#include "math.h"

#include <binary.h>

/// @ingroup arch_x86_mmu
/// @{

#define MODULE "x86-paging"

typedef union
{
    uint64_t raw;

    struct
    {
        uint64_t ignored0 : 3;
        uint64_t pwt : 1;   /* Page-level write-through */
        uint64_t pcd : 1;   /* Page-level cache disable */
        uint64_t ignored1 : 7;
        uint64_t addr : 40; /* Physical address >> 12 */
        uint64_t reserved : 12;
    } PACKED;
} cr3_t;

page_table_t kernel_page;

bool paging_disable_print = false;

int mmu_arch_page_fault(intr_frame_t *frame)
{
    // irq_arch_disable();
    __asm__("cli");
    mmu_fault_info info;

    // pmm_print_info_verbose();

    vaddr_t cr2;
    __asm__("mov %0, cr2" : "=rm"(cr2));

    uint64_t cr3;
    uint64_t kernel_paging = (uint64_t)kernel_page.page_dir_phys;
    __asm__ volatile("mov %0, cr3" : "=r"(cr3));
    bool cr3_is_kernel = cr3 == kernel_paging;
    info.page_directory.page_dir = phys_to_virt_auto(cr3);
    info.page_directory.page_dir_phys = (paddr_t)cr3;

    frame_arch_dump_frame(frame);
    trace_info(MODULE, "CR2: 0x%016llx CR3: 0x%016llx\n", cr2, cr3);

    info.fault_addr = cr2;

    // mmu_flags_t entry_flags;
#ifdef PAGING_64
    /*     page_table_entry64 *entry = paging64_get_entry(&info.page_directory, cr2, PAGING_LEVEL_PT, 0, 0);
        if (!entry)
        {
            entry = paging64_get_entry(&info.page_directory, cr2, PAGING_LEVEL_PD, 0, 0);
        }
        if (entry)
        {
            entry_flags = pte_to_mm_flags(entry->raw & PAGE_FLAGS_MASK);
            // trace_debug(MODULE, "flags = %x raw = %x", entry_flags, entry->raw & PAGE_FLAGS_MASK);
        } */
    paging_print_info(&info.page_directory, cr2);
#else
#endif

    info.as_kernel = cr3_is_kernel;
    info.present = BIT_GET(frame->error, 0);
    info.write = BIT_GET(frame->error, 1);
    info.user = BIT_GET(frame->error, 2);
    info.fetch = BIT_GET(frame->error, 4);
    // info.entry_flags = entry_flags;
    // info.is_cow = entry_flags.cow;
    info.pc = frame->pc;
    info.sp = frame->sp;

    trace_info(MODULE, "[Page Fault] present %s\n", info.present BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] write %s\n", info.write BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] user %s\n", info.user BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] exec %s\n", info.fetch BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] is cow page %s\n", info.is_cow BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] reserved bit violation %s\n", BIT_GET(frame->error, 3) BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] protection keys %s\n", BIT_GET(frame->error, 5) BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] shadow-stack access %s\n", BIT_GET(frame->error, 6) BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] HLAT paging %s\n", BIT_GET(frame->error, 7) BOOL_TO_STRING);
    trace_info(MODULE, "[Page Fault] SGX-specific access-control %s\n", BIT_GET(frame->error, 15) BOOL_TO_STRING);

    KERNEL_PANIC(MODULE, "\n");

    // int result = mmu_page_fault_handler(frame, &info);
    return 1;
}

void mmu_arch_init(boot_params_t *bp)
{
    mmu_arch_disable_prints();
    mmu_arch_enable_prints();
    pmm_zone_info_t *info = pmm_get_kernel_zone_info();

    paddr_t kernel_start_phys = bp->kernel_phys_base;

    status_t ret = pmm_alloc_frame(&kernel_page.page_dir_phys);
    KERRNO_CHECK_RETURN(ret);
    if (ret)
    {
        KERNEL_PANIC(MODULE, "\n");
    }

    paddr_t phys_start = ALIGN_2_UP(max(info->phys_start, kernel_start_phys), 0x200000);

    size_t size = max(phys_start - kernel_start_phys, bp->kernel_size) - 0x200000;

    // trace_debug(MODULE, "kernel_text_flags = %llx, @ %p", kernel_text_flags, &kernel_text_flags);
    ret = map(&kernel_page, kernel_start_phys, bp->kernel_virt_base, size, kernel_text_flags);
    KERRNO_CHECK_RETURN(ret);
    if (ret)
    {
        KERNEL_PANIC(MODULE, "\n");
    }
    

    size_t pmm_size = ALIGN_2_UP(info->phys_end - info->phys_start, 0x1000000);
    trace_warn(MODULE, "pmm_start = %p pmm_end = %p\n", phys_start, info->phys_end);
    ret = map(&kernel_page, phys_start, (vaddr_t)info->virt_start + phys_start, pmm_size, kernel_data_flags);
    KERRNO_CHECK_RETURN(ret);
    if (ret)
    {
        KERNEL_PANIC(MODULE, "\n");
    }

    trace_debug(MODULE, "setting cr3\n");
    inline_asm("mov cr3, %0" : : "r"(kernel_page.page_dir_phys));
    // trace_debug(MODULE, "kernel_page @%p", &kernel_page);

    ret = ivt_set_handler(EXC_FAULT, mmu_arch_page_fault);
    KERRNO_CHECK_RETURN(ret);
    if (ret)
    {
        KERNEL_PANIC(MODULE, "\n");
    }

    pmm_print_info_verbose();

    paging_print_tree(&kernel_page);
}

status_t mmu_arch_create_table(page_table_t **out_table)
{
    page_table_t *result = kzmalloc(sizeof(page_table_t));

    paging_create_table(result);

    *out_table = result;

    return paging_copy_con_entries(result, &kernel_page);
}

status_t mmu_arch_load_table(page_table_t *table)
{
    // ENTER_FUNC("%p", table);
    paddr_t cr3 = (paddr_t)table->page_dir_phys;
    // trace_debug(MODULE, "loading %p/%p", cr3, table->page_dir);
    inline_asm("mov cr3, %0" : : "r"(cr3));
    return KERRNO_SUCCESS;
}

status_t mmu_arch_current_table(page_table_t *table)
{
    paddr_t cr3;
    __asm__ volatile("mov %0, cr3" : "=r"(cr3));
    vaddr_t virt_cr3 = phys_to_virt_auto(cr3);
    table->page_dir = virt_cr3;
    table->page_dir_phys = cr3;
    return KERRNO_SUCCESS;
}

status_t mmu_arch_get_zone(paddr_t start, paddr_t end, paddr_t *out_split, memory_zone_t *out_zone)
{
    ENTER_FUNC("%p, %p, %p, %p", start, end, out_split, out_zone);
    if (start <= 0 || start < 0x100000)
    {
        if (end >= 0x100000)
        {
            *out_split = 0x100000;
            KERRNO_RETURN(KERRNO_BAD_PADDR, "size is over 1 MB\n");
        }
        *out_zone = MEMORY_ZONE_BELOW_1MB;
    }
    // else if (start <= 0x100000 || start < 0x1000000)
    // {
    //     if (end >= 0x1000000)
    //     {
    //         *out_split = 0x1000000;
    //         KERRNO_RETURN(KERRNO_BAD_PADDR, "size is over 16 MB");
    //     }
    //     *out_zone = MEMORY_ZONE_BELOW_16MB;
    // }
    else
    {
        *out_zone = MEMORY_ZONE_BELOW_4GB;
    }
    return KERRNO_SUCCESS;
}

status_t mmu_arch_copy_from_kernel(page_table_t *table)
{
    return paging_copy_con_entries(table, &kernel_page);
}

status_t mmu_arch_copy_from(page_table_t *dest, page_table_t *src)
{
    return paging_copy_con_entries(dest, src);
}

status_t mmu_arch_map_page(page_table_t *table, vaddr_t virtAddr, paddr_t physAddr, mmu_flags_t flags, size_t *out_size)
{
    // this is done becurse the kernel should be able to map with 2 MB pages only 4 KB for the kernel
    // and then other systems like the DMA can map with 2 MB pages.
    flags.large = 0;
    if (!paging_disable_print)
    {
        ENTER_FUNC("%p, %p, %p, 0x%x", table, virtAddr, physAddr, flags);
    }
    vaddr_t virt = (vaddr_t)ALIGN_2_UP((uint64_t)virtAddr, PAGE_SIZE);

    size_t size;
    status_t ret = allocate_leaf(table, virt, physAddr, flags, &size);
    if (ret)
    {
        if (ret == KERRNO_MISMATCHED_VALUES)
        {
            return KERRNO_PERMISSION_DENIED;
        }
    }
    if (out_size)
    {
        *out_size = size;
    }
    return ret;
}

status_t mmu_arch_unmap(page_table_t *table, vaddr_t virt, paddr_t *out_paddr)
{
    if (!paging_disable_print)
    {
        ENTER_FUNC(MODULE, "%p, %p", table, virt);
    }

    paddr_t addr;
    status_t ret = paging_unmap_page(table, virt, &addr);

    if (ret)
    {
        return ret;
    }
    ret = paging_clean_up(table, virt);
    if (ret)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "Internal function (paging_clean_up) return %u\n", ret);
    }
    if (out_paddr)
    {
        *out_paddr = addr;
    }
    return KERRNO_SUCCESS;
}

status_t mmu_arch_protect(page_table_t *table, vaddr_t virt, mmu_flags_t flags)
{
    return paging_remap_flags(table, virt, flags);
}

status_t mmu_arch_virt_to_phys(page_table_t *table, vaddr_t virt, paddr_t *out_paddr)
{
    // paging_print_tree(table);
    paddr_t addr;
    status_t ret = paging_get_physical(table, virt, &addr);
    if (out_paddr)
    {
        *out_paddr = addr;
    }
    return ret;
}

status_t mmu_arch_is_present(page_table_t *table, vaddr_t virt, bool *is_present)
{
    mmu_mapping_t entry;
    paging_get_entry(table, virt, &entry);

    *is_present = false;
    if (entry.flags.present)
    {
        *is_present = true;
    }
    return KERRNO_SUCCESS;
}

void mmu_arch_flush_page(vaddr_t virt)
{
    inline_asm("invlpg [%0]" ::"r"((uintptr_t)(virt)) : "memory");
}

void mmu_arch_flush_all()
{
    uint64_t kernel_cr3;
    inline_asm("mov %0, cr3" : "=r"(kernel_cr3));
    // trace_debug(MODULE, "reloading cr3 %p", kernel_cr3);
    inline_asm("mov cr3, %0" ::"r"(kernel_cr3) : "memory");
}

void mmu_arch_disable_prints()
{
    paging_disable_print = true;
}

void mmu_arch_enable_prints()
{
    paging_disable_print = false;
}

void mmu_arch_set_prints(bool disable)
{
    paging_disable_print = disable;
}

bool mmu_arch_is_prints_disable()
{
    return paging_disable_print;
}

/// @}
