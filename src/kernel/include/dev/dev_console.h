/*
 * File: dev_console.h
 * File Created: 07 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 07 Dec 2026
 * Modified By: BjornBEs
 * -----
 *
 */

#pragma once

#include "devicet.h"
#include "debug/trace.h"
#include "console/console_levels.h"

#define dev_fmt(fmt) "%s %s:" fmt

void _dev_print(console_write_level_t write_level, trace_level_t log_level, const device_t *dev, const char *fmt, ...);

#define dev_emerg(dev, fmt, ...)                                                       \
    _dev_print(CONSOLE_WRITE_LEVEL_EMERGENCY, TRACE_LEVEL_EMERG, dev, dev_fmt(fmt), dev_driver_string(dev), dev_name(dev), ##__VA_ARGS__)
#define dev_crit(dev, fmt, ...)                                                        \
    _dev_print(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_CRITICAL, dev, dev_fmt(fmt), dev_driver_string(dev), dev_name(dev), ##__VA_ARGS__)
#define dev_alert(dev, fmt, ...)                                                    \
    _dev_print(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_ALERT, dev, dev_fmt(fmt), dev_driver_string(dev), dev_name(dev), ##__VA_ARGS__)
#define dev_err(dev, fmt, ...)                                                      \
    _dev_print(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_ERROR, dev, dev_fmt(fmt), dev_driver_string(dev), dev_name(dev), ##__VA_ARGS__)
#define dev_warn(dev, fmt, ...)                                                       \
    _dev_print(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_WARNING, dev, dev_fmt(fmt), dev_driver_string(dev), dev_name(dev), ##__VA_ARGS__)
#define dev_notice(dev, fmt, ...)                                                    \
    _dev_print(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_NOTICE, dev, dev_fmt(fmt), dev_driver_string(dev), dev_name(dev), ##__VA_ARGS__)
#define dev_info(dev, fmt, ...)                                                    \
    _dev_print(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_INFO, dev, dev_fmt(fmt), dev_driver_string(dev), dev_name(dev), ##__VA_ARGS__)
