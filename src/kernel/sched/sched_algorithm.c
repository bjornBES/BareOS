/*
 * File: sched_algorithm.c
 * File Created: 22 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 22 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "sched/sched_algorithm.h"

#include "debug/debug.h"

#include "memory.h"

#include "init.h"

#include <array.h>

#include <config.h>

#define MODULE "sched-algorithm"

int algorithms_table_index = 0;
const sched_class_t *algorithms_table[CONFIG_MAX_SCHED_ALGORITHMS];

status_t sched_algorithm_register(const sched_class_t *class)
{
    if (algorithms_table_index >= ARRAY_SIZE(algorithms_table))
    {
        KERRNO_RETURN(KERRNO_BAD_INDEX, "registry didn't have enough space\n");
    }
    algorithms_table[algorithms_table_index] = class;
    algorithms_table_index++;

    return KERRNO_SUCCESS;
}

status_t sched_algorithm_get_algorithm(const sched_class_t **out_algo)
{
    // CALL_INITCALL_FUNCTIONS(INITCALL_LVL_SCHED);
    {
        extern char CONCAT(initcall, CONCAT(INITCALL_LVL_SCHED, _start));
        initcall_t *funcs = (initcall_t *)&CONCAT(initcall, CONCAT(INITCALL_LVL_SCHED, _start));
        while (*funcs)
        {
            status_t ret = (*funcs)();
            if (ret)
            {
                // TODO
                // KERNEL_PANIC("initcall", "init function at %p returned non zero\n", *funcs);
            }
            funcs++;
        }
    }

    for (size_t i = 0; i < ARRAY_SIZE(algorithms_table); i++)
    {
        const sched_class_t *func = algorithms_table[i];
        memcpy(out_algo, &func, sizeof(sched_class_t));
    }

    return KERRNO_SUCCESS;
}

