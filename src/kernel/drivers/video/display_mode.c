/*
 * File: display_mode.c
 * File Created: 25 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 25 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/video/display.h"

#include "sync/spinlock.h"

#include "kerrno.h"

#include "math.h"

#define MODULE "display-mode"

typedef struct
{
    uint32_t bpp_penalty; // 0 = exact bpp match
    uint32_t too_small;   // 1 if smaller than requested in either dimension
    uint64_t aspect;      // aspect ratio mismatch (cross-multiplied, no division)
    uint64_t dist;        // squared pixel distance in width/height
} mode_score_t;

spinlock_t mode_lock = {0};

INTERNAL status_t apply_mode(display_device_t *display_dev, const display_mode_t *m)
{
    if (!display_dev->driver->set_mode)
    {
        // firmware fb: keeps its native mode, not an error
        return KERRNO_SUCCESS;
    }
    return display_dev->driver->set_mode(display_dev, m);
}

status_t display_mode_set(display_device_t *display_dev, display_mode_t *m)
{
    spinlock_acquire(&mode_lock);
    display_mode_t old = display_dev->frame_buffer.current_mode; // copy before touching anything
    status_t r = apply_mode(display_dev, m);
    if (r)
    {
        if (r == KERRNO_NOT_SUPPORTED)
        {
            display_dev->driver->get_current_mode(display_dev, &display_dev->frame_buffer.current_mode);
            spinlock_release(&mode_lock);
            return KERRNO_SUCCESS;
        }
        r = apply_mode(display_dev, &old); // best effort: put the hardware back too
        spinlock_release(&mode_lock);
        return r;
    }
    spinlock_release(&mode_lock);
    return display_notify_listeners(display_dev, DISPLAY_NOTIFY_EVENT_MODE_CHANGE);
}

status_t display_mode_set_default(display_device_t *display_dev)
{
    display_mode_t _default = (display_mode_t) {.mode_x_res = 1280, .mode_y_res = 1024};
    return display_mode_set(display_dev, &_default);
}

INTERNAL uint64_t area(const display_mode_t *m)
{
    return (uint64_t)m->mode_x_res * m->mode_y_res;
}

INTERNAL mode_score_t score_mode(const display_mode_t *m, uint32_t w, uint32_t h)
{
    mode_score_t s;

    s.too_small = (m->mode_x_res < w || m->mode_y_res < h);
    s.aspect = absdiff((uint64_t)m->mode_x_res * h, (uint64_t)w * m->mode_y_res);

    uint64_t dw = absdiff(m->mode_x_res, w);
    uint64_t dh = absdiff(m->mode_y_res, h);
    s.dist = dw * dw + dh * dh;

    return s;
}

INTERNAL status_t score_cmp(const mode_score_t *a, const mode_score_t *b)
{
    if (a->bpp_penalty != b->bpp_penalty)
    {
        return a->bpp_penalty < b->bpp_penalty ? -1 : 1;
    }
    if (a->too_small != b->too_small)
    {
        return a->too_small < b->too_small ? -1 : 1;
    }
    if (a->aspect != b->aspect)
    {
        return a->aspect < b->aspect ? -1 : 1;
    }
    if (a->dist != b->dist)
    {
        return a->dist < b->dist ? -1 : 1;
    }
    return 0;
}

status_t display_mode_find_best_mode(display_device_t *d, framebuffer_screen_info_t *screen_info, display_mode_t *out_mode)
{
    display_mode_t m;
    display_mode_t best;
    mode_score_t best_score;
    int have = 0;

    if (d->driver->enum_mode)
    {
        for (uint32_t i = 0; d->driver->enum_mode(d, i, &m) == 0; i++)
        {
            if (d->driver->check_mode(d, &m))
            {
                continue;
            }
            if (m.mode_x_res == screen_info->scr_info_x_res && m.mode_y_res == screen_info->scr_info_y_res)
            {
                *out_mode = m;
                return KERRNO_SUCCESS;
            }

            mode_score_t s = score_mode(&m, screen_info->scr_info_x_res, screen_info->scr_info_y_res);
            int c = have ? score_cmp(&s, &best_score) : -1;

            // tie: prefer the larger mode
            if (c < 0 || (c == 0 && area(&m) > area(&best)))
            {
                best = m;
                best_score = s;
                have = 1;
            }
        }

        if (!have)
        {
            KERRNO_RETURN(KERRNO_ENTRY_NOT_FOUND, "\n"); // caller keeps the current mode
        }

        *out_mode = best;
        return 0;
    }
    else
    {
        return d->driver->get_current_mode(d, out_mode);
    }
}

void display_mode_videomode_to_screen_info(framebuffer_screen_info_t *screen_info, display_mode_t *mode)
{
    log_info(MODULE, "enter %s", __FUNCTION__);
    screen_info->scr_info_x_res = mode->mode_x_res;
    screen_info->scr_info_y_res = mode->mode_y_res;
    screen_info->scr_info_x_res_virt = mode->mode_x_res;
    screen_info->scr_info_y_res_virt = mode->mode_y_res;
    screen_info->scr_info_x_offset = 0;
    screen_info->scr_info_y_offset = 0;
    screen_info->scr_info_pixclock = mode->mode_pixclock;
    screen_info->scr_info_left_margin = mode->mode_left_margin;
    screen_info->scr_info_right_margin = mode->mode_right_margin;
    screen_info->scr_info_upper_margin = mode->mode_upper_margin;
    screen_info->scr_info_lower_margin = mode->mode_lower_margin;
    screen_info->scr_info_hsync_len = mode->mode_hsync_len;
    screen_info->scr_info_vsync_len = mode->mode_vsync_len;
    // screen_info->sync = mode->sync;
    // screen_info->vmode = mode->vmode & FB_VMODE_MASK;
}
