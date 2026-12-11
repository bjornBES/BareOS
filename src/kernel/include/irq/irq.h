/*
 * File: irq.h
 * File Created: 16 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "irqt.h"
#include "asm/irq_arch.h"

#include "drivers/platform/platform_dev.h"

#include <types.h>

status_t irq_initialize();
status_t irq_register_controller(const irq_controller_t *controller);

#define REGISTER_CONTROLLER(__controller)                \
    static status_t __init __controller##_register()     \
    {                                                    \
        return irq_register_controller(&(__controller)); \
    }                                                    \
    IRQ_CONTROLLER_INITCALL(__controller##_register)

#define ANY_GSI (~0)
#define IRQ_NOT_CONNECTED (1u << 31)

/// @brief
/// @param irq
/// @param source
/// @param handler
/// @param ctx
/// @param trigger
/// @param polarity
/// @param target
/// @return KERRNO_SUCCESS on successes or an kerrno number
/// @retval KERRNO_ENTRY_IN_USE: If the entry is already in use
status_t irq_register_handler(kernel_irq_t irq, irq_source_t source, irq_handler_func_t handler, void *ctx, irq_trigger_t trigger, irq_polarity_t polarity, cpu_logical_id_t target);
status_t irq_unregister_handler(kernel_irq_t irq);

status_t irq_request_msi(irq_range_t range, size_t count, irq_handler_func_t handler, interrupt_flags_t irq_flags, const char *name, void *ctx);
status_t irq_request(gsi_t gsi, irq_source_t source, irq_handler_func_t handler, interrupt_flags_t irq_flags, const char *name, void *ctx, kernel_irq_t *out_irq);

/// @brief Will find the least busy cpu
/// @param[out] out_cpu_entry The output
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_DEVICE_FULL: if all cpu's doesn't have any empty entries.
status_t irq_pick_free_cpu(cpu_entry_t **out_cpu_entry);

/// @brief
/// @param[in] entry
/// @param[in] start_offset
/// @param[out] out_vector
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_DEVICE_FULL: if the given cpu doesn't have any empty entries.
status_t irq_get_free_cpu_vector(cpu_entry_t *entry, kernel_irq_t start_offset, interrupt_vector_t *out_vector);

status_t irq_disable(kernel_irq_t irq);
status_t irq_enable(kernel_irq_t irq);

status_t irq_mask(kernel_irq_t irq);
status_t irq_unmask(kernel_irq_t irq);
bool irq_is_masked(kernel_irq_t irq);

status_t irq_eoi(kernel_irq_t irq);

status_t irq_pick_core(irq_pick_reg_t *r, kernel_irq_t *out);

status_t irq_pick_free_gsi(uint32_t allowed_pins, gsi_t *out);
status_t irq_pick_free_entry(irq_mask_t *mask, irq_source_t source, cpu_logical_id_t target, kernel_irq_t *out);
status_t irq_pick_free_range_size(irq_range_t range, size_t count, irq_source_t source, cpu_logical_id_t target, kernel_irq_t *out);

static ALWAYS_INLINE status_t irq_pick_one(kernel_irq_t irq, irq_source_t source, cpu_logical_id_t target, kernel_irq_t *out)
{
    irq_mask_t mask = {0};
    SET_BIT(irq, mask.bits);
    return irq_pick_free_entry(&mask, source, target, out);
}

void irq_debug();
