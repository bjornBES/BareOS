/*
 * File: dd.c
 * File Created: 27 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 27 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/base/dd.h"
#include "drivers/base/bus.h"
#include "drivers/base/driver.h"

#include "dev/device.h"

#include "kerrno.h"

#define MODULE "dd"

typedef struct device_attach_data
{
    device_t *dev;
} device_attach_data_t;

status_t call_driver_probe(device_t *dev, driver_t *drv)
{
    status_t ret = 0;

    if (dev->bus->probe)
    {
        ret = dev->bus->probe(dev);
    }
    else if (drv->probe)
    {
        driver_probe_dev(drv, dev);
    }

    if (ret >= KERRNO_DEVICE_ERROR_BASE && ret < KERRNO_END_BASE)
    {
        trace_err(MODULE, "probe with driver %s rejects match %d\n", drv->name, ret);
    }

    switch (ret)
    {
        case KERRNO_SUCCESS :
            break;
        case KERRNO_PROBE_DEFER :
            /* Driver requested deferred probing */
            // dev_dbg(dev, "Driver %s requests probe deferral", drv->name);
            trace_err(MODULE, "Driver %s requests probe deferral\n", drv->name);
            break;
        default :
            /* driver matched but the probe failed */
            trace_err(MODULE, "probe with driver %s failed with error %d\n", drv->name, ret);
            // dev_err(dev, "probe with driver %s failed with error %d", drv->name, ret);
            break;
    }

    return ret;
}

status_t driver_probe_device(driver_t *drv, device_t *dev)
{

    if (dev->dead)
    {
        KERRNO_RETURN(KERRNO_DEVICE_NOT_EXIST, "\n");
    }
    
    if (dev->driver)
    {
        KERRNO_RETURN(KERRNO_DEV_ALREADY_DRIVER, "\n");
    }

    if (!dev_ready_to_probe(dev))
    {
        KERRNO_RETURN(KERRNO_PROBE_DEFER, "Device not ready to probe\n");
    }

    dev->driver = drv;

    status_t ret = call_driver_probe(dev, drv);
    if (ret != KERRNO_SUCCESS)
    {
        dev->driver = NULL;
        return ret;
    }
    return ret;
}

status_t device_try_attach_driver(driver_t *drv, void *_data)
{
    // ENTER_FUNC("%p, %p", drv, _data);
    device_attach_data_t *data = _data;
    device_t *dev = data->dev;

    status_t ret = drv->bus->match ? drv->bus->match(dev, drv) : KERRNO_UNSUCCESS;
    if (ret == KERRNO_PROBE_DEFER)
    {
        pr_debug("Device match requests probe deferral\n");
        return KERRNO_UNSUCCESS;
    }
    else if (ret)
    {
        pr_debug("Bus failed to match device: %d\n", ret);
        return KERRNO_UNSUCCESS;
    }
    

    ret = driver_probe_device(drv, dev);
    return ret;
}

status_t device_attach(device_t *dev)
{
    // ENTER_FUNC("%p", dev);
    device_attach_data_t data = {
        .dev = dev,
    };

    driver_t *drv = NULL;
    status_t ret = bus_for_each_driver(dev->bus, drv, &data, device_try_attach_driver);
    if (ret != KERRNO_SUCCESS)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_ENTRY_NOT_FOUND, "couldn't find a driver for %p\n", dev);
    }

    return ret;
}

status_t device_initial_probe(device_t *dev)
{
    return device_attach(dev);
}
