/*
 * File: console_levels.h
 * File Created: 08 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 08 Dec 2026
 * Modified By: BjornBEs
 * -----
 *
 */

#pragma once

#include <binary.h>

typedef enum console_write_level
{
    CONSOLE_WRITE_LEVEL_ENTER_FUNC = BIT(0),
    CONSOLE_WRITE_LEVEL_SCHED = BIT(1),
    CONSOLE_WRITE_LEVEL_DEBUG = BIT(2),
    CONSOLE_WRITE_LEVEL_NORMAL = BIT(3),
    CONSOLE_WRITE_LEVEL_EMERGENCY = BIT(4),
    CONSOLE_WRITE_LEVEL_PANIC = BIT(5),
} console_write_level_t;
