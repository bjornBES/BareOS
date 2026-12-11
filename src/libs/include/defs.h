/*
 * File: def.h
 * File Created: 23 Aug 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 23 Aug 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "compiler_attributes.h"
#include "compiler_types.h"
#include "args.h"

#define ARCH_CALL          ASMCALL

#define INTERNAL           static

#define UNREACHABLE()      __builtin_unreachable()

#define INLINE             inline
#define INTERNAL_INLINE    static inline
#define FORCE_INLINE       static ALWAYS_INLINE

#define inline_asm         __asm__ __volatile__

#define WARN_ON(condition) ({          \
    int __ret_warn_on = !!(condition); \
    UNLIKELY(__ret_warn_on);           \
})

#define WARN_ON_ONCE(condition)                WARN_ON(condition)

#define __static_assert(expr, msg, ...)        _Static_assert(expr, msg)
#define static_assert(expr, ...)               __static_assert(expr, ##__VA_ARGS__, #expr)

#define __ARG_PLACEHOLDER_1                    0,
#define __take_second_arg(__ignored, val, ...) val

#define ____is_defined(arg1_or_junk)           __take_second_arg(arg1_or_junk 1, 0)
#define ___is_defined(val)                     ____is_defined(__ARG_PLACEHOLDER_##val)
#define __is_defined(x)                        ___is_defined(x)

#define IS_BUILTIN(option)                     __is_defined(option)

#define IS_ENABLED(option)                     IS_BUILTIN(option)

