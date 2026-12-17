/*
 * File: exit_sys.c
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "process/process.h"
#include "process/proc_exit.h"

#include "syscall/syscall.h"

#include "sched/block_queue.h"

#include "debug/debug.h"

#include <defs.h>

#define MODULE "sys-exit"

NORETURN SYSCALL_DEFINEN(proc_user_exit)
{
    ENTER_FUNC("%p", out_ret);
    DEFINE_ARG(int, status, 1);

    process_t *proc;
    process_get_current(&proc);

    proc_do_exit(status, proc, 0);

    while (true)
    {
    }
    
}
