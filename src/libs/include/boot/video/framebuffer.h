/*
 * File: framebuffer.h
 * File Created: 30 May 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 11 Jul 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <stdint.h>
#include "defs.h"

typedef enum
{
    FB_PIXEL_RGB,
    FB_PIXEL_BGR,     // GOP commonly returns this
    FB_PIXEL_BITMASK, // use shift fields
} fb_pixel_fmt_t;

typedef struct boot_framebuffer
{
    uint32_t mode;
    uint64_t addr;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint8_t bpp;
    uint8_t red_shift;
    uint8_t green_shift;
    uint8_t blue_shift;
    uint8_t red_size;
    uint8_t green_size;
    uint8_t blue_size;
    fb_pixel_fmt_t fmt;

} PACKED boot_framebuffer_t;
