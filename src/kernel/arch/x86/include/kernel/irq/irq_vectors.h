/*
 * File: irq_vectors.h
 * File Created: 27 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 27 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <config.h>

#define EXC_DEBUG                0x01 // Debug
#define EXC_BREAKPOINT           0x03 // Breakpoint
#define EXC_INVALID_OPCODE       0x06 // Invalid Opcode
#define EXC_DF                   0x08 // Double Fault
#define EXC_NP                   0x0B // Segment Not Present
#define EXC_GP                   0x0D // General Protection Fault
#define EXC_FAULT                0x0E // Page Fault

#define FIRST_EXTERNAL_VECTOR    0x20
#define EXC_END                  0x20
#define IRQ0                     0x20
#define IRQ23                    0x37

#define IA32_SYSCALL_VECTOR      0x80

#define LAST_IRQ_VECTOR          0xCF
#define MAX_IRQ_VECTORS          LAST_IRQ_VECTOR - FIRST_EXTERNAL_VECTOR
#define KERNEL_VECTOR_START      0xD0
#define SCHED_SCHEDULE           0xD1
#define IPI_START                0xD2
#define IPI_CALL_FUNCTION_VECTOR 0xD2
#define IPI_CPUS_IDLE_VECTOR     0xD3
#define IPI_CPUS_STOP            0xD4
#define IPI_END_PRINTABLE        0xE0
#define IPI_RESCHEDULE_VECTOR    0xE1
#define IPI_END                  0xEE
#define CPU_TIMER_VECTOR         0xEF

#define MAX_VECTOR               255
#define NR_VECTORS               256

#define NR_LEGACY_IRQ            16

#define CPU_VECTOR_LIMIT         (64 * CONFIG_MAX_CPUS)
#define IO_APIC_VECTOR_LIMIT     (32 * CONFIG_X86_MAX_IO_APICS)

#if defined(CONFIG_X86_IO_APIC) && defined(CONFIG_PCI_MSI)
#define NR_IRQS                                                                                                       \
    (CPU_VECTOR_LIMIT > IO_APIC_VECTOR_LIMIT ? (NR_VECTORS + CPU_VECTOR_LIMIT) : (NR_VECTORS + IO_APIC_VECTOR_LIMIT))
#elif defined(CONFIG_X86_IO_APIC)
#define NR_IRQS (NR_VECTORS + IO_APIC_VECTOR_LIMIT)
#elif defined(CONFIG_PCI_MSI)
#define NR_IRQS (NR_VECTORS + CPU_VECTOR_LIMIT)
#else
#define NR_IRQS NR_IRQS_LEGACY
#endif
