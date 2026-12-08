/*
 * File: timer.h
 * File Created: 18 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 18 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "core_timer_types.h"

#include "dev/device_id.h"

#include <types.h>

#define SEC_TO_NANOSEC(sec)        (sec * 1000000000ull)
#define SEC_TO_MICROSEC(sec)       (sec * 1000000ull)
#define SEC_TO_MILLISEC(sec)       (sec * 1000ull)

#define MILLISEC_TO_NANOSEC(ms)    (ms * 1000000ull)
#define MILLISEC_TO_MICROSEC(ms)   (ms * 1000ull)
#define MILLISEC_TO_SEC(ms)        (ms / 1000ull)

#define MICROSEC_TO_NANOSEC(usec)  (usec * 1000ull)
#define MICROSEC_TO_MILLISEC(usec) (usec / 1000ull)
#define MICROSEC_TO_SEC(usec)      (usec / 1000000ull)

#define NANOSEC_TO_MICROSEC(ns)    (ns / 1000ull)
#define NANOSEC_TO_MILLISEC(ns)    (ns / 1000000ull)
#define NANOSEC_TO_SEC(ns)         (ns / 1000000000ull)

timer_source_t *timer_create();
device_t *timer_create_device();

status_t timer_register(timer_source_t *src);

uint64_t timer_now_ns();        // nanoseconds since kernel boot
uint64_t timer_now_sec();       // seconds since kernel boot
uint64_t timer_get_boot_time(); // nanoseconds since stage2 boot
uint64_t timer_now_ticks();     // raw ticks of current source


void timer_set_device_periodic_wrapper(uintptr_t _args);
