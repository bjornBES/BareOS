/*
 * File: blkdev.c
 * File Created: 13 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 13 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/block/blkdevt.h"

#include "debug/debug.h"

#include "dev/device.h"

#include "align.h"

#define MODULE "block-device"

status_t block_partition_read(device_t *dev, void *buf, size_t len, off_t off, ssize_t *size_out)
{
    ENTER_FUNC("%p, %p, count: %u, lba: %u, %p", dev, buf, len, off, size_out);
    
    device_t *parent_dev = dev->parent;
    blkdev_t *blk_dev = to_blkdev(dev);
    blkdev_t *parent_blk_dev = to_blkdev(parent_dev);
    
    sector_t sector_off = (ALIGN_2_UP(off, blk_dev->sector_size)) / blk_dev->sector_size;
    sector_t sector_count = (ALIGN_2_UP(len, blk_dev->sector_size)) / blk_dev->sector_size;
    
    ssize_t sector_count_out;
    // device_debug();
    status_t ret = parent_blk_dev->ops.read_sectors(parent_blk_dev, buf, sector_count, sector_off + blk_dev->sector_start, &sector_count_out);
    *size_out = sector_count_out * blk_dev->sector_size;

    return ret;
}

status_t block_partition_read_sectors(blkdev_t *blk_dev, void *buf, size_t count, off_t sector, ssize_t *size_out)
{
    ENTER_FUNC("%p, %p, count: %u, lba: %u, %p", blk_dev, buf, count, sector, size_out);

    blkdev_t *parent_blk_dev = blk_dev->parent;

    // trace_debug(MODULE, "dev->name == %s", blk_dev->dev.name);
    // trace_debug(MODULE, "blk_dev->ops.read_sectors == %p", blk_dev->ops.read_sectors);

    ssize_t sector_count_out;
    // device_debug();
    status_t ret = parent_blk_dev->ops.read_sectors(parent_blk_dev, buf, count, sector + blk_dev->sector_start, &sector_count_out);
    *size_out = sector_count_out * blk_dev->sector_size;

    return ret;
}

status_t block_register(blkdev_t *blk_dev, device_t *parent)
{
    ENTER_FUNC("%p, %p", blk_dev, parent);
    blk_dev->dev.ops.read = block_partition_read;
    blk_dev->ops.read_sectors = block_partition_read_sectors;

    blkdev_t *parent_blk_dev = to_blkdev(parent);
    blk_dev->parent = parent_blk_dev;
    
    device_t *dev = &blk_dev->dev;
    dev->devt = (device_id_t) {
        .major = parent->class->type,
        .device = parent->devt.device,
        .minor = DEV_AUTO_MIN,
    };
    dev->class = parent->class;

    device_set_name(dev, "%s.%u", parent->name, parent_blk_dev->partition_count);

    dev_set_no_driver(dev);
    return device_register_child(dev, parent);
}
