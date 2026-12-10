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

int irq_handler(intr_frame_t *regs)
{
    interrupt_vector_t vector = regs->interrupt;
    kernel_irq_t irq = regs->interrupt - IRQ_BASE;

    cpu_entry_t *entry = cpu_arch_get_current()->entry;

    irq_descriptor_t *desc;
    irq_desc_get_desc_from_vector(vector, &desc);
    irq_action_t *action;
    irq_arch_get_action(entry, desc->id, &action);

    if (irq_is_masked(irq))
    {
        irq_controller_send_eoi(current, action->irq_pin, action->vector);
        return KERRNO_SUCCESS;
    }

    status_t ret = action->handler(regs, action->ctx);
    if (ret != KERRNO_IRQ_HANDLED || ret == KERRNO_IRQ_UNHANDLED)
    {
        trace_err(MODULE, "Unhandled IRQ %d base was %u", irq, regs->interrupt);
        return KERRNO_SUCCESS;
    }

    irq_controller_send_eoi(current, action->irq_pin, action->vector);
    return KERRNO_SUCCESS;
}

status_t irq_register_controller(const irq_controller_t *controller)
{
    ENTER_FUNC("%p", controller);

    if (!controller->probe)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "%s doesn't have probe", controller->name);
    }

    if (!controller->initialize)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "%s doesn't have initialize", controller->name);
    }

    if (!current)
    {
        current = (irq_controller_t *)controller;
        return KERRNO_SUCCESS;
    }

    if (!controller->route || !controller->unroute || !controller->mask || !controller->unmask || !controller->is_masked || !controller->eoi)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "%s doesn't have right functions", controller->name);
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
        KERRNO_RETURN(KERRNO_NOT_ALLOWED, "%s failed probe", controller->name);
    }

    if (controller->initialize() != KERRNO_SUCCESS)
    {
        current = NULL;
        UNLOCK();
        KERRNO_RETURN(KERRNO_NOT_ALLOWED, "%s failed initialize", controller->name);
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
        KERRNO_RETURN(KERRNO_DEVICE_FULL);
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
    KERRNO_RETURN(KERRNO_DEVICE_FULL);
}

INTERNAL status_t irq_allocate_vector(cpu_entry_t *entry, irq_action_t *action, interrupt_vector_t *out_vector)
{
    if (FLAG_IS_SET(current->caps->flags, IRQC_CAP_PICKS_VECTOR))
    {
        return irq_controller_alloc_vector(current, action->irq_pin, action->affinity, out_vector);
    }
    return irq_arch_allocate_vector(entry, 0, out_vector);
}

status_t irq_release_reserved(kernel_irq_t irq, size_t count)
{
    for (kernel_irq_t i = irq; i < count; i++)
    {
        irq_descriptor_t *entry;
        status_t ret = irq_desc_get_desc(irq, &entry);
        KERRNO_CHECK_AND_RETURN(ret);
        FLAG_UNSET(entry->flags, HANDLER_RESERVED);
    }
    return KERRNO_SUCCESS;
}

void irq_print_descriptor(irq_descriptor_t *descriptor)
{
    trace_debug(MODULE, "desc @ %p = {}", descriptor);
    trace_debug(MODULE, "desc @ %p = {id: %u, flags 0x%x, is_reserved: %s}", descriptor, descriptor->id, descriptor->flags, descriptor->is_reserved BOOL_TO_STRING);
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

        if (entry->action)
        {
            if (count != r->count)
            {
                irq_release_reserved(first, count);
                count = r->count;
                first = (~0);
            }
            continue;
        }

        if (r->flags & ~entry->flags)
        {
            if (count != r->count)
            {
                irq_release_reserved(first, count);
                count = r->count;
                first = (~0);
            }
            continue;
        }

        irq_print_descriptor(entry);

        if (r->target != ANY_CPU)
        {
            cpu_t *cpu = cpu_arch_get(r->target);
            if (cpu->irq_actions[i])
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
            // trace_debug(MODULE, "handler[%u] @ %p = {state = 0x%x}", entry->vectors[r->target], handler, handler->state);
        }

        entry->is_reserved = 1;

        if (first == (~0))
        {
            first = i;
        }
        count--;

        if (count == 0)
        {
            break;
        }
    }
    *out = first;
    return KERRNO_SUCCESS;
}

