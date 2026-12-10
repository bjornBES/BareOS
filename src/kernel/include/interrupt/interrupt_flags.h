/*
 * File: interrupt_flags.h
 * File Created: 24 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 24 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <binary.h>

typedef enum interrupt_trigger
{
    INT_TRIGGER_NONE = 0,
} interrupt_trigger_t;

/// @brief
typedef enum interrupt_flags
{
    INT_FLAG_EDGE = BIT_ULL(0),
    INT_FLAG_LEVEL = BIT_ULL(1),
    INT_FLAG_HIGH = BIT_ULL(2),
    INT_FLAG_LOW = BIT_ULL(3),
    INT_FLAG_RESERVED = BIT_ULL(4),

    /// @brief Multiple devices can share the same irq
    INT_FLAG_DEV_SHARE = BIT_ULL(8),

    /// @brief Irq is per CPU
    /// - if it is 1 then the action is the same across cpu cores.
    /// - if it is 0 then the action is not the same across cpu cores.
    INT_FLAG_PER_CPU = BIT_ULL(9),
    
    /// @brief Don't enable the entry automatically.
    INT_FLAG_NO_AUTO_ENABLE = BIT_ULL(9),
} interrupt_flags_t;

#define HANDLER_IN_USE    BIT(0)
#define HANDLER_IS_ACTIVE BIT(1)
#define HANDLER_SHAREABLE BIT(2)
#define HANDLER_MSI       BIT(3)
#define HANDLER_GSI       BIT(4)
#define HANDLER_RESERVED  BIT(5)
#define HANDLER_FULL      BIT(6)
