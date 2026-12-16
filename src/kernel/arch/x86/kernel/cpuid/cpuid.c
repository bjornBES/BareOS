/*
 * File: cpuid.c
 * File Created: 14 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 14 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "kernel/cpuid/cpuid.h"

#include <defs.h>

SECTION("arch_text") void cpuid(uint32_t leaf, uint32_t sub_leaf, cpuid_regs* outregs)
{
    inline_asm("cpuid"
                : "=a"(outregs->eax), "=b"(outregs->ebx), "=c"(outregs->ecx), "=d"(outregs->edx)
                : "a"(leaf), "c"(sub_leaf));
}