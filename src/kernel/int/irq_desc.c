/*
 * File: irq_desc.c
 * File Created: 30 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 30 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include "irq/irq_desc.h"
#include "irq/irq_desc_types.h"

#include "asm/vectors_arch.h"

#include "memory.h"

#include <array.h>

#define MODULE "irq-desc"

irq_descriptor_t *irq_descriptors[MAX_IRQ_VECTORS];

INTERNAL status_t init_desc(irq_descriptor_t *decs, kernel_irq_t irq)
{
    decs->kstat_irqs = kzmalloc(sizeof(irq_stat_t));
    if (!decs->kstat_irqs)
    {
        KERRNO_RETURN(KERRNO_ALLOC_FAILED, "\n");
    }
    decs->id = irq;
    return KERRNO_SUCCESS;
}

status_t irq_desc_init(irq_controller_t *controller)
{
    memset(irq_descriptors, 0, sizeof(irq_descriptors));
    for (kernel_irq_t i = 0; i < ARRAY_SIZE(irq_descriptors); i++)
    {
        irq_descriptors[i] = kzmalloc(sizeof(irq_descriptor_t));
        init_desc(irq_descriptors[i], i);
        irq_descriptors[i]->controller = controller;
    }
    return KERRNO_SUCCESS;
}

status_t irq_desc_get_desc(kernel_irq_t irq, irq_descriptor_t **out_desc)
{
    ENTER_FUNC("0x%x, %p", irq, out_desc);
    if (irq >= ARRAY_SIZE(irq_descriptors))
    {
        KERRNO_RETURN(KERRNO_BAD_INDEX, "\n");
    }
    *out_desc = irq_descriptors[irq];
    return KERRNO_SUCCESS;
}

status_t irq_desc_get_desc_from_vector(interrupt_vector_t vector, irq_descriptor_t **out_desc)
{
    ENTER_FUNC("0x%x, %p", vector, out_desc);
    for (kernel_irq_t i = 0; i < ARRAY_SIZE(irq_descriptors); i++)
    {
        if (irq_descriptors[i]->vector == vector)
        {
            *out_desc = irq_descriptors[i];
            return KERRNO_SUCCESS;
        }
    }
    kernel_irq_t irq = vector - FIRST_EXTERNAL_VECTOR;
    return irq_desc_get_desc(irq, out_desc);
}
