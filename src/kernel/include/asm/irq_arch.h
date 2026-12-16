/*
 * File: irq_arch.h
 * File Created: 16 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once
#include "type_arch.h"

#include "kernel/irq/irq_defs.h"

#include "asm/cput_arch.h"

#include "irq/irq_desc_types.h"
#include "irq/irqt.h"

#include <types.h>


void irq_arch_enable();
void irq_arch_disable();

status_t irq_arch_init(const irq_controller_t *controller);

/// @brief
/// @param entry
/// @param offset
/// @param out_vector
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_IRQ_VECTOR_ALLOC_FAILED: If the allocation failed.
/// @retval KERRNO_DEVICE_FULL: If the given CPU doesn't have any empty entries.
status_t irq_arch_allocate_vector(cpu_entry_t *entry, interrupt_vector_t start_vector, interrupt_vector_t *out_vector);

/// @brief 
/// @param[in] entry 
/// @param[in] offset 
/// @param[in] vector 
/// @return 
status_t irq_arch_free_vector(cpu_entry_t *entry, interrupt_vector_t offset, interrupt_vector_t vector);

/// @brief Will get the action on the given cpu entry.
/// @param entry The generic cpu entry.
/// @param irq The index into the action table.
/// @param out_action The action itself.
/// @return KERRNO_SUCCESS on successes or an kerrno number.
status_t irq_arch_get_action(cpu_entry_t *entry, kernel_irq_t irq, irq_action_t **out_action);

/// @brief 
/// @param desc 
/// @param current 
/// @param source 
/// @param handler 
/// @param ctx 
/// @param trigger 
/// @param polarity 
/// @param target 
/// @param out_target 
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_IRQ_ALLOC_FAILED: If the allocation failed.
/// @retval KERRNO_DEVICE_FULL: If the given CPU doesn't have any empty entries.
status_t irq_arch_register(irq_controller_t *current, irq_source_t source, cpu_entry_t *entry, irq_descriptor_t *desc);
irq_action_t *irq_arch_get_handler(interrupt_vector_t vector);

void irq_arch_breakpoint();
