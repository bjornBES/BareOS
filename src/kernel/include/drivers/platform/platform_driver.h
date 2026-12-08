/*
 * File: platform_driver.h
 * File Created: 27 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 27 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "platform_dev.h"

struct platform_dev;

typedef struct platform_driver
{
    status_t (*probe)(struct platform_dev *platform_dev);
    void (*remove)(struct platform_dev *platform_dev);

    driver_t driver;
} platform_driver_t;

#define to_platform_driver(__drv)                                   \
    (__drv ? container_of(__drv, platform_driver_t, driver) : NULL)
