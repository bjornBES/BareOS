/*
 * File: table.c
 * File Created: 10 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "acpi/table.h"

#include "asm/mmu_arch.h"
#include "asm/page_arch.h"

#include "debug/debug.h"

#include "mm/ioremap.h"

#include "resource/resource.h"

#include <config.h>

#define MODULE "ACPI-TABLE"

typedef struct
{
    sdt_header_t header;
    uint32_t entries[];
} PACKED rsdt_t;

typedef struct
{
    sdt_header_t header;
    uint64_t entries[];
} PACKED xsdt_t;

sdt_header_t *tables[CONFIG_ACPI_MAX_TABLES] = {0};
uint32_t signature_table[CONFIG_ACPI_MAX_TABLES] = {0};
int table_count = 0;

sdt_header_t *table_get_table(uint32_t signature)
{
    for (int i = 0; i < table_count; i++)
    {
        trace_info(MODULE, "comparing 0x%04x to 0x%04x\n", signature_table[i], signature);
        if (signature_table[i] == signature)
        {
            return tables[i];
        }
    }
    return NULL;
}

status_t table_verify_checksum(sdt_header_t *header)
{
    uint8_t sum = 0;

    for (int i = 0; i < header->length; i++)
    {
        sum += ((uint8_t *)header)[i];
    }

    if (sum == 0)
    {
        return KERRNO_SUCCESS;
    }
    return 1;
}

void table_cache_tables(void *table, bool is_xsdt)
{
    sdt_header_t *table_header;
    rsdt_t *rsd_table;
    xsdt_t *xsd_table;
    int entries = 0;
    if (is_xsdt)
    {
        xsd_table = table;
        table_header = &xsd_table->header;
        entries = (xsd_table->header.length - sizeof(sdt_header_t)) / 8;
    }
    else
    {
        rsd_table = table;
        table_header = &rsd_table->header;
        entries = (rsd_table->header.length - sizeof(sdt_header_t)) / 4;
    }
    trace_info(MODULE, "%u,%u\n", table_header->length, table_header->creator_revision);
    trace_info(MODULE, "number of entries = %u\n", entries);
    for (int i = 0; i < entries; i++)
    {
        sdt_header_t *entry;
        if (is_xsdt)
        {
            entry = (void *)(paddr_t)xsd_table->entries[i];
        }
        else
        {
            entry = (void *)(paddr_t)rsd_table->entries[i];
        }

        if (table_count < CONFIG_ACPI_MAX_TABLES)
        {
            mmu_arch_map_page(&kernel_page, PAGE_ALIGN_DOWN((vaddr_t)entry), PAGE_ALIGN_DOWN((paddr_t)entry), kernel_data_flags, NULL);
            trace_info(MODULE, "table[%i] sig=%04x/%c%c%c%c addr=%p\n", i, entry->signature, ((char *)&entry->signature)[0], ((char *)&entry->signature)[1], ((char *)&entry->signature)[2], ((char *)&entry->signature)[3], entry);
            signature_table[table_count] = entry->signature;

            uint32_t size = entry->length;
            mmu_arch_unmap(&kernel_page, PAGE_ALIGN_DOWN((vaddr_t)entry), NULL);
            vaddr_t table_addr;
            status_t ret = ioremap((paddr_t)entry, size, &table_addr);
            if (ret)
            {
                return;
            }
            tables[table_count++] = (sdt_header_t *)(table_addr + GET_PAGE_OFFSET((paddr_t)entry));
        }
    }
}

INTERNAL status_t table_map_base(vaddr_t base, off_t header_field_offset, void **out_addr)
{
    status_t ret = mmu_arch_map_page(&kernel_page, PAGE_ALIGN_DOWN(base), PAGE_ALIGN_DOWN(base), kernel_data_flags, NULL);
    if (ret)
    {
        mmu_arch_unmap(&kernel_page, PAGE_ALIGN_DOWN((vaddr_t)base), NULL);
        LOG_RETURN(ret);
    }

    sdt_header_t *header = (sdt_header_t *)(header_field_offset + base);
    size_t size = header->length;
    ret = mmu_arch_unmap(&kernel_page, PAGE_ALIGN_DOWN((vaddr_t)base), NULL);
    KERRNO_CHECK_AND_RETURN(ret);

    vaddr_t result;
    ret = ioremap((paddr_t)base, size, &result);
    KERRNO_CHECK_AND_RETURN(ret);
    *out_addr = (void *)(result + GET_PAGE_OFFSET(base));
    return KERRNO_SUCCESS;
}

void table_set_base(vaddr_t base, paddr_t pbase)
{
    rsdt_t *rsd_table;
    table_map_base(base, offsetof(rsdt_t, header), (void **)&rsd_table);

    resource_t *acpi = resource_create();
    resource_request(&mem_space.root, acpi, pbase, pbase + rsd_table->header.length, "ACPI tables", RES_TYPE_ACPI_TABLES, RES_FLAG_NONE);
    table_cache_tables(rsd_table, false);
}

void table_set_base_xsdt(vaddr_t base, paddr_t pbase)
{
    xsdt_t *xsd_table;
    table_map_base(base, offsetof(rsdt_t, header), (void **)&xsd_table);

    resource_t *acpi = resource_create();
    resource_request(&mem_space.root, acpi, pbase, pbase + xsd_table->header.length, "ACPI tables", RES_TYPE_ACPI_TABLES, RES_FLAG_NONE);
    table_cache_tables(xsd_table, true);
}
