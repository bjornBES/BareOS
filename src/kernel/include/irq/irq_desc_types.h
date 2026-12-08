/*
 * File: irq_desc_types.h
 * File Created: 30 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 30 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "irqt.h"

#include <types.h>

typedef struct irq_stat
{
    /// @brief How many times has this irq been called.
    uint32_64_t irq_count;

    /// @brief How many times has this irq not been handled.
    uint32_64_t irq_unhandled;
} irq_stat_t;

typedef struct irq_descriptor
{
    kernel_irq_t id;
    interrupt_flags_t flags;
    uint8_t in_use : 1;
    uint8_t is_reserved : 1;
    // irq_polarity_t polarity;
    // irq_trigger_t trigger;

    irq_controller_t *controller;

    irq_stat_t *kstat_irqs;

    irq_action_t *action;
} irq_descriptor_t;
