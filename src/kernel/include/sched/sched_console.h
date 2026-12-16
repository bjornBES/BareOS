/*
 * File: sched_console.h
 * File Created: 13 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 13 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include "console/console.h"

#define sched_log_debug(module, fmt, ...) console_write(CONSOLE_WRITE_LEVEL_SCHED, TRACE_LEVEL_DEBUG, "SCHED: " fmt, ##__VA_ARGS__)
#define sched_log_info(module, fmt, ...) console_write(CONSOLE_WRITE_LEVEL_SCHED, TRACE_LEVEL_INFO, "SCHED: " fmt, ##__VA_ARGS__)
#define sched_log_warning(module, fmt, ...) console_write(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_WARNING, "SCHED: " fmt, ##__VA_ARGS__)
#define sched_log_error(module, fmt, ...) console_write(CONSOLE_WRITE_LEVEL_EMERGENCY, TRACE_LEVEL_ERROR, "SCHED: " fmt, ##__VA_ARGS__)
#define sched_log_critical(module, fmt, ...) console_write(CONSOLE_WRITE_LEVEL_EMERGENCY, TRACE_LEVEL_CRITICAL, "SCHED: " fmt, ##__VA_ARGS__)