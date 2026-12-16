/*
 * File: trace.h
 * File Created: 30 Jul 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 30 Jul 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <types.h>

typedef enum trace_level
{
    TRACE_LEVEL_BUG = 0,
    TRACE_LEVEL_EMERG,
    TRACE_LEVEL_ALERT,
    TRACE_LEVEL_CRITICAL, // crit
    TRACE_LEVEL_ERROR,    // error
    TRACE_LEVEL_NOTICE,
    TRACE_LEVEL_FIX,      // fix
    TRACE_LEVEL_WARNING,
    TRACE_LEVEL_INFO,
    TRACE_LEVEL_DEBUG,
    TRACE_LEVEL_FUNC_ENTER,
    TRACE_LEVEL_SCHED,
} trace_level_t;

// void trace(fd_t file, trace_level_t level, char *fmt, ...);
// void trace_with_id(fd_t file, trace_level_t level, const char *module, char *fmt, ...);
// void trace_enter_func(fd_t file, const char *module, trace_level_t level, const char *function, char *fmt, ...);
