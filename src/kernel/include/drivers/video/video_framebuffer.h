/*
 * File: video_framebuffer.h
 * File Created: 20 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 20 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <types.h>

typedef enum
{
    FB_FMT_XRGB8888,
    FB_FMT_BGRX8888,
    FB_FMT_RGB888,
    FB_FMT_UNKNOWN,
} framebuffer_format_t;

typedef struct display_mode
{
    const char *mode_name;
    uint32_t mode_refresh;

    uint32_t mode_x_res;
    uint32_t mode_y_res;
    uint32_t mode_pixclock;
    uint32_t mode_left_margin;
    uint32_t mode_right_margin;
    uint32_t mode_upper_margin;
    uint32_t mode_lower_margin;
    uint32_t mode_hsync_len;
    uint32_t mode_vsync_len;
    
} display_mode_t;

typedef struct framebuffer_screen_info
{
    /* visible resolution */
    uint32_t scr_info_x_res;
    uint32_t scr_info_y_res;

    /* virtual resolution */
    uint32_t scr_info_x_res_virt;
    uint32_t scr_info_y_res_virt;

    /* offset from virtual to visible resolution */
    uint32_t scr_info_x_offset;
    uint32_t scr_info_y_offset;

    uint32_t scr_info_bpp;

    uint32_t scr_info_pixclock;
    uint32_t scr_info_left_margin;
    uint32_t scr_info_right_margin;
    uint32_t scr_info_upper_margin;
    uint32_t scr_info_lower_margin;
    uint32_t scr_info_hsync_len;
    uint32_t scr_info_vsync_len;

} framebuffer_screen_info_t;

typedef struct video_framebuffer
{
    vaddr_t addr;
    paddr_t phys_addr;
    size_t size;

    display_mode_t current_mode;

    uint32_t pitch;
    uint8_t bpp;

    framebuffer_format_t format;

    uint8_t red_shift;
    uint8_t green_shift;
    uint8_t blue_shift;
    uint8_t resv_shift;

    uint8_t red_mask;
    uint8_t green_mask;
    uint8_t blue_mask;
    uint8_t resv_mask;

    uint8_t red_size;
    uint8_t green_size;
    uint8_t blue_size;
    uint8_t resv_size;

    framebuffer_screen_info_t screen_info;
} video_framebuffer_t;
