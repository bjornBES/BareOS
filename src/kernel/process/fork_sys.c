/*
 * File: fork_sys.c
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "process/process_fork.h"
#include "process/process.h"

#include "mm/vma/vma.h"

#include "asm/thread_arch.h"
#include "asm/frame_arch.h"

#include "thread/thread.h"

#include "syscall/syscall.h"

#include "debug/debug.h"

#include "process/process.h"

#include "memory.h"

#define MODULE "sys-fork"

status_t proc_user_fork(intptr_t *out_val, syscall_info_t *info)
{
    process_t *parent_proc;
    process_t *child_proc;
    process_get_current(&parent_proc);
    thread_t *calling_thread = thread_get_current();

    // The child process shall have a unique process ID.
    // The child process ID also shall not match any active process group ID.
    // The child process shall have a different parent process ID, which shall be the process ID of the calling process.
    // The child process values of tms_utime, tms_stime, tms_cutime, and tms_cstime shall be set to 0.
    proc_allocate(parent_proc, &child_proc);
    
    proc_add(parent_proc, child_proc);

    // The child process shall have its own copy of the parent's file descriptors, except for those whose FD_CLOFORK flag is set (see fcntl()). Each of the child's file descriptors shall refer to the same open file description with the corresponding file descriptor of the parent.
    // The child process shall have its own copy of the parent's open directory streams. Each open directory stream in the child process may share directory stream positioning with the corresponding directory stream of the parent.
    // The child process shall have its own copy of the parent's message catalog descriptors.
    // The time left until an alarm clock signal shall be reset to zero, and the alarm, if any, shall be canceled; see alarm().
    // All semadj values shall be cleared.
    // Process-owned file locks set by the parent process shall not be inherited by the child process.
    // The set of signals pending for the child process shall be initialized to the empty set.
    // Interval timers shall be reset in the child process.
    // Any semaphores that are open in the parent process shall also be open in the child process.
    // The child process shall not inherit any address space memory locks established by the parent process via calls to mlockall() or mlock().
    // Memory mappings created in the parent shall be retained in the child process. MAP_PRIVATE mappings inherited from the parent shall also be MAP_PRIVATE mappings in the child, and any modifications to the data in these mappings made by the parent prior to calling fork() shall be visible to the child. Any modifications to the data in MAP_PRIVATE mappings made by the parent after fork() returns shall be visible only to the parent. Modifications to the data in MAP_PRIVATE mappings made by the child shall be visible only to the child.
    // For the SCHED_FIFO and SCHED_RR scheduling policies, the child process shall inherit the policy and priority settings of the parent process during a fork() function. For other scheduling policies, the policy and priority settings on fork() are implementation-defined.
    // Per-process timers created by the parent shall not be inherited by the child process.
    // The child process shall have its own copy of the message queue descriptors of the parent. Each of the message descriptors of the child shall refer to the same open message queue description as the corresponding message descriptor of the parent.
    // No asynchronous input or asynchronous output operations shall be inherited by the child process. Any use of asynchronous control blocks created by the parent produces undefined behavior.
    // Any locks held by any thread in the calling process that have been set to be process-shared shall not be held by the child process. For locks held by any thread in the calling process that have not been set to be process-shared, any attempt by the child process to perform any operation on the lock results in undefined behavior (regardless of whether the calling process is single-threaded or multi-threaded).
    // The initial value of the CPU-time clock of the child process shall be set to zero.
    vma_allocate(&child_proc->vma);
    vma_clone(child_proc->vma, parent_proc->vma);
    proc_clone(child_proc, parent_proc);

    // The initial value of the CPU-time clock of the single thread of the child process shall be set to zero.
    // A process shall be created with a single thread. If a multi-threaded process calls fork(), the new process shall contain a replica of the calling thread and its entire address space, possibly including the states of mutexes and other resources. Consequently, the application shall ensure that the child process only executes async-signal-safe operations until such time as one of the exec functions is successful.
    thread_t *child_proc_thread;
    thread_create_and_copy(calling_thread, child_proc, &child_proc_thread);

    thread_arch_set_frame(child_proc_thread, info->regs);
    thread_arch_set_return_val(child_proc_thread, 0);
    frame_arch_dump_frame(child_proc_thread->ctx.regs);

    proc_add_thread(child_proc, child_proc_thread);

    (*((pid_t *)out_val)) = child_proc->pid;
    RETURN_SUCCESSES();
}

SYSCALL_DEFINEN(proc_user_fork)
{
    ENTER_FUNC("%p", out_ret);
    return proc_user_fork(out_ret, info);
}
