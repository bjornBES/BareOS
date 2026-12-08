/*
 * File: irq_defs.h
 * File Created: 30 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 30 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "irq_vectors.h"

#include <types.h>

#define IRQ_BASE 32

// kernel_irq_t is 0 to MAX_IRQ_VECTORS
// interrupt_vector_t 0 to MAX_VECTOR
// arch_irq_t FIRST_EXTERNAL_VECTOR to LAST_IRQ_VECTOR

#define VECTOR_TO_KERNEL_IRQ(__vector) ((kernel_irq_t)(__vector))
#define ARCH_IRQ_TO_KERNEL_IRQ(__arch_irq) ((kernel_irq_t)((__arch_irq) - FIRST_EXTERNAL_VECTOR))

#define KERNEL_IRQ_TO_VECTOR(__kernel_irq) ((interrupt_vector_t)(__kernel_irq))
#define ARCH_IRQ_TO_VECTOR(__arch_irq) ((interrupt_vector_t)((__arch_irq) - FIRST_EXTERNAL_VECTOR))

#define VECTOR_TO_ARCH_IRQ(__vector) ((arch_irq_t)((__vector) + FIRST_EXTERNAL_VECTOR))
#define KERNEL_IRQ_TO_ARCH_IRQ(__kernel_irq) ((arch_irq_t)((__kernel_irq) + FIRST_EXTERNAL_VECTOR))
