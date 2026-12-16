/*
 * File: cpu_type.h
 * File Created: 27 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 27 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "entry/desc/gdt/gdt.h"
#include "entry/desc/tss/tss.h"
#include "entry/desc/idt/idt.h"
#include "kernel/cpuid/cpuid_types.h"

#include "asm/vectors_arch.h"

#include "cpu/core_cpu_types.h"

#include "timer/core_timer_types.h"

#include "sched/sched_class.h"

#include "irq/irqt.h"

#include <types.h>

typedef struct arch_cpu_info
{
    struct arch_cpu_info *self;

    // per-core kernel stack (used during interrupt entry)
    vaddr_t user_stack;     // CPU_USER_RSP
    vaddr_t kernel_stack;   // CPU_KERNEL_RSP

    struct cpu_entry *entry;

    cpu_logical_id_t logical_id;
    uint32_t arch_id;
    uint32_t processor_uid;      // ACPI Processor UID

    uint8_t online : 1; // has this AP finished init
    uint8_t has_stopped : 1;
    uint8_t disable : 1;
    uint8_t res : 4;

    cpuid_leaves_t cpuid;

    timer_source_t *cpu_timer_dev;

    // IRQ
    spinlock_t irq_action_lock;
    irq_action_t *irq_actions[MAX_IRQ_VECTORS];

    // per-core TSS
    tss_entry_t tss;

    // per-core GDT
    gdt_entry_t gdt_table[GDT_ENTRIES];
    gdtr_t gdtr;

} cpu_t;