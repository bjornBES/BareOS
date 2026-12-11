/*
 * File: compiler.h
 * File Created: 10 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Dec 2026
 * Modified By: BjornBEs
 * -----
 *
 */

#pragma once

#include "compiler_types.h"
#include "defs.h"

#define LIKELY(x)           __builtin_expect(!!(x), 1)
#define UNLIKELY(x)         __builtin_expect(!!(x), 0)
#define LIKELY_NOTRACE(x)   LIKELY(x)
#define UNLIKELY_NOTRACE(x) UNLIKELY(x)

/* Format: __UNIQUE_ID_<name>_<__COUNTER__> */
#define __UNIQUE_ID(name)                     \
    __PASTE(__UNIQUE_ID_,                     \
            __PASTE(name,                     \
                    __PASTE(_, __COUNTER__)))

