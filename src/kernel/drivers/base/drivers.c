/*
 * File: drivers.c
 * File Created: 25 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 25 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/base/driver.h"

#include "lists/list.h"

#include "init.h"

#include "kerrno.h"

#include "string.h"

#define MODULE       "driver"

#define to_driver(n) container_of(n, driver_t, node)

list_t driver_registry;

__init status_t drivers_initialize()
{
    list_initialize(&driver_registry);
    return KERRNO_SUCCESS;
}

CONSTRUCTOR_INITCALL(drivers_initialize);

status_t driver_register(driver_t *dri)
{
    ENTER_FUNC("%p", dri);
    status_t ret = list_push_tail(&driver_registry, &dri->node);
    if (ret != KERRNO_SUCCESS)
    {
        return KERRNO_UNSUCCESS;
    }
    return KERRNO_SUCCESS;
}

status_t driver_unregister(driver_t *dri)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

status_t driver_get(bus_type_t *bus, driver_t **out_drv)
{
    ENTER_FUNC("%p", bus);
    spinlock_acquire(&driver_registry.list_lock);
    list_node_t *node = driver_registry.head;
    while (node != NULL)
    {
        driver_t *dri = (driver_t *)container_of(node, driver_t, node);
        if (dri->bus == bus)
        {
            spinlock_release(&driver_registry.list_lock);
            *out_drv = dri;
            return KERRNO_SUCCESS;
        }
        node = node->next;
    }
    spinlock_release(&driver_registry.list_lock);
    return KERRNO_UNSUCCESS;
}

status_t driver_next(driver_t *current_drv, bus_type_t *bus, driver_t **out_drv)
{
    if (current_drv == NULL)
    {
        return driver_get(bus, out_drv);
    }

    spinlock_acquire(&driver_registry.list_lock);

    if (!current_drv->node.next)
    {
        spinlock_release(&driver_registry.list_lock);
        KERRNO_RETURN_NO_PRINT(KERRNO_PERMISSION_DENIED, "next driver is null\n");
    }

    list_node_t *curr = current_drv->node.next;
    do
    {
        current_drv = to_driver(curr);
        if (current_drv && current_drv->bus == bus)
        {
            break;
        }
        curr = curr->next;
    } while (curr);

    if (!curr)
    {
        spinlock_release(&driver_registry.list_lock);
        KERRNO_RETURN_NO_PRINT(KERRNO_PERMISSION_DENIED, "next driver is null\n");
    }

    *out_drv = current_drv;

    spinlock_release(&driver_registry.list_lock);
    return KERRNO_SUCCESS;
}

status_t driver_probe_dev(driver_t *drv, device_t *dev)
{
    if (!dev_ready_to_probe(dev))
    {
        KERRNO_RETURN(KERRNO_PROBE_DEFER, "Device not ready to probe\n");
    }

    status_t ret = 0;
    drv->probe(dev);
    KERRNO_CHECK_AND_RETURN(ret);
    return KERRNO_SUCCESS;
}

status_t driver_unbind_dev(driver_t *drv, device_t *dev)
{
    if (drv->remove)
    {
        status_t ret = drv->remove(dev);
        if (ret)
        {
            LOG_RETURN(ret);
        }
        return ret;
    }
    return KERRNO_SUCCESS;
}
