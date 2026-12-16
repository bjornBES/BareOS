/*
 * File: rsdt.c
 * File Created: 10 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "acpi/rsdt.h"
#include "acpi/table.h"

#include "asm/page_arch.h"
#include "asm/mmu_arch.h"

#include "debug/debug.h"

#include "mm/ioremap.h"

#include "init.h"

// structure for revision 0 (version 1.0)
typedef struct rsdp
{
    char signature[8];
    uint8_t checksum;
    char oem_id[6];
    uint8_t revision;
    uint32_t rsdt_address;
} PACKED rsdp_t;

// structure for revision 2 (version 2.0+)
typedef struct xsdp
{
    char signature[8];
    uint8_t checksum;
    char oem_id[6];
    uint8_t revision;
    uint32_t rsdt_address; // deprecated since version 2.0

    uint32_t length;
    uint64_t xsdt_address;
    uint8_t extended_checksum;
    uint8_t reserved[3];
} PACKED xsdp_t;

#define MODULE "RSDT"

status_t rsdt_parse(boot_params_t *bp)
{
    // trace_debug(MODULE, "bp->acpi.rsdp_address = %p\n", bp->acpi.rsdp_address);
    mmu_arch_enable_prints();
    vaddr_t addr;
    rsdp_t *rsdp;
    status_t ret = ioremap(bp->acpi.rsdp_address, 1024, &addr);
    mmu_arch_disable_prints();
    KERRNO_CHECK_RETURN(ret);
    rsdp = (rsdp_t *)(addr + GET_PAGE_OFFSET(bp->acpi.rsdp_address));
    trace_debug(MODULE, "rsdp = %p\n", rsdp);
    
    if (rsdp->revision != 0)
    {
        xsdp_t *xsdp = (xsdp_t *)rsdp;
        // hexdump(xsdp, sizeof(xsdp_t), 16);
        table_set_base_xsdt((vaddr_t)xsdp->xsdt_address, bp->acpi.rsdp_address);
        trace_crit(MODULE, "rsdp is XSDT\n");
        for (;;)
        {
            ;
        }
        
        return 1;
    }
    hexdump(rsdp, sizeof(rsdp_t), 16);
    // trace_info(MODULE, "%u,%u,0x%08x", rsdp->checksum, rsdp->revision, rsdp->rsdt_address);
    
    // trace_info(MODULE, "phys base = %p", bp->acpi.rsdp_address);
    table_set_base((vaddr_t)rsdp->rsdt_address, bp->acpi.rsdp_address);

    return KERRNO_SUCCESS;
}


