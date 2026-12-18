/*
 * File: irqt.h
 * File Created: 03 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 03 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "interrupt/interrupt_flags.h"

#include "asm/frame_arch.h"

#include "irq_controller.h"

#include <types.h>
#include <config.h>

typedef status_t (*irq_handler_func_t)(intr_frame_t *frame, kernel_irq_t irq, void *ctx);

#define ACTION_UNUSED   NULL
#define ACTION_RESERVED ((void *)-1l)

typedef struct irq_action
{
    const char *name;
    uint8_t state;
    cpumask_t *affinity;
    arch_irq_t irq_pin;
    gsi_t gsi;
    interrupt_vector_t vector;
    interrupt_flags_t flags;
    irq_handler_func_t handler;
    void *ctx;
} irq_action_t;

typedef enum
{
    IRQ_SOURCE_MSI,
    IRQ_SOURCE_IRQ,
    IRQ_SOURCE_GSI,
} irq_source_t;

typedef struct irq_range
{
    kernel_irq_t first;
    kernel_irq_t last;
} irq_range_t;

typedef struct irq_pick_reg
{
    bool use_bit_mask;
    const irq_mask_t *allowed;

    bool use_range;
    irq_range_t range;

    interrupt_flags_t flags;

    size_t count;
    size_t align;
    irq_source_t source;
    cpu_logical_id_t target;
} irq_pick_reg_t;
