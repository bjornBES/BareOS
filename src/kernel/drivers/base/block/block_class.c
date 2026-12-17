/*
 * File: block_class.c
 * File Created: 15 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 15 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/block/blkdev.h"
#include "drivers/block/partition.h"

#include "drivers/base/class.h"

#include "dev/device.h"

#include "memory.h"

#include "kerrno.h"

#define MODULE "block-class"

status_t block_device_added(device_t *dev)
{
    ENTER_FUNC("%p", dev);

    blkdev_t *blk_dev = to_blkdev(dev);

    // trace_debug(MODULE, "blk_dev = %p\n", blk_dev);
    if (blk_dev == NULL)
    {
        KERRNO_RETURN(KERRNO_UNSUCCESS, "This is not a block device\n");
    }

    // trace_debug(MODULE, "block->flags = 0x%x | 0x%x", blk_dev->flags, FLAG_GET(blk_dev->flags, BLOCK_IS_PARTITION));
    if (FLAG_GET(blk_dev->flags, BLOCK_IS_PARTITION) == 0)
    {
        return part_detect(blk_dev);
    }

    return KERRNO_SUCCESS;
}
status_t block_device_removed(device_t *dev)
{
    ENTER_FUNC("%p", dev);

    FUNC_NOT_IMPLEMENTED();

    return KERRNO_SUCCESS;
}

const dev_class_t block_class = {
    .name = "block",
    .type = DEVICE_BLOCK,
    .device_added = block_device_added,
    .device_removed = block_device_removed,
    .devices = { 0 },
};

REGISTER_CLASS(block_class);

status_t block_device_create(blkdev_t **blk_dev_out)
{
    ENTER_FUNC("%p", blk_dev_out);
    blkdev_t *blk_dev = kzmalloc(sizeof(blkdev_t));
    device_t *dev = &blk_dev->dev;

    device_initialize(dev);

    dev_set_no_driver(dev);

    dev->class = &block_class;
    dev->devt = (device_id_t) {
        .major = block_class.type,
        .device = DEV_AUTO_DEV,
        .minor = DEV_AUTO_MIN,
    };

    *blk_dev_out = blk_dev; // FUCK ME NOW PLZ
    // - BjornBEs 28.10.2026 21:42
    // ... ok context i have been debugging this for about 1:30 HOURS
    // and i forgot to set the output.
    return KERRNO_SUCCESS;
}
