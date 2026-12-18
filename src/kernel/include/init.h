/*
 * File: init.h
 * File Created: 28 Aug 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 28 Aug 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <defs.h>
#include <compiler.h>
#include <boot/params.h>

#include <stringify.h>

#include <types.h>

typedef status_t (*initcall_t)();
typedef void (*exitcall_t)();

#define DEFINE_INITCALL_WITH_ID(fn, id, __sec)                                                                     \
    INTERNAL USED SECTION(STRINGIFY(__sec) ".init") initcall_t CONCAT(initcall_##fn, CONCAT(_, __COUNTER__)) = fn;

#define DEFINE_INITCALL(fn, id)  DEFINE_INITCALL_WITH_ID(fn, (id), CONCAT(.initcall, id))

#define INITCALL_LVL_CONSTRUCTOR constr
#define INITCALL_LVL_EARLY       early
#define INITCALL_LVL_ALLOCATOR   allocator
#define INITCALL_LVL_ARCH        1
#define INITCALL_LVL_CORE        2
#define INITCALL_LVL_CLASS       class
#define INITCALL_LVL_CONTROLLER  controller
#define INITCALL_LVL_POSTCORE    3
#define INITCALL_LVL_ARCHDONE    4
#define INITCALL_LVL_SUBSYS      5
#define INITCALL_LVL_SCHED       sched
#define INITCALL_LVL_FS          6
#define INITCALL_LVL_ROOTFS      rootfs
#define INITCALL_LVL_DEVICE      7
#define INITCALL_LVL_PREUSER     8

#define INITCALL_LVL_CONSOLE     console
#define INITCALL_LVL_LOADER      loader

#define _CALL_INITCALL_FUNCTIONS(_name_)                                                     \
    {                                                                                        \
        extern char _name_;                                                                  \
        initcall_t *funcs = (initcall_t *)&_name_;                                           \
        while (*funcs)                                                                       \
        {                                                                                    \
            trace_debug("initcall", "running function %p\n", *funcs);                        \
            status_t ret = (*funcs)();                                                       \
            if (ret != KERRNO_SUCCESS)                                                       \
            {                                                                                \
                KERNEL_PANIC("initcall", "init function at %p returned non zero\n", *funcs); \
            }                                                                                \
            funcs++;                                                                         \
        }                                                                                    \
    }

#define CALL_INITCALL_FUNCTIONS(lvl) _CALL_INITCALL_FUNCTIONS(CONCAT(initcall, CONCAT(lvl, _start)))

#define CONSTRUCTOR_INITCALL(fn)     DEFINE_INITCALL(fn, INITCALL_LVL_CONSTRUCTOR)
#define EARLY_INITCALL(fn)           DEFINE_INITCALL(fn, INITCALL_LVL_EARLY)
#define ALLOCATOR_INITCALL(fn)       DEFINE_INITCALL(fn, INITCALL_LVL_ALLOCATOR)
#define IRQ_CONTROLLER_INITCALL(fn)  DEFINE_INITCALL(fn, INITCALL_LVL_CONTROLLER)
#define ARCH_INITCALL(fn)            DEFINE_INITCALL(fn, INITCALL_LVL_ARCH)

// After paging has been initialized
#define CORE_INITCALL(fn)            DEFINE_INITCALL(fn, INITCALL_LVL_CORE)

#define CLASS_INITCALL(fn)           DEFINE_INITCALL(fn, INITCALL_LVL_CLASS)

// After rsdt parsing and after moving the boot params
#define POSTCORE_INITCALL(fn)        DEFINE_INITCALL(fn, INITCALL_LVL_POSTCORE)

// called right after main_boot_params has been set
#define ARCHDONE_INITCALL(fn)        DEFINE_INITCALL(fn, INITCALL_LVL_ARCHDONE)

// called right after smp has been setup
#define SUBSYS_INITCALL(fn)          DEFINE_INITCALL(fn, INITCALL_LVL_SUBSYS)

#define SCHED_INITCALL(fn)           DEFINE_INITCALL(fn, INITCALL_LVL_SCHED)

// called at the end of vfs_initialize
#define FS_INITCALL(fn)              DEFINE_INITCALL(fn, INITCALL_LVL_FS)

// called right after vfs_initialize
#define ROOTFS_INITCALL(fn)          DEFINE_INITCALL(fn, INITCALL_LVL_ROOTFS)
#define DEVICE_INITCALL(fn)          DEFINE_INITCALL(fn, INITCALL_LVL_DEVICE)
#define PREUSER_INITCALL(fn)         DEFINE_INITCALL(fn, INITCALL_LVL_PREUSER)

#define CONSOLE_INITCALL(fn)         DEFINE_INITCALL(fn, INITCALL_LVL_CONSOLE)
#define LOADER_INITCALL(fn)          DEFINE_INITCALL(fn, INITCALL_LVL_LOADER)

#define INITCALL(fn)                 DEVICE_INITCALL(fn)

void kernel_early_main(boot_params_t *boot_params);
void kernel_main();

/* sections */

// These is for kernel start up until an arch calls kernel_main in main.c
#define __init SECTION(".init.text") COLD
