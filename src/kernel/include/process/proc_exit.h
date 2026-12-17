/*
 * File: proc_exit.h
 * File Created: 17 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 17 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include "processt.h"

status_t proc_do_exit(uint32_t code, process_t *proc, int32_t suberror);