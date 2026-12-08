/*
 * File: platform_class.c
 * File Created: 08 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 08 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/platform/platform.h"

#include "drivers/base/class.h"

#include "kerrno.h"

status_t platform_device_added(device_t *dev)
{
    return KERRNO_SUCCESS;
}

status_t platform_device_removed(device_t *dev)
{
    return KERRNO_SUCCESS;
}

const dev_class_t platform_class = {
    .name = "platform",
    .type = DEVICE_PLATFORM,
    .device_added = platform_device_added,
    .device_removed = platform_device_removed,
};

REGISTER_CLASS(platform_class);
