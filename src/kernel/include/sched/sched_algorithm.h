/*
 * File: sched_algorithm.h
 * File Created: 28 Jul 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 28 Jul 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "thread/threadt.h"
#include "lists/list.h"

#include "sched_class.h"

#include "init.h"

#include <types.h>
#include <config.h>

status_t sched_algorithm_register(const sched_class_t *class);

#define SCHED_ALGO_REGISTER(algo)            \
    status_t CONCAT(algo, _sched_register)()      \
    {                                        \
        return sched_algorithm_register(&algo);       \
    }                                        \
    SCHED_INITCALL(CONCAT(algo, _sched_register))

status_t sched_algorithm_get_algorithm(const sched_class_t **out_algo);
