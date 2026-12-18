/*
 * File: irq.c
 * File Created: 16 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "irq/irq_desc.h"
#include "irq/irq.h"
#include "ivt/ivt.h"

#include "cpu/cpu.h"

#include "asm/cpu_arch.h"
#include "asm/irq_arch.h"

#include "asm/vectors_arch.h"

#include "resource/resource.h"

#include "string.h"
#include "memory.h"
#include "math.h"

#include "kerrno.h"
#include "panic.h"

#include <config.h>
#include <array.h>

#define MODULE    "irq"

#define LOCK_NAME irq
DEF_LOCK(LOCK_NAME);

irq_controller_t *current;

spinlock_t irq_lock;

void irq_debug()
{
    current->debug();
}

void irq_print_descriptor(irq_descriptor_t *descriptor);

int irq_handler(intr_frame_t *regs)
{
    ENTER_FUNC("%p", regs);
    interrupt_vector_t vector = regs->interrupt;

    cpu_entry_t *entry = cpu_arch_get_current()->entry;

    irq_descriptor_t *desc;
    irq_desc_get_desc_from_vector(vector, &desc);
    // irq_print_descriptor(desc);
    // irq_debug();
    irq_action_t *action;
    // trace_debug(MODULE, "action->handler = %p, desc->id = 0x%x", action->handler, desc->id);
    irq_arch_get_action(entry, desc->id, &action);
    // trace_debug(MODULE, "action->handler = %p", action->handler);
    kernel_irq_t irq = desc->id;

    if (irq_controller_is_masked(current, action->gsi))
    {
        irq_controller_send_eoi(current, action->irq_pin, action->vector);
        return KERRNO_SUCCESS;
    }

    // trace_debug(MODULE, "action->handler = %p", action->handler);
    status_t ret = action->handler(regs, irq, action->ctx);
    // trace_debug(MODULE, "action->handler = %p", action->handler);
    if (ret != KERRNO_IRQ_HANDLED)
    {
        trace_err(MODULE, "Unhandled IRQ %d base was %u\n", irq, regs->interrupt);
        return KERRNO_SUCCESS;
    }
    // trace_debug(MODULE, "action->handler = %p", action->handler);

    // irq_controller_send_eoi(current, action->irq_pin, action->vector);
    return KERRNO_SUCCESS;
}

status_t irq_register_controller(const irq_controller_t *controller)
{
    ENTER_FUNC("%p", controller);

    if (!controller->probe)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "%s doesn't have probe\n", controller->name);
    }

    if (!controller->initialize)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "%s doesn't have initialize\n", controller->name);
    }

    if (!current)
    {
        current = (irq_controller_t *)controller;
        return KERRNO_SUCCESS;
    }

    if (!controller->route || !controller->unroute || !controller->mask || !controller->unmask || !controller->is_masked || !controller->eoi)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "%s doesn't have right functions\n", controller->name);
    }

    irq_controller_caps_t *current_caps = current->caps;
    irq_controller_caps_t *new_caps = controller->caps;
    if (!FLAG_IS_SET(new_caps->flags, IRQC_CAP_TARGET_CPU))
    {
        return KERRNO_SUCCESS;
    }

    if (current_caps->pin_count != new_caps->pin_count)
    {
        size_t max_line = max(current_caps->pin_count, new_caps->pin_count);
        if (max_line == new_caps->pin_count)
        {
            current = (irq_controller_t *)controller;
        }
    }
    return KERRNO_SUCCESS;
}

status_t irq_initialize()
{
    ENTER_FUNC("");
    LOCK();

    CALL_INITCALL_FUNCTIONS(INITCALL_LVL_CONTROLLER);
    irq_controller_t *controller = (irq_controller_t *)current;
    if (controller->probe() != KERRNO_SUCCESS)
    {
        current = NULL;
        UNLOCK();
        KERRNO_RETURN(KERRNO_NOT_ALLOWED, "%s failed probe\n", controller->name);
    }

    if (controller->initialize() != KERRNO_SUCCESS)
    {
        current = NULL;
        UNLOCK();
        KERRNO_RETURN(KERRNO_NOT_ALLOWED, "%s failed initialize\n", controller->name);
    }

    irq_controller_enable(controller);

    irq_desc_init(controller);

    irq_arch_init(current);

    resource_dump(&irq_space.root);

    UNLOCK();
    return KERRNO_SUCCESS;
}

POSTCORE_INITCALL(irq_initialize);

status_t irq_pick_free_cpu(cpu_entry_t **out_cpu_entry)
{
    cpu_entry_t *entry = NULL;
    size_t cpu_count = cpu_get_count();

    // loop for all the CPUs to see which one has the lowest amount of IRQ's allocated.
    {
        uint32_t lowest_irq_count = UINT32_MAX;
        for (size_t i = 0; i < cpu_count; i++)
        {
            entry = cpu_get_entry(i);
            lowest_irq_count = min(entry->active_irq_count, lowest_irq_count);
            if (entry->active_irq_count == lowest_irq_count)
            {
                *out_cpu_entry = entry;
                break;
            }
        }
    }

    if (!*out_cpu_entry)
    {
        KERRNO_RETURN(KERRNO_DEVICE_FULL, "\n");
    }
    return KERRNO_SUCCESS;
}

status_t irq_get_free_cpu_vector(cpu_entry_t *entry, kernel_irq_t start_offset, interrupt_vector_t *out_vector)
{
    for (kernel_irq_t i = start_offset; i < MAX_IRQ_VECTORS; i++)
    {
        irq_action_t *action;
        status_t ret = irq_arch_get_action(entry, i, &action);
        KERRNO_CHECK_AND_RETURN(ret);
        if (!action)
        {
            *out_vector = i;
            return KERRNO_SUCCESS;
        }
    }
    KERRNO_RETURN(KERRNO_DEVICE_FULL, "\n");
}

INTERNAL status_t irq_allocate_vector(cpu_entry_t *entry, irq_action_t *action, interrupt_vector_t *out_vector)
{
    if (FLAG_IS_SET(current->caps->flags, IRQC_CAP_PICKS_VECTOR))
    {
        return irq_controller_alloc_vector(current, action->irq_pin, action->affinity, out_vector);
    }
    return irq_arch_allocate_vector(entry, 0, out_vector);
}

INTERNAL status_t irq_free_vector(cpu_entry_t *entry, interrupt_vector_t vector)
{
    if (FLAG_IS_SET(current->caps->flags, IRQC_CAP_PICKS_VECTOR))
    {
        return irq_controller_free_vector(current, vector);
    }
    return irq_arch_free_vector(entry, 0, vector);
}

status_t irq_release_irq(kernel_irq_t irq)
{
    irq_descriptor_t *entry;
    status_t ret = irq_desc_get_desc(irq, &entry);
    KERRNO_CHECK_AND_RETURN(ret);
    entry->is_reserved = 0;
    return KERRNO_SUCCESS;
}

status_t irq_release_reserved(kernel_irq_t irq, size_t count)
{
    for (kernel_irq_t i = irq; i < count; i++)
    {
        irq_release_irq(i);
    }
    return KERRNO_SUCCESS;
}

void irq_print_descriptor(irq_descriptor_t *descriptor)
{
    trace_debug(MODULE, "desc @ %p = {}\n", descriptor);
    trace_debug(MODULE, "desc @ %p = {id: %u, flags 0x%x, is_reserved: %s}\n", descriptor, descriptor->id, descriptor->flags, descriptor->is_reserved BOOL_TO_STRING);
}

status_t irq_pick_core(irq_pick_reg_t *r, kernel_irq_t *out)
{
    ENTER_FUNC("%p = {%p, {0x%x, 0x%x}, %u, 0x%x, %u, 0x%x}", r, r->allowed, r->range.first, r->range.last, r->count, r->align, r->source, r->target);
    kernel_irq_t i = 0;
    kernel_irq_t end = ARRAY_SIZE(irq_descriptors);
    kernel_irq_t first = (~0);
    size_t count = r->count;
    if (r->use_range)
    {
        i = r->range.first;
        end = r->range.last;
    }
    for (; i < end; i++)
    {
        if ((i % r->align) != 0)
        {
            if (count != r->count)
            {
                irq_release_reserved(first, count);
                count = r->count;
                first = (~0);
            }
            continue;
        }

        if (r->use_bit_mask)
        {
            if (r->allowed != NULL)
            {
                if (TEST_BIT(i, r->allowed->bits) == 0)
                {
                    // trace_debug(MODULE, "[%u] = %x, %u != %u", i, TEST_BIT(i, r->allowed->bits), count, r->count);
                    if (count != r->count)
                    {
                        irq_release_reserved(first, count);
                        count = r->count;
                        first = (~0);
                    }
                    continue;
                }
            }
        }
        irq_descriptor_t *entry;
        status_t ret = irq_desc_get_desc(i, &entry);
        KERRNO_CHECK_AND_RETURN(ret);

        if (entry->is_reserved)
        {
            if (count != r->count)
            {
                irq_release_reserved(first, count);
                count = r->count;
                first = (~0);
            }
            continue;
        }

        // irq_print_descriptor(entry);

        entry->is_reserved = 1;

        if (first == (~0))
        {
            first = i;
        }
        count--;
        // trace_debug(MODULE, "count = %u\n", count);

        if (count == 0)
        {
            break;
        }
    }
    *out = first;
    return KERRNO_SUCCESS;
}

status_t irq_request_msi(irq_range_t range, size_t count, irq_handler_func_t handler, interrupt_flags_t irq_flags, const char *name, void *ctx)
{
    LOCK();
    kernel_irq_t irq;
    irq_pick_reg_t pick = {
        .count = count,
        .source = IRQ_SOURCE_MSI,
        .align = 1,
        .flags = irq_flags,
        .use_range = 1,
        .range = range,
        .target = ANY_CPU,
    };
    status_t ret = irq_pick_core(&pick, &irq);
    if (ret)
    {
        UNLOCK();
        KERRNO_RETURN(KERRNO_IRQ_DECS_ALLOC_FAILED, "\n");
    }

    irq_descriptor_t *desc;
    ret = irq_desc_get_desc(irq, &desc);
    if (!desc)
    {
        UNLOCK();
        ret = KERRNO_BAD_VALUE;
        goto free_irq;
    }

    cpu_entry_t *entry;
    ret = irq_pick_free_cpu(&entry);
    if (ret)
    {
        UNLOCK();
        ret = KERRNO_DEVICE_FULL;
        goto free_irq;
    }

    irq_action_t *action = kzmalloc(sizeof(irq_action_t));
    if (!action)
    {
        UNLOCK();
        ret = KERRNO_ALLOC_FAILED;
        goto free_irq;
    }
    action->name = name;
    action->affinity = kzmalloc(sizeof(cpumask_t));
    SET_BIT(entry->logical_id, CPUMASK_BITS(action->affinity));
    action->flags = irq_flags;
    action->handler = handler;
    action->ctx = ctx;

    ret = irq_allocate_vector(entry, action, &action->vector);
    if (ret)
    {
        UNLOCK();
        goto free_action;
    }

    desc->vector = action->vector;
    desc->id = irq;
    desc->controller = current;
    desc->flags = irq_flags;
    desc->action = action;

    ret = irq_arch_register(current, IRQ_SOURCE_MSI, entry, desc);
    if (ret)
    {
        UNLOCK();
        goto free_vector;
    }

    ret = ivt_set_handler(action->vector, irq_handler);

    UNLOCK();
    return KERRNO_SUCCESS;

free_vector:
    irq_free_vector(entry, action->vector);
free_action:
    kfree(action);
free_irq:
    irq_release_irq(irq);

    return ret;
}

status_t irq_request(gsi_t gsi, irq_source_t source, irq_handler_func_t handler, interrupt_flags_t irq_flags, const char *name, void *ctx, kernel_irq_t *out_irq)
{
    ENTER_FUNC("%u, %u, %p, 0x%x, %s, %p, %p", gsi, source, handler, irq_flags, name, ctx, out_irq);

    if ((FLAG_IS_SET(irq_flags, INT_FLAG_DEV_SHARE) && !ctx) || (FLAG_IS_SET(irq_flags, INT_FLAG_DEV_SHARE) && FLAG_IS_SET(irq_flags, INT_FLAG_NO_AUTO_ENABLE)))
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "\n");
    }

    LOCK();
    kernel_irq_t irq;
    irq_pick_reg_t pick = {
        .count = 1,
        .allowed = NULL,
        .target = ANY_CPU,
        .source = source,
        .align = 1,
        .flags = irq_flags,
        .use_bit_mask = 1,
    };
    status_t ret = irq_pick_core(&pick, &irq);
    if (ret)
    {
        UNLOCK();
        ret = KERRNO_IRQ_DECS_ALLOC_FAILED;
        goto free_irq;
    }

    irq_descriptor_t *desc;
    ret = irq_desc_get_desc(irq, &desc);
    if (!desc)
    {
        UNLOCK();
        ret = KERRNO_BAD_VALUE;
        goto free_irq;
    }

    cpu_entry_t *entry;
    ret = irq_pick_free_cpu(&entry);
    if (ret)
    {
        UNLOCK();
        ret = KERRNO_DEVICE_FULL;
        goto free_irq;
    }

    irq_action_t *action = kzmalloc(sizeof(irq_action_t));
    if (!action)
    {
        UNLOCK();
        ret = KERRNO_ALLOC_FAILED;
        goto free_irq;
    }
    action->name = name;
    action->affinity = kzmalloc(sizeof(cpumask_t));
    SET_BIT(entry->logical_id, CPUMASK_BITS(action->affinity));
    action->flags = irq_flags;
    action->handler = handler;
    action->ctx = ctx;
    action->gsi = gsi;
    if (!irq_controller_gsi_in_range(current, action->gsi))
    {
        UNLOCK();
        ret = KERRNO_BAD_INDEX;
        goto free_action;
    }
    action->irq_pin = irq_controller_to_pin(current, action->gsi);

    ret = irq_controller_bind(current, action->gsi, irq);
    if (ret)
    {
        UNLOCK();
        ret = KERRNO_IRQ_BIND_FAILED;
        goto free_action;
    }

    ret = irq_allocate_vector(entry, action, &action->vector);
    if (ret)
    {
        UNLOCK();
        goto irq_unbind;
    }

    desc->id = irq;
    desc->vector = action->vector;
    desc->controller = current;
    desc->flags = irq_flags;
    desc->action = action;

    if (source == IRQ_SOURCE_IRQ || source == IRQ_SOURCE_GSI)
    {
        irq_line_data_t line_data = {
            .gsi = action->gsi,
            .irq = irq,
            .pin = action->irq_pin,
            .vector = action->vector,
            .polarity = 0,
            .trigger = 0,
        };
        if (FLAG_GET(irq_flags, INT_FLAG_LOW))
        {
            line_data.polarity = IRQ_POLARITY_LOW;
        }
        if (FLAG_GET(irq_flags, INT_FLAG_LEVEL))
        {
            line_data.trigger = IRQ_TRIGGER_LEVEL;
        }
        memcpy(&line_data.affinity, &action->affinity, sizeof(cpumask_t));
        ret = irq_controller_route(current, &line_data);
        if (ret)
        {
            UNLOCK();
            goto free_vector;
        }
    }

    ret = irq_arch_register(current, source, entry, desc);

    ret = ivt_set_handler(action->vector, irq_handler);

    if (!FLAG_GET(action->flags, INT_FLAG_NO_AUTO_ENABLE))
    {
        irq_controller_unmask(current, action->gsi);
    }

    if (out_irq)
    {
        *out_irq = irq;
    }
    // current->debug();

    UNLOCK();
    return KERRNO_SUCCESS;

free_vector:
    irq_free_vector(entry, action->vector);
irq_unbind:
    irq_controller_unbind(current, action->gsi);
free_action:
    kfree(action);
free_irq:
    irq_release_irq(irq);

    return ret;
}

status_t irq_register_handler(kernel_irq_t irq, irq_source_t source, irq_handler_func_t handler, void *ctx, irq_trigger_t trigger, irq_polarity_t polarity, cpu_logical_id_t target)
{
    ENTER_FUNC("0x%x, %u, %p, %p, %u, %u, 0x%x", irq, source, handler, ctx, trigger, polarity, target);

    status_t ret;

    irq_descriptor_t *descriptor;
    ret = irq_desc_get_desc(irq, &descriptor);
    if (FLAG_IS_SET(descriptor->flags, HANDLER_IN_USE))
    {
        // irq_print_descriptor(descriptor);
        KERRNO_RETURN(KERRNO_ENTRY_IN_USE, "TODO\n");
    }
    descriptor->id = irq;

    // cpu_logical_id_t target_cpu;

    if (source == IRQ_SOURCE_MSI)
    {
        FLAG_SET(descriptor->flags, HANDLER_MSI);
    }
    else if (source == IRQ_SOURCE_IRQ)
    {
        gsi_t gsi = current->pick_free_pin(~0);
        ret = current->bind(current, gsi, irq);
        if (ret != KERRNO_SUCCESS)
        {
            KERRNO_RETURN(KERRNO_DONT_DO_THAT, "TODO\n");
        }
    }

    FLAG_SET(descriptor->flags, HANDLER_IN_USE);
    // descriptor->polarity = polarity;
    // descriptor->trigger = trigger;

    // ret = irq_arch_register(current, descriptor);
    if (ret != KERRNO_SUCCESS)
    {
        KERRNO_RETURN(KERRNO_DEVICE_FULL, "\n");
    }

    // trace_debug(MODULE, "current @ %p, current->debug @ %p", current, current->debug);
    // current->debug();

    // trace_debug(MODULE, "target_cpu = %u", target_cpu);
    // trace_info(MODULE, "Registering IRQ handler (%p) on irq %u/vector %d in cpu%u", handler, irq, descriptor->vectors[target_cpu] + IRQ_BASE, target_cpu);

    // ret = ivt_set_handler(descriptor->vectors[target_cpu] + IRQ_BASE, irq_handler);

    if (ret != KERRNO_SUCCESS)
    {
        KERRNO_RETURN(KERRNO_PERMISSION_DENIED, "ivt entry already in use\n");
    }

    return KERRNO_SUCCESS;
}

status_t irq_unregister_handler(kernel_irq_t irq)
{

    return KERRNO_SUCCESS;
}

status_t irq_disable(kernel_irq_t irq)
{
    status_t ret;

    irq_descriptor_t *descriptor;
    ret = irq_desc_get_desc(irq, &descriptor);
    if (descriptor->is_reserved)
    {
        descriptor->is_disabled = 1;
        if (descriptor->action)
        {
            irq_controller_mask(current, descriptor->action->gsi);
        }
    }
    return ret;
}

status_t irq_enable(kernel_irq_t irq)
{
    status_t ret;
    irq_descriptor_t *descriptor;
    ret = irq_desc_get_desc(irq, &descriptor);
    if (descriptor->is_reserved)
    {
        descriptor->is_disabled = 0;
        if (descriptor->action)
        {
            irq_controller_unmask(current, descriptor->action->gsi);
        }
    }
    return ret;
}

status_t irq_mask(kernel_irq_t irq)
{
    gsi_t gsi;
    irq_controller_irq_to_gsi(current, irq, &gsi);
    irq_controller_mask(current, gsi);
    return KERRNO_SUCCESS;
}

status_t irq_unmask(kernel_irq_t irq)
{
    gsi_t gsi;
    irq_controller_irq_to_gsi(current, irq, &gsi);
    irq_controller_unmask(current, gsi);
    return KERRNO_SUCCESS;
}

bool irq_is_masked(kernel_irq_t irq)
{
    gsi_t gsi;
    irq_controller_irq_to_gsi(current, irq, &gsi);
    return irq_controller_is_masked(current, gsi);
}

status_t irq_eoi(kernel_irq_t irq)
{
    status_t ret;
    irq_descriptor_t *descriptor;
    ret = irq_desc_get_desc(irq, &descriptor);
    gsi_t gsi;
    ret = irq_controller_irq_to_gsi(current, irq, &gsi);

    ret = irq_controller_send_eoi(current, gsi, descriptor->vector);
    return ret;
}

status_t irq_pick_free_entry(irq_mask_t *allowed_mask, irq_source_t source, cpu_logical_id_t target, kernel_irq_t *out)
{
    ENTER_FUNC("%p, %u, 0x%x, %p", allowed_mask, source, target, out);
    irq_pick_reg_t r = {
        .align = 1,
        .count = 1,
        .allowed = allowed_mask,
        .range = {
            .first = 0,
            .last = (~0)},
        .source = source,
        .target = target,
        .use_bit_mask = true,
        .use_range = false,
    };
    return irq_pick_core(&r, out);
}

status_t irq_pick_free_range_size(irq_range_t range, size_t count, irq_source_t source, cpu_logical_id_t target, kernel_irq_t *out)
{
    irq_pick_reg_t r = {
        .align = 1,
        .count = count,
        .range = range,
        .source = source,
        .target = target,
        .use_bit_mask = false,
        .use_range = true,
    };
    return irq_pick_core(&r, out);
}

status_t irq_pick_free_gsi(uint32_t allowed_pins, gsi_t *out)
{
    ENTER_FUNC("0x%x, %p", allowed_pins, out);
    arch_irq_pin_t pin;
    status_t ret = irq_controller_alloc_pin(current, allowed_pins, &pin);
    KERRNO_CHECK_AND_RETURN(ret);
    *out = irq_controller_to_gsi(current, pin);
    if (!irq_controller_gsi_in_range(current, *out))
    {
        return KERRNO_UNSUCCESS;
    }
    return ret;
}
