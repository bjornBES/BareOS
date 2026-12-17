/*
 * File: apic.c
 * File Created: 15 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 15 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "kernel/acpi/apic/apic.h"
#include "kernel/acpi/apic/ioapic.h"
#include "kernel/acpi/apic/lapic.h"

#include "cpu/cpu.h"

#include "debug/debug.h"

#include "irq/irq.h"

#include "string.h"
#include "memory.h"

#define MODULE "x86-apic"

bool enabled_x2apic = false;

irq_controller_caps_t apic_controller_caps = {
    .eoi_model = IRQC_EOI_LOCAL_APIC,
    .flags = IRQC_CAP_TARGET_CPU | IRQC_CAP_SET_TRIGGER | IRQC_CAP_SET_POLARITY | IRQC_CAP_MASK_LINE,
    .vector_min = FIRST_EXTERNAL_VECTOR,
    .vector_max = MAX_VECTOR,
    .vector_align = 1,
};

INTERNAL ALWAYS_INLINE gsi_t apic_to_gsi(ioapic_entry_t *entry, arch_irq_pin_t pin)
{
    return pin + entry->gsi_base;
}

INTERNAL ALWAYS_INLINE arch_irq_pin_t apic_to_pin(ioapic_entry_t *entry, gsi_t gsi)
{
    return gsi - entry->gsi_base;
}

status_t apic_probe()
{
    if (local_apic_base == 0)
    {
        KERRNO_RETURN(KERRNO_NOT_INITIALIZED, "madt has not been initialize and parsed\n");
    }

    if (ioapic_count == 0)
    {
        KERRNO_RETURN(KERRNO_NOT_INITIALIZED, "madt has not been initialize and parsed\n");
    }

    return KERRNO_SUCCESS;
}

status_t apic_initialize()
{
    // enable local APIC, set spurious vector to 0xFF
    lapic_enable();

    for (uint8_t i = 0; i < ioapic_count; i++)
    {
        ioapic_entry_t *entry = ioapic_get_entry(i);
        // trace_debug(MODULE, "entry = %p\n", entry);
        trace_info(MODULE, "IOAPIC %u = {base: %p, gsi range: %u-%u, redir limit: %u}\n", i, entry->io_apic_base, entry->gsi_base, entry->gsi_end, entry->ioapic_max_redir);

        for (uint8_t irq_index = entry->gsi_base; irq_index < entry->ioapic_max_redir + 1; irq_index++)
        {
            iso_entry_t *iso_entry = &entry->redir_entries[irq_index - entry->gsi_base];
            gsi_t gsi = iso_entry->gsi;
            uint16_t flags = iso_entry->flags;
            uint8_t vector = iso_entry->vector;
            ioapic_set_entry(entry->ioapic_id, gsi, vector - IRQ_BASE, iso_entry->trigger, iso_entry->polarity, iso_entry->lapic_target);
            // trace_info(MODULE, "IRQ %u -> GSI %u vector 0x%x", iso_entry->pin, gsi, vector);
            ioapic_print_entry(i, irq_index);
        }
    }
    lapic_eoi();
    return KERRNO_SUCCESS;
}

status_t apic_irq_enable(irq_controller_t *c)
{
    return KERRNO_SUCCESS;
}

status_t apic_irq_disable(irq_controller_t *c)
{
    return KERRNO_SUCCESS;
}

status_t apic_irq_get_override(irq_controller_t *c, arch_irq_pin_t pin, irq_line_data_t *out)
{
    ioapic_entry_t *ioapic_entry = ioapic_get_entry((gsi_t)pin);
    gsi_t gsi = apic_to_gsi(ioapic_entry, pin);
    iso_entry_t *entry = &ioapic_entry->redir_entries[gsi];
    out->gsi = entry->gsi;
    out->irq = entry->irq;
    out->pin = entry->pin;
    out->polarity = entry->polarity;
    out->trigger = entry->trigger;
    out->vector = entry->vector;
    memcpy(&out->affinity, &entry->affinity, sizeof(cpumask_t));
    return KERRNO_SUCCESS;
}

status_t apic_irq_route(irq_controller_t *c, irq_line_data_t *line)
{
    ENTER_FUNC("%p, %p", c, line);
    trace_info(MODULE, "line->gsi = 0x%x\n", line->gsi);
    ioapic_entry_t *ioapic_entry = ioapic_get_entry(line->gsi);
    iso_entry_t *entry = &ioapic_entry->redir_entries[line->gsi];

    if (entry->dont_use)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_DONT_DO_THAT);
    }
    if (entry->locked)
    {
        if (entry->vector != line->vector || entry->pin != line->vector - IRQ_BASE)
        {
            trace_err(MODULE, "vector: 0x%x == 0x%x, gsi: %u == %u, pin: %u == %u\n",
                      entry->vector, line->vector, entry->gsi, line->gsi, entry->pin, line->vector - IRQ_BASE);
            KERRNO_RETURN_NO_PRINT(KERRNO_BAD_INDEX);
        }
    }
    entry->irq = line->irq;
    entry->vector = line->vector;
    // entry->lapic_target = cpu->arch_id;
    ioapic_set_entry(ioapic_entry->ioapic_id, line->gsi, line->vector - IRQ_BASE, line->trigger, line->polarity, 0 /* cpu->arch_id */);
    ioapic_print_entry(ioapic_entry->ioapic_id, line->gsi);
    // FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

