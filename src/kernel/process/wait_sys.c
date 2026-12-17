/*
 * File: wait_sys.c
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "process/process.h"

#include "syscall/syscall.h"

#include "sched/block_queue.h"

#include "debug/debug.h"

#define MODULE "sys-wait"

#define WNOHANG    1
#define WUNTRACED  2

#define WSTOPPED   2
#define WEXITED    4
#define WCONTINUED 8
#define WNOWAIT    0x1000000

INTERNAL status_t wait_find_process(pid_t child_pid, process_t **child)
{
    process_t *parent;
    process_get_current(&parent);
    status_t ret = 0;
    if (child_pid > 0)
    {
        ret = process_find_child(parent, child_pid, child);
    }
    else
    {
        KERRNO_RETURN(KERRNO_DONT_DO_THAT, "function part not implemented\n");
    }
    if (*child == NULL)
    {
        return ret;
    }

    return KERRNO_SUCCESS;
}

INTERNAL bool wait_check_dead(process_t *proc)
{
    if (proc->state != PROC_STATE_ZOMBIE)
    {
        return false;
    }

    return true;
}

INTERNAL status_t wait_child_dead(pid_t target_pid, process_t *proc, int options, process_t **out_child)
{
    process_t *child;
    list_node_t *cur;
    if (target_pid > 0)
    {
        process_find_child(proc, target_pid, &child);
        *out_child = child;
    }
    else if (target_pid == -1)
    {
        KERRNO_RETURN(KERRNO_DONT_DO_THAT, "function part not implemented\n");
        // child = parent;
        // *out_child = child;
        // cur = &child->children.head;
    }
    else
    {
        KERRNO_RETURN(KERRNO_DONT_DO_THAT, "function part not implemented\n");
    }
    if (child == NULL)
    {
        KERRNO_RETURN(KERRNO_CHILD_NOT_FOUND, "The process specified by pid (%u) does not exist or is not a child of the calling process.", target_pid);
    }

    while (true)
    {
        if (wait_check_dead(child) == false)
        {
            // if (FLAG_IS_SET(options, WNOHANG))
            // {
            //     return KERRNO_SUCCESS;
            // }
            if (target_pid == -1)
            {
                KERRNO_RETURN(KERRNO_DONT_DO_THAT, "function part not implemented\n");
                child = (process_t*)cur->next;
                if (child != NULL)
                {
                    *out_child = child;
                }
                continue;
            }
            proc->wait_for = target_pid;
            sched_block(&proc->wait_queue);
        }
        else
        {
            break;
        }
    }

    return KERRNO_SUCCESS;
}

status_t proc_user_waitpid(intptr_t *out_val, pid_t pid, int *wstatus, int options)
{
    process_t *proc;
    process_get_current(&proc);

    process_t *child;
    status_t state = wait_child_dead(pid, proc, options, &child);
    if (state)
    {
        return state;
    }
    proc->wait_for = 0;

    if (wstatus)
    {
        *wstatus = child->exit_code.raw;
    }

    // process_reap(child);
    *((pid_t *)out_val) = child->pid;
    RETURN_SUCCESSES();
}

SYSCALL_DEFINE3(proc_user_waitpid, pid_t, int *, int);
