/*
 * File: compiler_types.h
 * File Created: 10 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include "compiler_attributes.h"

#define ___PASTE(a, b)                  a##b
#define __PASTE(a, b)                   ___PASTE(a, b)

#define __user                BTF_TYPE_TAG(user)
#define __percpu              BTF_TYPE_TAG(percpu)

#define COLD                  __attribute__((cold))
#define NAKED                 __attribute__((naked))

#define ASSUME(var, op, expr) __attribute__((assume(var op expr)))
