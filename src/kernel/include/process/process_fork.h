/*
 * File: process_fork.h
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

status_t proc_clone(process_t *dest, process_t *src);

status_t proc_spawn(process_t *parent, process_t *child);

status_t proc_vfork(process_t *parent, process_t *child);