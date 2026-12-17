/*
 * File: proc_exit.c
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "process/proc_exit.h"
#include "process/process.h"

#include "thread/thread.h"

#include "sched/block_queue.h"
#include "sched/sched.h"

NORETURN status_t proc_do_exit(uint32_t code, process_t *proc, int32_t suberror)
{
    proc->exit_code.raw = code;
    proc->state = PROC_STATE_ZOMBIE;
    process_terminate(proc, suberror);

    while (true)
    {
    }
    
}
