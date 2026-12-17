/*
 * File: block_queuet.h
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include "sync/spinlock.h"
#include "lists/list_node.h"

typedef struct block_queue
{
    list_t queue;
    spinlock_t lock;
} block_queue_t;
