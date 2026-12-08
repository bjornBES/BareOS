/*
 * File: smp.c
 * File Created: 17 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 17 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "smp/smp.h"

#include "asm/cpu_arch.h"
#include "asm/smp_arch.h"
#include "asm/mmu_arch.h"
#include "asm/vectors_arch.h"

#include "ivt/ivt.h"

#include "cpu/cpu.h"

#include "mm/mmu.h"

#include "kerrno.h"

#include "memory.h"

#include <config.h>

#define MODULE "smp"

#if CONFIG_ENABLE_SMP == 1
status_t smp_ipi_stop(intr_frame_t *frame)
{
    cpu_arch_halt_forever();
    return KERRNO_SUCCESS;
}

status_t smp_ipi_call_function_handler(intr_frame_t *frame)
{
    ENTER_FUNC("%p", frame);
    // ivt_dump_frame(frame);
    cpu_entry_t *entry = cpu_get_current();

    if (!entry)
    {
        return KERRNO_UNSUCCESS;
    }

    entry->func_pending(entry->func_arg_pending);
    entry->func_pending = NULL;
    // ivt_dump_frame(frame);
    return KERRNO_SUCCESS;
}
#endif

status_t smp_init(boot_params_t *bp)
{
#if CONFIG_ENABLE_SMP == 1
    ENTER_FUNC("%p", bp);
    vaddr_t trampoline = bp->smp.trampoline_phys_address;
    mmu_map_region(&kernel_page, trampoline, trampoline, bp->smp.trampoline_size, kernel_text_flags, NULL);

    memcpy((void *)trampoline, bp->smp.core_bringup, sizeof(bp->smp.core_bringup));

    for (size_t i = 0; i < CONFIG_MAX_CPUS; i++)
    {
        cpu_entry_t *entry = cpu_get_entry(i);
        if (entry == NULL)
        {
            break;
        }
        if (entry->is_bsp)
        {
            continue;
        }
        smp_arch_boot_ap(entry, trampoline);
    }
#endif

    cpu_arch_init_bsp();

#if CONFIG_ENABLE_SMP == 1
    ivt_set_handler(IPI_CALL_FUNCTION_VECTOR, smp_ipi_call_function_handler);
    ivt_set_handler(IPI_CPUS_STOP, smp_ipi_stop);
#endif
    return KERRNO_SUCCESS;
}

#if CONFIG_ENABLE_SMP == 1
status_t smp_arch_call_function(cpu_logical_id_t id, void (*func)(uintptr_t), uintptr_t arg)
{
    cpu_entry_t *entry = cpu_get_entry(id);

    entry->func_pending = func;
    entry->func_arg_pending = arg;
    status_t ret = smp_arch_send_ipi(entry->arch_id, IPI_CALL_FUNCTION_VECTOR);
    while (entry->func_pending != NULL)
    {
    }
    return ret;
}

status_t smp_send_ipi(uint32_t id, interrupt_vector_t vector)
{
    return smp_arch_send_ipi(id, vector);
}

status_t smp_send_ipi_all(interrupt_vector_t vector)
{
    return smp_arch_send_ipi_all(vector);
}

status_t smp_send_ipi_others(interrupt_vector_t vector)
{
    return smp_arch_send_ipi_others(vector);
}
#else
status_t smp_send_ipi(uint32_t id, interrupt_vector_t vector)
{
    return KERRNO_SUCCESS;
}

status_t smp_send_ipi_all(interrupt_vector_t vector)
{
    return KERRNO_SUCCESS;
}

status_t smp_send_ipi_others(interrupt_vector_t vector)
{
    return KERRNO_SUCCESS;
}

status_t smp_arch_call_function(cpu_logical_id_t id, void (*func)(uintptr_t), uintptr_t arg)
{
    return KERRNO_SUCCESS;
}
#endif
