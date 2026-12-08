/*
 * File: cpu.h
 * File Created: 14 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 14 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "core_cpu_types.h"

#include "asm/cput_arch.h"

#include <types.h>

#define ANY_CPU (cpu_logical_id_t)(~0)
#define INVALID_CPU (cpu_logical_id_t)(~1)
#define THIS_CPU_ENTRY() cpu_get_current()

int cpu_register(uint32_t processor_uid, uint32_t arch_id, bool is_bsp);
cpu_entry_t *cpu_get_entry(cpu_logical_id_t id);
cpu_entry_t *cpu_get_bsp();
cpu_entry_t *cpu_get_current();
cpu_logical_id_t cpu_this_id();
size_t cpu_get_count();
void cpu_halt_forever();
