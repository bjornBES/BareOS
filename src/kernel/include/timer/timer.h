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

#define MSEC_PER_SEC               1000l       // millisec per sec
#define USEC_PER_MSEC              1000l       // microsec per millisec
#define NSEC_PER_USEC              1000l       // nanosec per microsec
#define NSEC_PER_MSEC              1000000l    // nanosec per millisec
#define USEC_PER_SEC               1000000l    // microsec per sec
#define NSEC_PER_SEC               1000000000l // nanosec per sec
#define PSEC_PER_SEC               1000000000000ll
#define FSEC_PER_SEC               1000000000000000ll

#define SEC_TO_NANOSEC(sec)        (sec * NSEC_PER_SEC)
#define SEC_TO_MICROSEC(sec)       (sec * USEC_PER_SEC)
#define SEC_TO_MILLISEC(sec)       (sec * MSEC_PER_SEC)

#define MILLISEC_TO_NANOSEC(ms)    (ms * NSEC_PER_USEC)
#define MILLISEC_TO_MICROSEC(ms)   (ms * NSEC_PER_MSEC)
#define MILLISEC_TO_SEC(ms)        (ms / MSEC_PER_SEC)

#define MICROSEC_TO_NANOSEC(usec)  (usec * NSEC_PER_USEC)
#define MICROSEC_TO_MILLISEC(usec) (usec / USEC_PER_MSEC)
#define MICROSEC_TO_SEC(usec)      (usec / USEC_PER_SEC)

#define NANOSEC_TO_MICROSEC(ns)    (ns / NSEC_PER_USEC)
#define NANOSEC_TO_MILLISEC(ns)    (ns / NSEC_PER_MSEC)
#define NANOSEC_TO_SEC(ns)         (ns / NSEC_PER_SEC)

timer_source_t *timer_create();
device_t *timer_create_device();

status_t timer_register(timer_source_t *src);

uint64_t timer_now_ns();        // nanoseconds since kernel boot
uint64_t timer_now_sec();       // seconds since kernel boot
uint64_t timer_get_boot_time(); // nanoseconds since stage2 boot
uint64_t timer_now_ticks();     // raw ticks of current source

void timer_set_device_periodic_wrapper(uintptr_t _args);
