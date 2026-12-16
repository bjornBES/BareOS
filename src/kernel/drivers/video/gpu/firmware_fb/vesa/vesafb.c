/*
 * File: vesafb.c
 * File Created: 13 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 13 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/platform/platform_driver.h"
#include "drivers/platform/platform.h"

#include "drivers/video/display.h"

#include "resource/resource.h"

#include "mm/ioremap.h"

#include "memory.h"

#include "kerrno.h"

#include <boot/params.h>

#define DRV_NAME "vesafb"

#define MODULE   "vesafb"

typedef struct vesa_device
{
    vaddr_t fb_map;
    paddr_t fb_base;
    vaddr_t fb_size;
    unsigned long qext_size;

    /* mode */
    boot_framebuffer_t mode;
} vesa_device_t;

extern boot_params_t *main_boot_params;

status_t vesa_set_mode(display_device_t *display_dev, const display_mode_t *mode)
{
    ENTER_FUNC("%p, %p", display_dev, mode);

    // display_dev->frame_buffer.

    return KERRNO_NOT_SUPPORTED;
}

status_t vesa_get_mode(display_device_t *display_dev, display_mode_t *mode)
{
    ENTER_FUNC("%p, %p", display_dev, mode);
    vesa_device_t *vesa_dev = display_dev->priv;

    mode->mode_x_res = vesa_dev->mode.width;
    mode->mode_y_res = vesa_dev->mode.height;

    return KERRNO_SUCCESS;
}

status_t vesa_enum_mode(display_device_t *display_dev, uint32_t index, display_mode_t *out)
{
    if (index >= 1)
    {
        KERRNO_RETURN(KERRNO_ENTRY_NOT_FOUND, "\n");
    }
    vesa_device_t *vesa_dev = display_dev->priv;

    (*out).mode_x_res = vesa_dev->mode.width;
    (*out).mode_y_res = vesa_dev->mode.height;

    return KERRNO_SUCCESS;
}

static display_driver_t vesa_video_device = {
    .name = DRV_NAME,
    .get_current_mode = vesa_get_mode,
    .set_mode = vesa_set_mode,
};

status_t vesafb_probe(platform_device_t *pdev)
{
    ENTER_FUNC("%p", pdev);

    boot_framebuffer_t *fb = pdev->platform_data;
    trace_info(MODULE, "vesa fb @ %p %ux%ux%u\n", fb->addr, fb->width, fb->height, fb->bpp);

    size_t fb_size = (size_t)fb->pitch * fb->height;

    pdev->num_resources = 1;
    pdev->resource = kzmalloc(sizeof(resource_t) * 1);
    resource_request(&mem_space.root, &pdev->resource[0], fb->addr, fb->addr + fb_size, "framebuffer", RES_TYPE_PLATFORM_FIXED, RES_FLAG_NONE);

    vesa_device_t *vesa_dev = kzmalloc(sizeof(vesa_device_t));
    ioremap(fb->addr, fb_size, &vesa_dev->fb_map);
    vesa_dev->fb_base = fb->addr;
    vesa_dev->fb_size = fb_size;
    memcpy(&vesa_dev->mode, fb, sizeof(boot_framebuffer_t));

    display_device_t *display_dev = display_create();
    display_dev->driver = &vesa_video_device;
    display_dev->priority = 0;

    display_dev->screen_info.scr_info_x_res = fb->width;
    display_dev->screen_info.scr_info_y_res = fb->height;
    display_dev->screen_info.scr_info_bpp = fb->bpp;

    display_dev->frame_buffer.addr = vesa_dev->fb_map;
    display_dev->frame_buffer.phys_addr = fb->addr;
    display_dev->frame_buffer.bpp = fb->bpp;
    display_dev->frame_buffer.current_mode.mode_x_res = fb->width;
    display_dev->frame_buffer.current_mode.mode_y_res = fb->height;
    display_dev->frame_buffer.pitch = fb->pitch;
    display_dev->frame_buffer.size = fb_size;
    display_dev->frame_buffer.blue_shift = fb->blue_shift;
    display_dev->frame_buffer.green_shift = fb->green_shift;
    display_dev->frame_buffer.red_shift = fb->red_shift;
    display_dev->frame_buffer.blue_mask = (1 << fb->blue_size) - 1;
    display_dev->frame_buffer.green_mask = (1 << fb->green_size) - 1;
    display_dev->frame_buffer.red_mask = (1 << fb->red_size) - 1;

    device_set_name(&display_dev->dev, "firmware_fb");

    display_dev->priv = vesa_dev;

    display_register(display_dev);

    return KERRNO_SUCCESS;
}

void vesafb_remove(platform_device_t *pdev)
{
}

platform_driver_t vesafb_driver = {
    .driver = {
        .name = "vesa-framebuffer",
    },
    .probe = vesafb_probe,
    .remove = vesafb_remove,
};

status_t vesa_init()
{
    platform_device_t *vesa_dev = kzmalloc(sizeof(platform_device_t));
    {
        vesa_dev->name = "vesa-framebuffer";
        vesa_dev->platform_data = &main_boot_params->video_entry;
    }

    platform_register_driver(&vesafb_driver);

    return platform_device_register(vesa_dev);
}

ARCHDONE_INITCALL(vesa_init);
