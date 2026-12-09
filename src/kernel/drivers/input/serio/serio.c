/*
 * File: serio.c
 * File Created: 26 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 26 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/input/serio/serio.h"

#include "drivers/base/class.h"

#include "dev/device.h"
#include "dev/dev_console.h"

#include "sync/mutex.h"

#include "kerrno.h"
#include "memory.h"

list_t serio_list;

status_t serio_constr()
{
    list_initialize(&serio_list);
    return KERRNO_SUCCESS;
}

CONSTRUCTOR_INITCALL(serio_constr);

INTERNAL void serio_add_port(serio_dev_t *serio)
{
    serio_dev_t *parent = serio->parent;
    device_t *parent_dev = NULL;
    status_t ret;

    if (parent)
    {
        parent_dev = &parent->dev;
        // guard(serio_pause_rx)(parent);

        list_push_tail(&parent->children, &serio->child_node);
    }

    ADD_THIS_TO_LIST(serio_list, serio);

    if (serio->start)
    {
        serio->start(serio);
    }

    ret = device_register_id(&serio->dev, &(device_info_t) {
        .dev_id = {
            .major = serio->dev.devt.major,
            .device = serio->dev.devt.device,
            .minor = DEV_AUTO_MIN,
        },
        .init_name = "\0",
        .parent = parent_dev,
    });
    if (ret)
    {
        dev_err(&serio->dev, "device_add() failed for %s (%s), ret: %d", serio->phys, serio->name, ret);
    }
}

status_t serio_device_added(device_t *dev)
{
    return KERRNO_SUCCESS;
}

status_t serio_device_removed(device_t *dev)
{
    return KERRNO_SUCCESS;
}

static const dev_class_t i8042_class = {
    .name = "serio",
    .type = DEVICE_SERIAL_IO,
    .device_added = serio_device_added,
    .device_removed = serio_device_removed,
};
REGISTER_CLASS(i8042_class);

status_t serio_release_port(device_t *dev)
{
    serio_dev_t *serio = to_serio_port(dev);

    return kfree(serio);
}

INTERNAL void serio_init_port(serio_dev_t *serio)
{
    list_initialize(&serio->children);
    // INIT_LIST_HEAD(&serio->node);
    // INIT_LIST_HEAD(&serio->child_node);
    // INIT_LIST_HEAD(&serio->children);
    // spin_lock_init(&serio->lock);
    mutex_init(&serio->drv_mutex);
    device_initialize(&serio->dev);
    class_get_next_device(&i8042_class, &serio->serio_number);
    device_set_name(&serio->dev, "serio%lu", serio->serio_number);
    serio->dev.class = &i8042_class;
    // serio->dev.bus = &serio_bus;
    serio->dev.ops.release = serio_release_port;
    if (serio->parent)
    {
        serio->dev.parent = &serio->parent->dev;
        serio->depth = serio->parent->depth + 1;
    }
    else
    {
        serio->parent = NULL;
        serio->dev.parent = NULL;
        serio->depth = 0;
    }
    // lockdep_set_subclass(&serio->lock, serio->depth);
}

status_t serio_register_port(serio_dev_t *serio)
{
    serio_init_port(serio);
    serio_add_port(serio);
    return KERRNO_SUCCESS;
}
