/*
 * File: unistd.h
 * File Created: 01 May 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 01 Jul 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <types.h>
#include <pledge/pledge_uapi.h>

ssize_t read(fd_t fd, void *buf, size_t len);
ssize_t write(fd_t fd, const void *buf, size_t len);
pid_t getpid();
pid_t fork();
void pledge(pledge_flags_t pledge_mask);
int execve(const char *filename, const char *argv[], const char *envp[]);
void _exit(int status);
