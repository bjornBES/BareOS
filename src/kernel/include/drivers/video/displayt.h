/*
 * File: displayt.h
 * File Created: 20 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 20 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "video_framebuffer.h"

#include "lists/list_node.h"

#include "dev/devicet.h"
#include "drivers/video/console/kernel_fontt.h"

#include <types.h>

struct display_device;

typedef struct display_driver
{
    const char *name; // "bochs", "firmware-fb"
    
    status_t (*get_current_mode)(struct display_device *display_dev, display_mode_t *mode);
    status_t (*enum_mode)(struct display_device *display_dev, uint32_t index, display_mode_t *out);
    status_t (*check_mode)(struct display_device *display_dev, const display_mode_t *mode);
    status_t (*set_mode)(struct display_device *display_dev, const display_mode_t *mode);                  // optional

    status_t (*flush)(struct display_device *display_dev, uint32_t x, uint32_t y, uint32_t w, uint32_t h); // optional
    status_t (*release)(struct display_device *display_dev);                                               // handoff / unregister

} display_driver_t;

typedef struct display_device
{
    device_t dev;
    LIST_ENTRY_THIS();

#if CONFIG_FRAMEBUFFER_CONSOLE_LEGACY_ACCELERATION == 1
    uint16_t scrollmode; /* Scroll Method, use fb_scrollmode() */
#endif
    int y_scroll;        /* Hardware scrolling */
    int virtual_rows;    /* number of virtual rows */

    const display_driver_t *driver;

    video_framebuffer_t frame_buffer;
    framebuffer_screen_info_t screen_info;
    int priority; // firmware = 0, native driver = higher

    font_t *font_data;

    void *priv;
} display_device_t;

