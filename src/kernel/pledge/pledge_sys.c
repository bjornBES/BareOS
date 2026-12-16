/*
 * File: pledge_sys.c
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "pledge/pledget.h"

#include "syscall/syscall.h"

#include "process/process.h"

#include "debug/debug.h"

#define MODULE "sys-pledge"

status_t pledge_user_pledge(intptr_t *out_val, pledge_flags_t flags)
{
    process_t *proc;
    process_get_current(&proc);
    if (proc->pledged)
    {
        KERRNO_RETURN(KERRNO_NOT_ALLOWED);
    }

    proc->pledge_mask = flags;
    proc->pledged = 1;
    return KERRNO_SUCCESS;
}

SYSCALL_DEFINE1(pledge_user_pledge, pledge_flags_t);
