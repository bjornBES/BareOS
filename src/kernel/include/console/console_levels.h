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

typedef enum con_write_level
{
    CON_WRITE_LEVEL_ENTER_FUNC = 0,
    CON_WRITE_LEVEL_DEBUG,
    CON_WRITE_LEVEL_NORMAL,
    CON_WRITE_LEVEL_EMERGENCY,
    CON_WRITE_LEVEL_PANIC,
} con_write_level_t;