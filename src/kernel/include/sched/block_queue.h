/*
 * File: block_queue.h
 * File Created: 13 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 13 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "block_queuet.h"

#include "sync/spinlock.h"
#include "lists/list_node.h"

status_t sched_block(block_queue_t *queue);
void sched_wake_one(block_queue_t *queue);
