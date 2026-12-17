/*
 * File: wait.h
 * File Created: 10 May 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 May 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once
#include <types.h>

#define WNOHANG    1
#define WUNTRACED  2

#define WSTOPPED   2
#define WEXITED    4
#define WCONTINUED 8
#define WNOWAIT    0x1000000

pid_t waitpid(pid_t pid, int *wstatus, int options);