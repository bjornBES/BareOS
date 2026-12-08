/*
 * File: irq_desc.h
 * File Created: 30 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 30 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "irq_desc_types.h"
#include "irq_controller_types.h"
#include "asm/vectors_arch.h"

extern irq_descriptor_t *irq_descriptors[MAX_IRQ_VECTORS];

status_t irq_desc_init(irq_controller_t *controller);

/// @brief 
/// @param[in] irq 
/// @param[out] out_desc 
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_BAD_INDEX: If irq is grater or equals to the size of irq_descriptors.
status_t irq_desc_get_desc(kernel_irq_t irq, irq_descriptor_t **out_desc);

/// @brief 
/// @param[in] vector 
/// @param[out] out_desc 
/// @return KERRNO_SUCCESS on successes or an kerrno number.
/// @retval KERRNO_BAD_INDEX: If vector is grater or equals to the size of irq_descriptors.
status_t irq_desc_get_desc_from_vector(interrupt_vector_t vector, irq_descriptor_t **out_desc);

