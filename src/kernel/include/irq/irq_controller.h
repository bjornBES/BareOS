/*
 * File: irq_controller.h
 * File Created: 05 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 05 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "irq_controller_types.h"

#include "interrupt/interrupt_flags.h"

#include <types.h>

status_t irq_controller_enable(irq_controller_t *c);
status_t irq_controller_disable(irq_controller_t *c);
status_t irq_controller_get_pin_caps(irq_controller_t *c, arch_irq_pin_t pin, irq_pin_caps_t *out);
status_t irq_controller_get_override(irq_controller_t *c, arch_irq_pin_t pin, irq_line_data_t *out);
status_t irq_controller_alloc_vector(irq_controller_t *c, arch_irq_pin_t pin, cpumask_t *cpu_mask, interrupt_vector_t *out_vector);
status_t irq_controller_free_vector(irq_controller_t *c, interrupt_vector_t vector);
status_t irq_controller_route(irq_controller_t *c, irq_line_data_t *line);
status_t irq_controller_unroute(irq_controller_t *c, arch_irq_pin_t pin);
status_t irq_controller_mask(irq_controller_t *c, gsi_t gsi);
status_t irq_controller_unmask(irq_controller_t *c, gsi_t gsi);
status_t irq_controller_is_masked(irq_controller_t *c, gsi_t gsi);
status_t irq_controller_alloc_pin(irq_controller_t *c, gsi_t allowed_gsis, arch_irq_pin_t *out_pin);
status_t irq_controller_free_pin(irq_controller_t *c, arch_irq_pin_t pin);
status_t irq_controller_set_affinity(irq_controller_t *c, arch_irq_pin_t pin, cpumask_t affinity);
status_t irq_controller_set_type(irq_controller_t *c, arch_irq_pin_t pin, irq_trigger_t trigger, irq_polarity_t polarity);
status_t irq_controller_bind(irq_controller_t *c, gsi_t gsi, kernel_irq_t irq);
status_t irq_controller_unbind(irq_controller_t *c, gsi_t gsi);
status_t irq_controller_irq_to_gsi(irq_controller_t *c, kernel_irq_t irq, gsi_t *out_gsi);
status_t irq_controller_send_eoi(irq_controller_t *c, arch_irq_pin_t pin, interrupt_vector_t vector);
status_t irq_controller_is_spurious(irq_controller_t *c, interrupt_vector_t vector);

/// @brief 
/// @param[in] c 
/// @param[in] gsi 
/// @retval true if the gsi is within the controllers range
/// @retval false if the gsi is not within the controllers range
static ALWAYS_INLINE bool irq_controller_gsi_in_range(irq_controller_t *c, gsi_t gsi)
{
    return c->caps->gsi_base <= gsi && gsi < c->caps->gsi_base + c->caps->pin_count;
}

/// @brief 
/// @param[in] c 
/// @param[in] pin 
/// @return The resulting gsi
/// @post call irq_controller_gsi_in_range to check if the resulting gsi falls within the range
static ALWAYS_INLINE gsi_t irq_controller_to_gsi(irq_controller_t *c, arch_irq_pin_t pin)
{
    return pin + c->caps->gsi_base;
}

/// @brief 
/// @param[in] c 
/// @param[in] gsi 
/// @return The resulting pin
/// @pre call irq_controller_gsi_in_range to check if gsi falls within the range
static ALWAYS_INLINE arch_irq_pin_t irq_controller_to_pin(irq_controller_t *c, gsi_t gsi)
{
    return gsi - c->caps->gsi_base;
}
