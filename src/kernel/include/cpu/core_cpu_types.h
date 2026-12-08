/*
 * File: core_cpu_types.h
 * File Created: 27 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 27 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "asm/cput_arch.h"

#include "sched/sched_class.h"

#include "process/processt.h"

#include <types.h>

typedef enum cpu_state
{
    CPU_STATE_ABSENT = 0,
    CPU_STATE_OFFLINE,
    CPU_STATE_BOOTING,
    CPU_STATE_ONLINE,
} cpu_state_t;

typedef struct cpu_entry
{
    struct cpu_entry *self;
    struct arch_cpu_info *cpu;
    cpu_logical_id_t logical_id; // kernel-internal index, 0..N-1
    uint32_t arch_id;            // opaque addressing handle for arch layer

    bool is_bsp;

    cpu_state_t state; // enumerated but not yet started until AP bring-up phase

    // scheduler
    struct thread *current; // CURRENT | thread_t running on this core
    struct thread *idle;    // this core's idle thread_t

    struct process *current_proc;

    spinlock_t local_runq_lock;
    sched_class_t *sched_class;
    void *runq_data;

    uint8_t need_resched : 1;
    uint8_t disable : 1;
    
    size_t context_count;

    uint32_t active_irq_count;

    // calling functions using IPI
    void (*func_pending)(uintptr_t);
    uintptr_t func_arg_pending;
} cpu_entry_t;
