/*
 * File: irq.c
 * File Created: 16 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "asm/irq_arch.h"
#include "asm/cpu_arch.h"
#include "asm/msi_arch.h"
#include "asm/smp_arch.h"

#include "kernel/irq/irq.h"
#include "kernel/cpu/cpu.h"
#include "kernel/acpi/apic/apic.h"

#include "drivers/pci/msi/msi.h"

#include "resource/resource.h"

#include "ivt/ivt.h"
#include "irq/irq.h"

#include "init.h"

#include "kerrno.h"
#include "memory.h"

#include "math.h"

#include <array.h>
#include <defs.h>

#define MODULE "x86-irq"

void irq_arch_enable()
{
    inline_asm("sti");
}

void irq_arch_disable()
{
    inline_asm("cli");
}

void irq_save(reg_t *irq)
{
#ifdef __x86_64__
    inline_asm(
        "pushfq\n\t"
        "pop %0" : "=m"(irq) : : "memory");
#else
    inline_asm(
        "pushfd\n\t"
        "pop %0" : "=r"((uintptr_t)irq) : : "memory");
#endif
}

void irq_restore(reg_t irq)
{
#ifdef __x86_64__
    inline_asm(
        "push %0\n\t"
        "popfq" : : "r"(irq) : "memory");
#else
    inline_asm(
        "push %0\n\t"
        "popfd" : : "r"(irq) : "memory");
#endif
}

void irq_arch_breakpoint()
{
    inline_asm("int3");
}

status_t irq_arch_init(const irq_controller_t *controller)
{
    ENTER_FUNC("");

    resource_t *irqs = resource_create();
    resource_request(&irq_space.root, irqs, controller->caps->vector_min, controller->caps->vector_max, "Kernel IRQ", RES_TYPE_RAM, RES_FLAG_NONE);

    return KERRNO_SUCCESS;
}

INTERNAL status_t irq_get_action(cpu_t *cpu, interrupt_vector_t vector, irq_action_t **out)
{
    *out = cpu->irq_actions[vector];
    return KERRNO_SUCCESS;
}

status_t irq_arch_get_action(cpu_entry_t *entry, kernel_irq_t irq, irq_action_t **out_action)
{
    interrupt_vector_t vector = irq;
    return irq_get_action(entry->cpu, vector, out_action);
}

/// @brief
/// @param entry
/// @param offset
/// @param out_vector
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_IRQ_VECTOR_ALLOC_FAILED: If the allocation failed.
/// @retval KERRNO_DEVICE_FULL: If the given CPU doesn't have any empty entries.
status_t irq_arch_allocate_vector(cpu_entry_t *entry, interrupt_vector_t offset, interrupt_vector_t *out_vector)
{
    if (entry->active_irq_count == MAX_IRQ_VECTORS)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_DEVICE_FULL);
    }
    cpu_t *cpu = entry->cpu;
    spinlock_acquire(&cpu->irq_action_lock);
    for (interrupt_vector_t v = offset; v < MAX_IRQ_VECTORS; v++)
    {
        if (!cpu->irq_actions[v])
        {
            *out_vector = v + IRQ_BASE;
            spinlock_release(&cpu->irq_action_lock);
            return KERRNO_SUCCESS;
        }
    }
    spinlock_release(&cpu->irq_action_lock);
    KERRNO_RETURN_NO_PRINT(KERRNO_IRQ_VECTOR_ALLOC_FAILED);
}

status_t irq_arch_free_vector(cpu_entry_t *entry, interrupt_vector_t offset, interrupt_vector_t vector)
{
    cpu_t *cpu = entry->cpu;
    spinlock_acquire(&cpu->irq_action_lock);

    // TODO:

    spinlock_release(&cpu->irq_action_lock);
    return KERRNO_SUCCESS;
}

/// @brief
/// @param target
/// @param offset
/// @param vector_out
/// @param entry_out
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_IRQ_ALLOC_FAILED: If the allocation failed.
/// @retval KERRNO_DEVICE_FULL: If the given CPU doesn't have any empty entries.
INTERNAL status_t irq_arch_get_vector(cpu_logical_id_t target, interrupt_vector_t offset, interrupt_vector_t *vector_out, cpu_entry_t **entry_out)
{
    /* cpu_entry_t *entry = NULL;
    size_t cpu_count = cpu_get_count();

    // loop for all the CPUs to see which one has the lowest amount of IRQ's allocated.
    if (target == ANY_CPU)
    {
        uint32_t lowest_irq_count = UINT32_MAX;
        for (size_t i = 0; i < cpu_count; i++)
        {
            entry = cpu_get_entry(i);
            lowest_irq_count = min(entry->cpu->irq_count, lowest_irq_count);
            if (entry->cpu->irq_count == lowest_irq_count)
            {
                target = entry->logical_id;
            }
        }
    }

    // TODO make core specific IDT's
    entry = cpu_get_entry(0);
    cpu_t *cpu = entry->cpu;

    interrupt_vector_t vector;
    status_t ret = irq_arch_allocate_vector(cpu, offset, &vector);
    if (ret)
    {
        for (size_t i = 0; i < cpu_count; i++)
        {
            entry = cpu_get_entry(i);
            cpu = entry->cpu;
            ret = irq_arch_allocate_vector(cpu, offset, &vector);
            if (ret)
            {
                KERRNO_RETURN_NO_PRINT(KERRNO_IRQ_ALLOC_FAILED);
            }
        }
    }
    if (ret)
    {
        KERRNO_RETURN(KERRNO_DEVICE_FULL, "didn't find a free cpu handler\n");
    }
    *vector_out = vector;
    *entry_out = entry; */
    return KERRNO_SUCCESS;
}

status_t irq_arch_register(irq_controller_t *current, irq_source_t source, cpu_entry_t *entry, irq_descriptor_t *desc)
{
    cpu_t *cpu = entry->cpu;

    spinlock_acquire(&cpu->irq_action_lock);
    irq_action_t *action = desc->action;

    uint8_t handler_index = desc->id;

    cpu->irq_actions[handler_index] = action;
    entry->active_irq_count++;

    if (source == IRQ_SOURCE_MSI)
    {
        irq_trigger_t trigger;
        irq_polarity_t polarity;
        if (FLAG_GET(action->flags, INT_FLAG_LOW))
        {
            polarity = IRQ_POLARITY_LOW;
        }
        if (FLAG_GET(action->flags, INT_FLAG_LEVEL))
        {
            trigger = IRQ_TRIGGER_LEVEL;
        }
        msi_disable(action->ctx);
        status_t ret = msi_arch_set_vector(action->ctx, action->vector, entry->logical_id, trigger, polarity);
        if (ret)
        {
            spinlock_release(&cpu->irq_action_lock);
            KERRNO_RETURN_NO_PRINT(KERRNO_UNSUCCESS);
        }
    }

    spinlock_release(&cpu->irq_action_lock);
    return KERRNO_SUCCESS;
}

irq_action_t *irq_arch_get_handler(interrupt_vector_t vector)
{
    cpu_t *entry = cpu_arch_get_current();
    return entry->irq_actions[vector];
}

