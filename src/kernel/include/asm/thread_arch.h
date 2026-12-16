/*
 * File: thread_arch.h
 * File Created: 21 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 21 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "thread/threadt.h"

#include <types.h>

vaddr_t thread_arch_ctx_init(thread_t *thread, thread_func_t entry, vaddr_t kstack, uintptr_t arg);
vaddr_t thread_arch_user_ctx_init(thread_t *thread, vaddr_t entry, vaddr_t kstack, vaddr_t ustack, uint64_t arg);
status_t thread_arch_set_frame(thread_t *thread, intr_frame_t *frame);
status_t thread_arch_set_return_val(thread_t *thread, reg_t value);
