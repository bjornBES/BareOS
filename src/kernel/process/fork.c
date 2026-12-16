/*
 * File: fork.c
 * File Created: 04 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 04 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include "process/process_fork.h"
#include "process/process.h"

#include "mm/vma/vma.h"

#include "vfs/vfs.h"
#include "vfs/vfs_table.h"

#include "kerrno.h"

#include "memory.h"

#define MODULE "process-fork"

status_t proc_clone(process_t *dest, process_t *src)
{
    memcpy(&dest->loader_data, &src->loader_data, sizeof(loader_data_t));
    dest->pledged = src->pledged;
    dest->pledge_mask = src->pledge_mask;
    dest->pid_blk = src->pid_blk;
    dest->user = src->user;
    memcpy(dest->path, src->path, CONFIG_MAX_PATH_LENGTH);
    memcpy(dest->volume, src->volume, CONFIG_MAX_VOLUME_LENGTH);
    vfs_clone_node(&src->fd_table, &dest->fd_table);

    return KERRNO_SUCCESS;
}

status_t proc_fork(process_t *parent, process_t *child)
{
    vma_allocate(&child->vma);
    vma_clone(child->vma, parent->vma);
    
    proc_clone(child, parent);
    
    proc_add(parent, child);
    
    vfs_clone_node(&parent->fd_table, &child->fd_table);
    
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

status_t proc_vfork(process_t *parent, process_t *child)
{
    child->vma = kzmalloc(sizeof(vma_memory_t));
    proc_clone(child, parent);

    proc_add(parent, child);

    vfs_clone_node(&parent->fd_table, &child->fd_table);

    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

status_t proc_spawn(process_t *parent, process_t *child)
{
    vma_allocate(&child->vma);
    vma_std_spaces(child->vma);

    if (parent)
    {
        proc_add(parent, child);
        vfs_clone_node(&parent->fd_table, &child->fd_table);
    }
    return KERRNO_SUCCESS;
}
