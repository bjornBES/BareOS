/*
 * File: process.h
 * File Created: 04 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 04 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "processt.h"

status_t proc_page_fault(mmu_fault_info_t *info);

status_t process_find_child(process_t *parent, pid_t child_pid, process_t **out_proc);

void process_terminate(process_t *proc, int32_t suberror);

status_t proc_allocate(process_t *parent, process_t **out_proc);
status_t process_release(process_t *proc);

status_t proc_add(process_t *parent, process_t *child);
status_t proc_add_thread(process_t *proc, thread_t *t);
status_t proc_run(process_t *proc);

status_t process_get_current(process_t **out_proc);
