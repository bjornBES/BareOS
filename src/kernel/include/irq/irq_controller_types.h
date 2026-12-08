/*
 * File: irq_controller_types.h
 * File Created: 30 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 30 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <types.h>

typedef enum
{
    IRQ_TRIGGER_EDGE,
    IRQ_TRIGGER_LEVEL
} irq_trigger_t;

typedef enum
{
    IRQ_POLARITY_HIGH,
    IRQ_POLARITY_LOW
} irq_polarity_t;

/* Properties that hold for the controller as a whole */
typedef enum
{
    IRQC_EOI_NONE,       /* no ack needed */
    IRQC_EOI_CONTROLLER, /* PIC style, EOI goes to the controller */
    IRQC_EOI_LOCAL_APIC, /* EOI goes to the local APIC */
    IRQC_EOI_DIRECTED,   /* level lines also need EOI at the IO APIC */
} irqc_eoi_model_t;

#define IRQC_CAP_TARGET_CPU    (1u << 0) /* can route to a specific cpu */
#define IRQC_CAP_ANY_CPU_HW    (1u << 1) /* lowest-priority style delivery in hardware */
#define IRQC_CAP_SET_AFFINITY  (1u << 2) /* affinity can change while the line is live */
#define IRQC_CAP_SET_TRIGGER   (1u << 3) /* trigger configurable */
#define IRQC_CAP_SET_POLARITY  (1u << 4) /* polarity configurable */
#define IRQC_CAP_MASK_LINE     (1u << 5) /* individual lines can be masked */
#define IRQC_CAP_SHAREABLE     (1u << 6) /* lines may be shared (chain-like) */
#define IRQC_CAP_PICKS_VECTOR  (1u << 7) /* controller supplies the vector */
#define IRQC_CAP_REMAPPING     (1u << 8) /* interrupt remapping available */
#define IRQC_CAP_PER_LINE_CAPS (1u << 9) /* get_line_caps op is implemented */

typedef struct irq_controller_caps
{
    uint32_t flags;

    gsi_t gsi_base;
    size_t pin_count;
    irq_mask_t reserved;

    cpu_logical_id_t dest_bits;      /* destination width: 8 xAPIC, 32 x2APIC, 0 if none */
    interrupt_vector_t vector_min;   /* usable vector range for this controller */
    interrupt_vector_t vector_max;
    interrupt_vector_t vector_align; /* required alignment, e.g. 8 for the PIC, 1 otherwise */

    irqc_eoi_model_t eoi_model;

    uint32_t parent_pin; /* pin on the parent this controller feeds */
} irq_controller_caps_t;

/* Optional refinement, only filled in when IRQC_CAP_PER_LINE_CAPS is set.
   May only narrow the controller caps, never widen them. */
typedef struct irq_pin_caps
{
    uint32_t flags;     /* subset of IRQC_CAP_* that is valid for this pin */
    uint8_t triggers;   /* bitmask of supported triggers (edge, level) */
    uint8_t polarities; /* bitmask of supported polarities (high, low) */
    bool usable;        /* false = reserved or otherwise not available */
} irq_pin_caps_t;

typedef struct irq_line_data
{
    kernel_irq_t irq;
    gsi_t gsi;
    arch_irq_pin_t pin;
    interrupt_vector_t vector;
    irq_trigger_t trigger;
    irq_polarity_t polarity;
    cpumask_t affinity;
} irq_line_data_t;

typedef struct irq_controller
{
    const char *name;

    irq_controller_caps_t *caps;

    status_t (*probe)();
    status_t (*initialize)();

    status_t (*enable)(struct irq_controller *c);
    status_t (*disable)(struct irq_controller *c);

    status_t (*get_pin_caps)(struct irq_controller *c, arch_irq_pin_t pin, irq_pin_caps_t *out);

    status_t (*get_override)(struct irq_controller *c, arch_irq_pin_t pin, irq_line_data_t *out);

    status_t (*alloc_vector)(struct irq_controller *c, arch_irq_pin_t pin, cpumask_t *cpu_mask, interrupt_vector_t *out_vector);
    status_t (*free_vector)(struct irq_controller *c, interrupt_vector_t vector);

    status_t (*route)(struct irq_controller *c, irq_line_data_t *line);
    status_t (*unroute)(struct irq_controller *c, arch_irq_pin_t pin);

    status_t (*mask)(struct irq_controller *c, gsi_t gsi);
    status_t (*unmask)(struct irq_controller *c, gsi_t gsi);
    bool (*is_masked)(struct irq_controller *c, gsi_t gsi);

    /* picks a free pin whose GSI is in allowed_gsis, marks it reserved, returns the local pin; KERRNO_DEVICE_FULL if none */
    status_t (*alloc_pin)(struct irq_controller *c, gsi_t allowed_gsis, arch_irq_pin_t *out_pin);

    /* releases a reservation, also covers the case where alloc_pin succeeded but route was never called */
    status_t (*free_pin)(struct irq_controller *c, arch_irq_pin_t pin);

    /* optional, needs IRQC_CAP_SET_AFFINITY */
    status_t (*set_affinity)(struct irq_controller *c, arch_irq_pin_t pin, cpumask_t *affinity);

    /* optional, needs SET_TRIGGER / SET_POLARITY */
    status_t (*set_type)(struct irq_controller *c, arch_irq_pin_t pin, irq_trigger_t trigger, irq_polarity_t polarity);

    status_t (*bind)(struct irq_controller *c, gsi_t gsi, kernel_irq_t irq);
    status_t (*unbind)(struct irq_controller *c, gsi_t gsi);
    
    status_t (*irq_to_gsi)(struct irq_controller *c, kernel_irq_t irq, gsi_t *out_gsi);

    status_t (*eoi)(struct irq_controller *c, arch_irq_pin_t pin, interrupt_vector_t vector);

    status_t (*is_spurious)(struct irq_controller *c, interrupt_vector_t vector);


    kernel_irq_t (*gsi_lookup)(gsi_t gsi, irq_trigger_t *trigger, irq_polarity_t *polarity);

    gsi_t (*pick_free_pin)(uint32_t mask);


    void (*send_eoi)(gsi_t gsi);

    status_t (*debug)();
} irq_controller_t;