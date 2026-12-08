/*
 * File: irq_controller.c
 * File Created: 30 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 30 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include "irq/irq_controller_types.h"
#include "irq/irq_controller.h"

#include "kerrno.h"

#include <types.h>

#define MODULE "irq-controller"

status_t irq_controller_alloc_vector(irq_controller_t *c, arch_irq_pin_t pin, cpumask_t *cpu_mask, interrupt_vector_t *out_vector)
{
    return c->alloc_vector(c, pin, cpu_mask, out_vector);
}
status_t irq_controller_free_vector(irq_controller_t *c, interrupt_vector_t vector)
{
    return c->free_vector(c, vector);
}
status_t irq_controller_route(irq_controller_t *c, irq_line_data_t *line)
{
    return c->route(c, line);
}
status_t irq_controller_unroute(irq_controller_t *c, arch_irq_pin_t pin)
{
    return c->unroute(c, pin);
}
status_t irq_controller_mask(irq_controller_t *c, gsi_t gsi)
{
    return c->mask(c, gsi);
}
status_t irq_controller_unmask(irq_controller_t *c, gsi_t gsi)
{
    return c->unmask(c, gsi);
}
status_t irq_controller_is_masked(irq_controller_t *c, gsi_t gsi)
{
    return c->is_masked(c, gsi);
}

status_t irq_controller_enable(irq_controller_t *c)
{
    if (c->enable)
    {
        return c->enable(c);
    }
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_disable(irq_controller_t *c)
{
    if (c->disable)
    {
        return c->disable(c);
    }
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_get_pin_caps(irq_controller_t *c, arch_irq_pin_t pin, irq_pin_caps_t *out)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_get_override(irq_controller_t *c, arch_irq_pin_t pin, irq_line_data_t *out)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_alloc_pin(irq_controller_t *c, gsi_t allowed_gsis, arch_irq_pin_t *out_pin)
{
    if (c->alloc_pin)
    {
        return c->alloc_pin(c, allowed_gsis, out_pin);
    }
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_free_pin(irq_controller_t *c, arch_irq_pin_t pin)
{
    if (c->free_pin)
    {
        return c->free_pin(c, pin);
    }
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_set_affinity(irq_controller_t *c, arch_irq_pin_t pin, cpumask_t affinity)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_set_type(irq_controller_t *c, arch_irq_pin_t pin, irq_trigger_t trigger, irq_polarity_t polarity)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_bind(irq_controller_t *c, gsi_t gsi, kernel_irq_t irq)
{
    if (c->bind)
    {
        return c->bind(c, gsi, irq);
    }
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_unbind(irq_controller_t *c, gsi_t gsi)
{
    if (c->unbind)
    {
        return c->unbind(c, gsi);
    }
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_irq_to_gsi(irq_controller_t *c, kernel_irq_t irq, gsi_t *out_gsi)
{
    if (c->irq_to_gsi)
    {
        return c->irq_to_gsi(c, irq, out_gsi);
    }
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_send_eoi(irq_controller_t *c, arch_irq_pin_t pin, interrupt_vector_t vector)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}
status_t irq_controller_is_spurious(irq_controller_t *c, interrupt_vector_t vector)
{
    FUNC_NOT_IMPLEMENTED(); 
    return KERRNO_SUCCESS;
}
