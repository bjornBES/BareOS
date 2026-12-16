/*
 * File: ioremap.c
 * File Created: 10 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "mm/ioremap.h"
#include "mm/memdefs.h"
#include "mm/mmu.h"
#include "asm/mmu_arch.h"
#include "debug/debug.h"

#include "init.h"

#define MODULE "IOREMAP"

vaddr_t mmio_bump = (vaddr_t)MEMORY_MMIO_VIRT_BASE;

__init status_t ioremap_init()
{
    mmio_bump = (vaddr_t)MEMORY_MMIO_VIRT_BASE;
    return KERRNO_SUCCESS;
}

CONSTRUCTOR_INITCALL(ioremap_init);

status_t ioremap(paddr_t phys, size_t size, vaddr_t *out_addr)
{
    ENTER_FUNC("%p, %p", phys, size);
    vaddr_t virt = mmio_bump;

    if (!mmu_arch_is_prints_disable())
    {
        trace_info(MODULE, "mapping p%p to v%p\n", phys, virt);
        trace_info(MODULE, "mapping %u bytes\n", size);
    }

    paddr_t aligned_paddr = PAGE_ALIGN_DOWN(phys);

    status_t ret = mmu_map_region(&kernel_page, virt, aligned_paddr, size, mmio_flags, NULL);
    KERRNO_CHECK_AND_RETURN(ret);

    mmio_bump += PAGE_ALIGN_UP(size);

    *out_addr = virt;
    return KERRNO_SUCCESS;
}
