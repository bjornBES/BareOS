/*
 * File: display_mode.h
 * File Created: 15 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 15 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include <types.h>


#define FBINFO_HWACCEL_DISABLED 0x0002
#define FBINFO_VIRTFB           0x0004 /* FB is System RAM, not device. */
#define FBINFO_PARTIAL_PAN_OK   0x0040 /* otw use pan only for double-buffering */
#define FBINFO_READS_FAST       0x0080 /* soft-copy faster than rendering */

#define FBINFO_HWACCEL_NONE		0x0000
#define FBINFO_HWACCEL_COPYAREA		0x0100 /* required */
#define FBINFO_HWACCEL_FILLRECT		0x0200 /* required */
#define FBINFO_HWACCEL_IMAGEBLIT	0x0400 /* required */
#define FBINFO_HWACCEL_ROTATE		0x0800 /* optional */
#define FBINFO_HWACCEL_XPAN		0x1000 /* optional */
#define FBINFO_HWACCEL_YPAN		0x2000 /* optional */
#define FBINFO_HWACCEL_YWRAP		0x4000 /* optional */

#define FBINFO_MISC_TILEBLITTING       0x20000 /* use tile blitting */

status_t display_mode_set(display_device_t *display_dev, display_mode_t *m);
status_t display_mode_set_default(display_device_t *display_dev);

status_t display_mode_find_best_mode(display_device_t *display_dev, framebuffer_screen_info_t *screen_info, display_mode_t *out_mode);
void display_mode_videomode_to_screen_info(framebuffer_screen_info_t *screen_info, display_mode_t *mode);
