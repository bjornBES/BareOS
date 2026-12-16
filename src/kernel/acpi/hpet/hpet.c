/*
 * File: hpet.c
 * File Created: 16 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "acpi/hpet/hpet.h"
#include "acpi/table.h"

#include "asm/hpet_arch.h"

#include "irq/irq.h"
#include "cpu/cpu.h"

#include "debug/debug.h"
#include "dev/device.h"

#include "mm/memdefs.h"
#include "mm/ioremap.h"

#include "timer/timer.h"

#include "debug/debug.h"

#include "resource/resource.h"

#include "init.h"

#include "memory.h"
#include "math.h"

#include <binary.h>

#define MODULE                         "hpet"

// timer N register offsets
#define HPET_TIMER_CONFIG(n)           (0x100 + 0x20 * n) // config and capabilities
#define HPET_TIMER_COMPARATOR(n)       (0x108 + 0x20 * n) // comparator value

#define HPET_REG_CAPS                  0x00               // capabilities and ID
#define HPET_REG_CONFIG                0x10               // Interrupt Status Register
#define HPET_REG_STATUS                0x20               // general configuration
#define HPET_REG_COUNTER               0xF0               // main counter value

#define HPET_TIMER_CONFIG_INTENABLE    (1 << 2)           // enable interrupt
#define HPET_TIMER_CONFIG_PERIODIC     (1 << 3)           // periodic mode
#define HPET_TIMER_CONFIG_PERIODIC_CAP (1 << 4)           // check this first — periodic supported?
#define HPET_TIMER_CONFIG_ROUTE(n)     ((uint64_t)n << 9) // GSI route

#define HPET_CONFIG_ENABLE             (1 << 0)

#define HPET_MAX_COMPARATORS           32

typedef struct hpet_table
{
    sdt_header_t header;

    uint8_t hardware_rev_id;

    uint8_t comparator_count : 5;
    uint8_t counter_size : 1;
    uint8_t reserved : 1;
    uint8_t legacy_replacement : 1;
    uint16_t pci_vendor_id;

    generic_address_structure base_address;

    uint8_t hpet_number;
    uint16_t minimum_clock_tick;
    uint8_t page_protection;
} PACKED hpet_table_t;

typedef struct
{
    uint8_t index;
    gsi_t gsi;
    kernel_irq_t irq;
    bool in_use;
    timer_callback_t callback;
} hpet_comparator_t;

static hpet_comparator_t *comparators;
static uint8_t comparator_count = 0;
vaddr_t hpet_base = 0;
uint64_t hpet_freq = 0;

static uint32_t period_fs;
static volatile uint64_t s_ticks = 0;
hpet_table_t *hpet;

uint64_t hpet_read_counter(timer_source_t *self)
{
    return hpet_arch_read(HPET_REG_COUNTER);
}

uint64_t hpet_ticks_to_ns(timer_source_t *self, uint64_t ticks)
{
    return (ticks * 1000000000ull) / hpet_freq;
}

INTERNAL_INLINE hpet_comparator_t *hpet_alloc_comparator()
{
    for (size_t i = 0; i < comparator_count; i++)
    {
        if (comparators[i].in_use == false)
        {
            comparators[i].in_use = true;
            return &comparators[i];
        }
    }
    return NULL;
}

// clock event ops
status_t hpet_set_oneshot(timer_source_t *dev, uint64_t ns, timer_callback_t cb)
{
    trace_err(MODULE, "one short");
    hpet_comparator_t *comp = hpet_alloc_comparator();
    if (!comp)
    {
        KERRNO_RETURN(KERRNO_DEV_NO_MEMORY, "No more free comparators\n");
    }

    comp->callback = cb;

    uint64_t ticks = (ns * hpet_freq) / 1000000000ull;
    uint64_t target = hpet_arch_read(HPET_REG_COUNTER) + ticks;

    // disable comparator, set oneshot, set target, enable
    hpet_arch_write(HPET_TIMER_CONFIG(comp->index), hpet_arch_read(HPET_TIMER_CONFIG(comp->index)) | HPET_TIMER_CONFIG_INTENABLE);
    hpet_arch_write(HPET_TIMER_COMPARATOR(comp->index), target);

    return KERRNO_SUCCESS;
}

status_t hpet_set_periodic(timer_source_t *dev, uint64_t ns, timer_callback_t cb)
{
    hpet_comparator_t *comp = hpet_alloc_comparator();
    if (!comp)
    {
        KERRNO_RETURN(KERRNO_DEV_NO_MEMORY, "No more free comparators\n");
    }

    comp->callback = cb;

    uint64_t ticks = (ns * hpet_freq) / 1000000000ull;

    hpet_arch_write(HPET_TIMER_CONFIG(comp->index), hpet_arch_read(HPET_TIMER_CONFIG(comp->index)) | HPET_TIMER_CONFIG_INTENABLE | HPET_TIMER_CONFIG_PERIODIC);
    hpet_arch_write(HPET_TIMER_COMPARATOR(comp->index), ticks);

    return KERRNO_SUCCESS;
}

status_t hpet_cancel(timer_source_t *dev)
{
    // disable all comparators
    for (int i = 0; i < comparator_count; i++)
    {
        hpet_arch_write(HPET_TIMER_CONFIG(i), 0);
    }
    return KERRNO_SUCCESS;
}

status_t hpet_irq_handler(intr_frame_t *regs, void *ctx)
{
    trace_debug(MODULE, "comparator IRQ fired");
    hpet_comparator_t *comp = (hpet_comparator_t *)ctx;
    hpet_arch_write(HPET_REG_CONFIG, 1 << comp->index);
    if (comp->callback)
    {
        comp->callback(NULL);
    }
    comp->in_use = false;
    irq_eoi(comp->gsi);
    return KERRNO_IRQ_HANDLED;
}

status_t hpet_timer_enable(timer_source_t *self)
{
    for (int i = 0; i < comparator_count; i++)
    {
        irq_enable(comparators[i].irq);
    }
    return KERRNO_SUCCESS;
}

status_t hpet_timer_disable(timer_source_t *self)
{
    hpet_cancel(self);
    for (int i = 0; i < comparator_count; i++)
    {
        comparators[i].in_use = false;
        irq_disable(comparators[i].irq);
    }
    return KERRNO_SUCCESS;
}

status_t hpet_main_timer_enable(timer_source_t *self)
{
    hpet_arch_write(HPET_REG_CONFIG, hpet_arch_read(HPET_REG_CONFIG) | HPET_CONFIG_ENABLE);
    return KERRNO_SUCCESS;
}

status_t hpet_main_timer_disable(timer_source_t *self)
{
    hpet_arch_write(HPET_REG_CONFIG, hpet_arch_read(HPET_REG_CONFIG) & ~HPET_CONFIG_ENABLE);
    return KERRNO_SUCCESS;
}

status_t hpet_register()
{
    timer_source_t *hpet_main_timer = timer_create();
    device_t *hpet_main_dev = &hpet_main_timer->dev;
    hpet_main_timer->caps.invariant = 1;
    hpet_main_timer->caps.read_cost_ns = 100000;
    hpet_main_timer->caps.freq_hz = hpet_freq;
    hpet_main_timer->caps.min_interval_ns = 1;
    hpet_main_timer->caps.max_interval_ns = UINT64_MAX / hpet_freq;

    hpet_main_timer->read_counter = hpet_read_counter;
    hpet_main_timer->ticks_to_ns = hpet_ticks_to_ns;
    hpet_main_timer->timer_enable = hpet_main_timer_enable;
    hpet_main_timer->timer_disable = hpet_main_timer_disable;

    // (device_id_t)MKDEV_KERNEL(hpet_main_dev->class->type, DEV_AUTO_DEV, DEV_AUTO_MIN)
    status_t ret = device_register_with_name(hpet_main_dev, "hpet-main");
    KERRNO_CHECK_AND_RETURN(ret);

    timer_source_t *hpet_timer = timer_create();
    device_t *hpet_dev = &hpet_timer->dev;
    hpet_timer->caps.interrupt_capable = 1;
    hpet_timer->caps.supports_oneshot = 1;
    hpet_timer->caps.supports_periodic = 1;
    hpet_timer->caps.read_cost_ns = 100000;
    hpet_timer->caps.freq_hz = hpet_freq;
    hpet_timer->caps.min_interval_ns = 1;
    hpet_timer->caps.max_interval_ns = UINT32_MAX / hpet_freq;

    hpet_timer->arm_oneshot = hpet_set_oneshot;
    hpet_timer->arm_periodic = hpet_set_periodic;
    hpet_timer->cancel = hpet_cancel;
    hpet_timer->timer_enable = hpet_timer_enable;
    hpet_timer->timer_disable = hpet_timer_disable;

    ret = device_register_child_with_name(hpet_dev, "hpet", hpet_main_dev);
    KERRNO_CHECK_AND_RETURN(ret);

    hpet_arch_write(HPET_REG_CONFIG, hpet_arch_read(HPET_REG_CONFIG) | HPET_CONFIG_ENABLE);
    hpet_arch_write(HPET_REG_COUNTER, 0);

    // timer_register(hpet_timer);
    // timer_register(hpet_main_timer);

    return KERRNO_SUCCESS;
}

status_t hpet_parse()
{
    sdt_header_t *hpet_header = (sdt_header_t *)table_get_table(0x54455048);
    if (!hpet_header)
    {
        KERRNO_RETURN(KERRNO_ENTRY_NOT_FOUND, "no hpet found\n")
    }
    trace_info(MODULE, "hpet found revision=%u\n", hpet_header->revision);

    table_verify_checksum(hpet_header);

    hpet = (hpet_table_t *)hpet_header;

    if (!hpet)
    {
        trace_crit(MODULE, "no HPET");
        KERRNO_RETURN_NO_PRINT(KERRNO_UNSUCCESS);
    }
    trace_info(MODULE, "IO address_space = %x\n", hpet->base_address.address_space);
    trace_info(MODULE, "IO access_size = %x\n", hpet->base_address.access_size);
    trace_info(MODULE, "IO address = %p\n", hpet->base_address.address);
    resource_t *hpet_res = kmalloc(sizeof(resource_t));
    if (hpet->base_address.address_space == ADDRESS_SPACE_MEMORY)
    {
        resource_request(&mem_space.root, hpet_res, hpet->base_address.address, hpet->base_address.address + 4096, "hpet", RES_TYPE_PLATFORM_FIXED, RES_FLAG_NONE);
    }
    else
    {
        // resource_request(resource_find(&io_space, ));
    }
    volatile paddr_t phys = hpet->base_address.address;
    vaddr_t virt;
    status_t ret = ioremap(phys, 4096, &virt);
    KERRNO_CHECK_AND_RETURN(ret);
    hpet_base = virt;
    trace_info(MODULE, "mapped IO address from %p to %p\n", phys, virt);

    uint64_t caps = hpet_arch_read(HPET_REG_CAPS);
    if (!caps)
    {
        KERRNO_RETURN(KERRNO_UNSUCCESS, "caps 0x%016x are not valid\n", caps); // TODO
    }
    trace_info(MODULE, "caps=0x%llx\n", caps);

    // clock period is in femtoseconds, stored in bits [63:32]
    period_fs = caps >> 32;
    hpet_freq = 1000000000000000ull / period_fs;

    trace_info(MODULE, "period=%u fs freq=%u hz\n", period_fs, hpet_freq);

    // enable the main counter
    hpet_arch_write(HPET_REG_CONFIG, hpet_arch_read(HPET_REG_CONFIG) | HPET_CONFIG_ENABLE);

    uint64_t timer0_cfg = hpet_arch_read(HPET_TIMER_CONFIG(0));

    // check periodic is supported
    if (!(timer0_cfg & HPET_TIMER_CONFIG_PERIODIC_CAP))
    {
        KERRNO_RETURN(KERRNO_UNSUCCESS, "timer0 does not support periodic mode\n"); // TODO
    }

    // enumerate comparators
    comparator_count = BIT_GET_RANGE(caps, 8, 12);
    trace_debug(MODULE, "hpet->comparator_count = %u\n", hpet->comparator_count);
    trace_debug(MODULE, "comparator_count = %u\n", comparator_count);
    comparators = kcalloc(comparator_count, sizeof(hpet_comparator_t));
    for (int i = 0; i < comparator_count; i++)
    {
        uint64_t timer_cfg = hpet_arch_read(0x100 + 0x20 * i);
        trace_debug(MODULE, "comparator %u cfg = 0x%llx\n", i, timer_cfg);
        uint32_t irq_mask = BIT_GET_RANGE(timer_cfg, 32, 63);

        trace_debug(MODULE, "comparator has mask 0x%x\n", irq_mask);
        gsi_t gsi;
        status_t ret = irq_pick_free_gsi(irq_mask, &gsi);
        if (ret)
        {
            trace_crit(MODULE, "irq_pick_free_gsi returned 0x%x\n", ret);
        }
        trace_debug(MODULE, "comparator %u got irq%u\n", i, gsi);

        comparators[i].index = i;
        comparators[i].gsi = gsi;
        comparators[i].in_use = false;

        // route comparator to IRQ
        uint64_t expected_value = hpet_arch_read(HPET_TIMER_CONFIG(i)) | (gsi << 9);
        hpet_arch_write(HPET_TIMER_CONFIG(i), expected_value);

        trace_debug(MODULE, "%x == %x\n", BIT_GET_RANGE(hpet_arch_read(HPET_TIMER_CONFIG(i)), 9, 13), gsi);

        irq_request(gsi, IRQ_SOURCE_GSI, hpet_irq_handler, INT_FLAG_EDGE | INT_FLAG_HIGH, "hpet", &comparators[i], &comparators[i].irq);

        if (BIT_GET(timer_cfg, 5) == 1)
        {
            // timer has 64 bit
            BIT_UNSET(timer_cfg, 8); // disable forced 32 bit mode
        }
    }

    return hpet_register();
}

ARCHDONE_INITCALL(hpet_parse)

status_t hpet_intcall_device()
{
    return KERRNO_SUCCESS;
}

DEVICE_INITCALL(hpet_intcall_device);

