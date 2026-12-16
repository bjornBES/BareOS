/*
 * File: process_exec.h
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include "processt.h"

status_t proc_exec(process_t *proc, const char *path, char *argv[], char *envp[]);
status_t proc_kernel_execve(process_t *proc, const char *path, char *argv[], char *envp[], thread_t **out_thread);