status_t apic_irq_unroute(irq_controller_t *c, arch_irq_pin_t pin)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

status_t apic_irq_mask(irq_controller_t *c, gsi_t gsi)
{
    ioapic_mask(ioapic_get_id(gsi), gsi);
    return KERRNO_SUCCESS;
}

status_t apic_irq_unmask(irq_controller_t *c, gsi_t gsi)
{
    ioapic_unmask(ioapic_get_id(gsi), gsi);
    return KERRNO_SUCCESS;
}

bool apic_irq_is_masked(irq_controller_t *c, gsi_t gsi)
{
    return ioapic_is_mask(ioapic_get_id(gsi), gsi);
}

status_t apic_irq_alloc_pin(irq_controller_t *c, gsi_t allowed_gsis, arch_irq_pin_t *out_pin)
{
    ENTER_FUNC("%p, 0x%x, %p", c, allowed_gsis, out_pin);
    for (uint8_t i = 0; i < ioapic_count; i++)
    {
        ioapic_entry_t *entry = ioapic_get_entry(i);
        // trace_debug(MODULE, "entry = %p\n", entry);
        trace_info(MODULE, "IOAPIC %u = {base: %p, gsi range: %u-%u, redir limit: %u}\n", i, entry->io_apic_base, entry->gsi_base, entry->gsi_end, entry->ioapic_max_redir);

        for (gsi_t gsi = 0; gsi < entry->ioapic_max_redir; gsi++)
        {
            iso_entry_t *iso_entry = &entry->redir_entries[gsi];
            ioapic_print_entry(i, gsi);
            if (!(allowed_gsis & (1ull << gsi)))
            {
                continue;
            }

            if (iso_entry->dont_use)
            {
                continue;
            }

            if (iso_entry->irq != KERNEL_IRQ_NONE)
            {
                continue;
            }

            *out_pin = gsi;
            return KERRNO_SUCCESS;
        }
    }
    KERRNO_RETURN_NO_PRINT(KERRNO_IRQ_PIN_ALLOC_FAILED);
}

status_t apic_irq_free_pin(irq_controller_t *c, arch_irq_pin_t pin);

status_t apic_irq_set_affinity(irq_controller_t *c, arch_irq_pin_t pin, cpumask_t *affinity);

status_t apic_irq_set_type(irq_controller_t *c, arch_irq_pin_t pin, irq_trigger_t trigger, irq_polarity_t polarity);