status_t irq_request(kernel_irq_t irq, irq_source_t source, irq_handler_func_t handler, interrupt_flags_t irq_flags, const char *name, void *ctx)
{
    ENTER_FUNC("%u, %u, %p, 0x%x, %s, %p", irq, source, handler, irq_flags, name, ctx);
    if (irq == IRQ_NOT_CONNECTED)
    {
        KERRNO_RETURN(KERRNO_MEDIA_NOT_CONNECTED);
    }

    if ((FLAG_IS_SET(irq_flags, INT_FLAG_DEV_SHARE) && !ctx) || (FLAG_IS_SET(irq_flags, INT_FLAG_DEV_SHARE) && FLAG_IS_SET(irq_flags, INT_FLAG_NO_AUTO_ENABLE)))
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE);
    }

    LOCK();
    irq_descriptor_t *desc;
    status_t ret = irq_desc_get_desc(irq, &desc);
    if (!desc)
    {
        UNLOCK();
        KERRNO_RETURN(KERRNO_BAD_VALUE);
    }

    cpu_entry_t *entry;
    ret = irq_pick_free_cpu(&entry);
    if (ret)
    {
        UNLOCK();
        KERRNO_RETURN(KERRNO_DEVICE_FULL);
    }

    irq_action_t *action = kzmalloc(sizeof(irq_action_t));
    if (!action)
    {
        UNLOCK();
        KERRNO_RETURN(KERRNO_ALLOC_FAILED);
    }
    action->name = name;
    action->affinity = kzmalloc(sizeof(cpumask_t));
    SET_BIT(entry->logical_id, CPUMASK_BITS(action->affinity));
    action->flags = irq_flags;
    action->handler = handler;
    action->ctx = ctx;

    if (source == IRQ_SOURCE_IRQ)
    {
        ret = irq_controller_alloc_pin(current, (gsi_t)(~0), &action->irq_pin);
        if (ret)
        {
            UNLOCK();
            LOG_RETURN(ret);
        }

        action->gsi = irq_controller_to_gsi(current, action->irq_pin);
        if (!irq_controller_gsi_in_range(current, action->gsi))
        {
            irq_controller_free_pin(current, action->irq_pin);
            UNLOCK();
            KERRNO_RETURN(KERRNO_UNSUCCESS);
        }

        ret = irq_controller_bind(current, action->gsi, irq);
        if (ret)
        {
            irq_controller_free_pin(current, action->irq_pin);
            UNLOCK();
            LOG_RETURN(ret);
        }
    }
    else if (source == IRQ_SOURCE_GSI)
    {
        ret = irq_controller_irq_to_gsi(current, irq, &action->gsi);
        if (ret)
        {
            irq_controller_free_pin(current, action->irq_pin);
            UNLOCK();
            LOG_RETURN(ret);
        }

        if (!irq_controller_gsi_in_range(current, action->gsi))
        {
            irq_controller_unbind(current, action->gsi);
            irq_controller_free_pin(current, action->irq_pin);
            UNLOCK();
            KERRNO_RETURN(KERRNO_UNSUCCESS);
        }
        action->irq_pin = irq_controller_to_pin(current, action->gsi);
    }

    ret = irq_allocate_vector(entry, action, &action->vector);
    if (ret)
    {
        irq_controller_unbind(current, action->gsi);
        irq_controller_free_pin(current, action->irq_pin);
        UNLOCK();
        LOG_RETURN(ret);
    }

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
        irq_controller_unbind(current, action->gsi);
        irq_controller_free_pin(current, action->irq_pin);
        UNLOCK();
        LOG_RETURN(ret);
    }

    desc->action = action;

    if (FLAG_IS_SET(action->flags, INT_FLAG_NO_AUTO_ENABLE))
    {
        // TODO
    }

    ret = irq_arch_register(current, source, entry, desc);

    ret = ivt_set_handler(action->vector, irq_handler);

    UNLOCK();
    return KERRNO_SUCCESS;
}

status_t irq_register_handler(kernel_irq_t irq, irq_source_t source, irq_handler_func_t handler, void *ctx, irq_trigger_t trigger, irq_polarity_t polarity, cpu_logical_id_t target)
{
    ENTER_FUNC("0x%x, %u, %p, %p, %u, %u, 0x%x", irq, source, handler, ctx, trigger, polarity, target);

    status_t ret;

    irq_descriptor_t *descriptor;
    ret = irq_desc_get_desc(irq, &descriptor);
    if (FLAG_IS_SET(descriptor->flags, HANDLER_IN_USE))
    {
        irq_print_descriptor(descriptor);
        KERRNO_RETURN(KERRNO_ENTRY_IN_USE, "TODO");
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
            KERRNO_RETURN(KERRNO_DONT_DO_THAT, "TODO");
        }
    }

    FLAG_SET(descriptor->flags, HANDLER_IN_USE);
    // descriptor->polarity = polarity;
    // descriptor->trigger = trigger;

    // ret = irq_arch_register(current, descriptor);
    if (ret != KERRNO_SUCCESS)
    {
        KERRNO_RETURN(KERRNO_DEVICE_FULL);
    }

    // trace_debug(MODULE, "current @ %p, current->debug @ %p", current, current->debug);
    // current->debug();

    // trace_debug(MODULE, "target_cpu = %u", target_cpu);
    // trace_info(MODULE, "Registering IRQ handler (%p) on irq %u/vector %d in cpu%u", handler, irq, descriptor->vectors[target_cpu] + IRQ_BASE, target_cpu);

    // ret = ivt_set_handler(descriptor->vectors[target_cpu] + IRQ_BASE, irq_handler);

    if (ret != KERRNO_SUCCESS)
    {
        KERRNO_RETURN(KERRNO_PERMISSION_DENIED, "ivt entry already in use");
    }

    return KERRNO_SUCCESS;
}

status_t irq_unregister_handler(kernel_irq_t irq)
{

    return KERRNO_SUCCESS;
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
    current->send_eoi(irq);
    return KERRNO_SUCCESS;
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

status_t irq_pick_free_gsi(uint32_t allowed_pins, kernel_irq_t *irq_out, gsi_t *out)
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
    irq_pick_reg_t r = {
        .align = 1,
        .count = 1,
        .allowed = NULL,
        .source = IRQ_SOURCE_GSI,
        .target = ANY_CPU,
        .use_bit_mask = true,
        .use_range = false,
    };
    ret = irq_pick_core(&r, irq_out);
    KERRNO_CHECK_AND_RETURN(ret);

    ret = irq_controller_bind(current, *out, *irq_out);
    KERRNO_CHECK_AND_RETURN(ret);

    return ret;
}
