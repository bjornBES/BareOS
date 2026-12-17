/*
 * File: console.h
 * File Created: 03 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 03 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "consolet.h"
#include "kernel_levels.h"

#include <defs.h>

#ifndef pr_fmt
#define pr_fmt(fmt) fmt
#endif

#define pr_crit(fmt, ...)                                                                                                \
    console_write_full(CONSOLE_WRITE_LEVEL_EMERGENCY, TRACE_LEVEL_CRITICAL, __FILE__, __FUNCTION__, __LINE__, pr_fmt(fmt), ##__VA_ARGS__)

#define pr_err(fmt, ...)                                                                                                \
    console_write_full(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_ERROR, __FILE__, __FUNCTION__, __LINE__, pr_fmt(fmt), ##__VA_ARGS__)

#define pr_warn(fmt, ...)                                                                                                 \
    console_write_full(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_WARNING, __FILE__, __FUNCTION__, __LINE__, pr_fmt(fmt), ##__VA_ARGS__)

#define pr_info(fmt, ...)                                                                                              \
    console_write_full(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_INFO, __FILE__, __FUNCTION__, __LINE__, pr_fmt(fmt), ##__VA_ARGS__)

#define pr_debug(fmt, ...)                                                                                             \
    console_write_full(CONSOLE_WRITE_LEVEL_DEBUG, TRACE_LEVEL_DEBUG, __FILE__, __FUNCTION__, __LINE__, pr_fmt(fmt), ##__VA_ARGS__)

static inline bool console_is_usable(console_t *con, short flags, bool use_atomic)
{
    if (!(flags & CON_ENABLED))
    {
        return false;
    }

    if (flags & CON_SUSPENDED)
    {
        return false;
    }

    if (flags & CON_NBCON)
    {
        if (use_atomic)
        {
        }
    }
    else
    {
        if (!con->con_write)
        {
            return false;
        }
    }

    // if (!cpu_online(raw_smp_processor_id()) && !(flags & CON_ANYTIME))
    // {
    //     return false;
    // }

    return true;
}

void console_lock();
void console_unlock();

status_t console_register(console_t *cons);
status_t console_write_args_full(console_write_level_t write_level, trace_level_t log_level, const char *file, const char *func, uint32_t line, const char *message, va_list args);
status_t console_write_full(console_write_level_t write_level, trace_level_t log_level, const char *file, const char *func, uint32_t line, const char *message, ...);
status_t console_write(console_write_level_t write_level, trace_level_t log_level, const char *message, ...);
status_t console_write_arg(console_write_level_t write_level, trace_level_t log_level, const char *message, va_list args);
bool console_is_registered(const console_t *con);