status_t apic_irq_bind(irq_controller_t *c, gsi_t gsi, kernel_irq_t irq)
{
    ioapic_entry_t *entry = ioapic_get_entry(ioapic_get_id(gsi));
    iso_entry_t *iso_entry = &entry->redir_entries[gsi - entry->gsi_base];
    iso_entry->irq = irq;
    return KERRNO_SUCCESS;
}

status_t apic_irq_unbind(irq_controller_t *c, gsi_t gsi);

status_t apic_irq_to_gsi(irq_controller_t *c, kernel_irq_t irq, gsi_t *out_gsi)
{
    ENTER_FUNC("%p, %u, %p", c, irq, out_gsi);
    for (uint8_t i = 0; i < ioapic_count; i++)
    {
        ioapic_entry_t *entry = ioapic_get_entry(i);

        for (gsi_t gsi = 0; gsi < entry->ioapic_max_redir; gsi++)
        {
            iso_entry_t *iso_entry = &entry->redir_entries[gsi];
            if (iso_entry->irq == irq)
            {
                *out_gsi = iso_entry->gsi;
                return KERRNO_SUCCESS;
            }
        }
    }
    KERRNO_RETURN_NO_PRINT(KERRNO_UNSUCCESS);
}

status_t apic_irq_eoi(irq_controller_t *c, arch_irq_pin_t pin, interrupt_vector_t vector)
{
    lapic_eoi();
    return KERRNO_SUCCESS;
}

status_t apic_irq_is_spurious(irq_controller_t *c, interrupt_vector_t vector);

status_t apic_debug_print()
{
    ENTER_FUNC("", 0);
    for (uint8_t i = 0; i < ioapic_count; i++)
    {
        ioapic_entry_t *entry = ioapic_get_entry(i);
        trace_info(MODULE, "IOAPIC %u = {base: %p, gsi range: %u-%u, redir limit: %u}\n", i, entry->io_apic_base, entry->gsi_base, entry->gsi_end, entry->ioapic_max_redir);

        for (uint8_t irq_index = entry->gsi_base; irq_index < entry->ioapic_max_redir + 1; irq_index++)
        {
            iso_entry_t *iso_entry = &entry->redir_entries[irq_index - entry->gsi_base];
            gsi_t gsi = iso_entry->gsi;
            uint16_t flags = iso_entry->flags;
            uint8_t vector = iso_entry->vector;
            ioapic_print_entry(i, irq_index);
            // trace_info(MODULE, "IRQ %u -> GSI %u vector 0x%x", iso_entry->pin, gsi, vector);
        }
    }
    return KERRNO_SUCCESS;
}

static irq_controller_t apic_driver = {
    .name = "apic",
    .caps = &apic_controller_caps,

    .probe = apic_probe,
    .initialize = apic_initialize,

    .enable = apic_irq_enable,
    .disable = apic_irq_disable,

    // .get_pin_caps = apic_irq_get_pin_caps,

    .get_override = apic_irq_get_override,

    // .alloc_vector = apic_irq_alloc_vector,
    // .free_vector = apic_irq_free_vector,

    .route = apic_irq_route,
    .unroute = apic_irq_unroute,

    .mask = apic_irq_mask,
    .unmask = apic_irq_unmask,
    .is_masked = apic_irq_is_masked,

    .alloc_pin = apic_irq_alloc_pin,

    // .free_pin = apic_irq_free_pin,

    // .set_affinity = apic_irq_set_affinity,

    // .set_type = apic_irq_set_type,

    .bind = apic_irq_bind,
    // .unbind = apic_irq_unbind,

    .irq_to_gsi = apic_irq_to_gsi,

    .eoi = apic_irq_eoi,

    // .is_spurious = apic_irq_is_spurious,

    .debug = apic_debug_print,
};

REGISTER_CONTROLLER(apic_driver);

irq_controller_t *apic_get_driver()
{
    return &apic_driver;
}
