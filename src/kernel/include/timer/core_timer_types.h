/*
 * File: core_timer_types.h
 * File Created: 27 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 27 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "dev/devicet.h"

#include <types.h>

/// @brief
typedef enum
{
    TIMER_ROLE_NONE,

    /// @brief sleep/timeout backing store for the timer wheel
    TIMER_ROLE_DEADLINE,

    /// @brief free-running elapsed-time reads (udelay, profiling)
    TIMER_ROLE_COUNTER,

    /// @brief per-CPU preemption tick
    TIMER_ROLE_TICK,
} timer_role_t;

/// @brief
typedef struct timer_caps
{
    uint8_t per_cpu;               /* 1 = independent instance per core (LAPIC-like) */
    uint8_t interrupt_capable : 1; /* 1 = can raise an interrupt on expiry, not read-only */
    uint8_t supports_oneshot : 1;
    uint8_t supports_periodic : 1;
    uint8_t invariant : 1; /* 1 = constant rate across P-states/C-states/sleep */
    uint8_t res : 3;

    uint32_t read_cost_ns;    /* rough cost of one read_counter() call, for selection heuristics */
    uint64_t freq_hz;         /* 0 until known/calibrated */
    uint64_t min_interval_ns; /* smallest interval arm_oneshot/arm_periodic can hit */
    uint64_t max_interval_ns; /* largest interval before the counter would wrap or need reprogram */
} timer_caps_t;

typedef void (*timer_callback_t)(void *ctx);

typedef struct timer_source
{
    const char *name; /* debug/log only, never branched on by generic code */
    timer_caps_t caps;
    void *priv;
    timer_role_t role;

    device_t dev;

    status_t (*timer_enable)(struct timer_source *self);
    status_t (*timer_disable)(struct timer_source *self);

    /// @brief
    uint64_t (*read_counter)(struct timer_source *self);
    /// @brief
    uint64_t (*ticks_to_ns)(struct timer_source *self, uint64_t ticks);

    /// @brief
    status_t (*arm_oneshot)(struct timer_source *self, uint64_t ns_from_now, timer_callback_t cb);

    /// @brief
    status_t (*arm_periodic)(struct timer_source *self, uint64_t period_ns, timer_callback_t cb);

    /// @brief
    status_t (*cancel)(struct timer_source *self);

    /// @brief
    status_t (*set_callback)(struct timer_source *self, timer_callback_t cb, void *ctx);
} timer_source_t;
#define to_timer_source(n) container_of(n, timer_source_t, dev)

typedef struct periodic_function_args
{
    timer_source_t *source;
    uint64_t ns;
    timer_callback_t cb;
} periodic_function_args_t;