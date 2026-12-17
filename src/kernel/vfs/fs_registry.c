/*
 * File: fs_registry.c
 * File Created: 29 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 29 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "vfs/fs_registry.h"
#include "vfs/vfs_internals.h"

#include "lists/list.h"
#include "lists/hash.h"

#include "memory.h"
#include "kerrno.h"
#include "config.h"

#define MODULE "vfs-fs"

hash_map_t *hash;
list_t fs_list;

status_t vfs_fs_init()
{
    list_initialize(&fs_list);
    status_t ret = hash_map_create(&hash, CONFIG_INITIAL_FS_SIZE);
    if (ret != KERRNO_SUCCESS)
    {
        return ret;
    }
    return KERRNO_SUCCESS;
}

POSTCORE_INITCALL(vfs_fs_init);

status_t vfs_fs_register(filesystem_t *fs)
{
    ENTER_FUNC("%p", fs);
    status_t ret = hash_insert(hash, fs->name, fs);
    if (ret != KERRNO_SUCCESS)
    {
        return ret;
    }
    // trace_debug(MODULE, "hash add returned %u\n", ret);
    ret = ADD_THIS_TO_LIST(fs_list, fs);
    if (ret != KERRNO_SUCCESS)
    {
        return ret;
    }
    // trace_debug(MODULE, "list add returned %u\n", ret);
    return KERRNO_SUCCESS;
}

status_t vfs_fs_find(const char *name, filesystem_t **out_fs)
{
    hash_node_t *hash_node;
    status_t ret = hash_search(hash, (char *)name, &hash_node);
    if (ret != KERRNO_SUCCESS)
    {
        return ret;
    }
    *out_fs = hash_node->value;
    return KERRNO_SUCCESS;
}

status_t vfs_fs_probe(device_t *dev, filesystem_t **out_fs)
{
    ENTER_FUNC("%p, %p", dev, out_fs);
    if (!fs_list.has_initialize)
    {
        KERRNO_RETURN(KERRNO_NOT_INITIALIZED, "list has not been initialized\n");
    }

    list_node_t *node = fs_list.tail;
    while (node)
    {
        filesystem_t *fs = to_filesystem_t(node);
        // trace_debug(MODULE, "fs = %p\n", fs);
        if (fs->probe == NULL)
        {
            trace_err(MODULE, "%s doesn't have probe set\n", fs->name);
            node = node->prev;
            continue;
        }
        // trace_debug(MODULE, "fs->probe = %p\n", fs->probe);
        if (fs->probe(dev) == KERRNO_SUCCESS)
        {
            // trace_debug(MODULE, "found fs = %p\n", fs);
            *out_fs = fs;
            return KERRNO_SUCCESS;
        }
        // trace_debug(MODULE, "node = %p\n", node);
        node = node->prev;
    }
    KERRNO_RETURN_NO_PRINT(KERRNO_ENTRY_NOT_FOUND, "Didn't find any file systems that could do that\n");
    // return KERRNO_ENTRY_NOT_FOUND;
}
