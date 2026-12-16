/*
 * File: bus.c
 * File Created: 25 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 25 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/base/bus.h"
#include "drivers/base/driver.h"
#include "drivers/base/dd.h"

#include "lists/list.h"

#include "init.h"

#include "kerrno.h"

#define MODULE "bus"

list_t bus_registry;

__init status_t bus_initialize()
{
    list_initialize(&bus_registry);
    return KERRNO_SUCCESS;
}

CONSTRUCTOR_INITCALL(bus_initialize);

status_t bus_register(bus_type_t *bus)
{
    status_t ret = list_push_tail(&bus_registry, &bus->node);
    if (ret != KERRNO_SUCCESS)
    {
        return KERRNO_UNSUCCESS;
    }
    return KERRNO_SUCCESS;
}

status_t bus_for_each_driver(bus_type_t *bus, driver_t *curr, void *data, status_t (*func)(driver_t *, void *))
{
    ENTER_FUNC("%p, %p, %p, %p", bus, curr, data, func);
    status_t state = KERRNO_UNSUCCESS;
    driver_t *next;
    do
    {
        state = driver_next(curr, bus, &next);
        // trace_debug(MODULE, "next = %p", next);
        // trace_debug(MODULE, "curr = %p", curr);
        // trace_debug(MODULE, "state = %u", state);
        curr = next;
        if (state || curr == NULL)
        {
            break;
        }
        state = func(curr, data);
        // trace_debug(MODULE, "state = %i", state);
    }  while (state == KERRNO_UNSUCCESS);
    return state;
}

status_t bus_probe_device(device_t *dev)
{
    status_t ret = 0;
    ret = device_initial_probe(dev);

/*     dev->bus->probe(dev);
    trace_info(MODULE, "device %p needs a driver", dev);
    driver_t *drv = driver_get(dev->bus);
    if (drv != NULL)
    {
        trace_debug(MODULE, "got driver %p", drv);
        trace_debug(MODULE, "got driver %s", drv->name);
        if (dev->bus->match(dev, drv) == KERRNO_SUCCESSES)
        {
            driver_call_probe();
            drv->probe(dev);
            return KERRNO_UNSUCCESS;
        }
    } */

    return ret;
}

status_t bus_remove_device(device_t *dev)
{
    if (dev->bus)
    {
        status_t ret = dev->bus->remove(dev);
        dev->bus = NULL;
        return ret;
    }

    IMPLEMENTED_QUICK_AND_DIRTY();
    KERRNO_RETURN(KERRNO_DONT_DO_THAT, "\n");
}