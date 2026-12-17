/*
 * File: block_queue.c
 * File Created: 16 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "sched/sched.h"
#include "sched/block_queue.h"
#include "sched/sched_internet.h"

#include "sync/semaphore.h"

#include "thread/thread.h"

#include "debug/debug.h"

#define MODULE "sched-queue"

status_t sched_block(block_queue_t *queue)
{
    ENTER_FUNC("%p", queue);
    thread_t *self = current_thread;
    
    spinlock_acquire(&queue->lock);
    list_push_tail(&queue->queue, &THIS_NODE(self));
    spinlock_release(&queue->lock);

    self->state = THREAD_BLOCKED;
    self->in_queue = 1;

    return sched_yield();
}

void sched_wake_one(block_queue_t *queue)
{
    spinlock_acquire(&queue->lock);
    list_node_t *n;
    status_t ret = list_pop_head(&queue->queue, &n);
    spinlock_release(&queue->lock);

    if (ret)
    {
        return;
    }

    if (!n)
    {
        return;
    }

    thread_t *t = to_thread(n);
    if (t->state == THREAD_REMAINS)
    {
        sched_thread_reap(t);
        return;
    }
    t->in_queue = 0;
    t->state = THREAD_READY;
    sched_add(t); // back through the algorithm's enqueue(), on whatever CPU fits
}
