/*
 * File: fbcon.c
 * File Created: 25 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 25 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/video/console/fbcon/fbcon.h"
#include "drivers/video/console/font_psf.h"

#include "drivers/video/display.h"

#include "drivers/tty/vt/vt.h"
#include "drivers/tty/vt/vt_buffer.h"

#include "init.h"

#include "memory.h"

#include "string.h"

#include "kerrno.h"

#include "math.h"

#include <array.h>

#define FB_MAX                32

#define MODULE                "fbcon"

#define advance_row(p, delta) (vt_cell_t *)(((vaddr_t)(p)) + (delta) * vc->vc_size_row)

#define divides(a, b)         ((!(a) || (b) % (a)) ? 0 : 1)

static unsigned int first_fb_vc = 0;
static unsigned int last_fb_vc = MAX_CONSOLES - 1;

static display_device_t *fb_display[MAX_CONSOLES];

static video_framebuffer_t *fbcon_registered_fb[FB_MAX];
static int fbcon_num_registered_fb;

static int con2fb_map[MAX_CONSOLES];

// font_t *default_font;

INTERNAL void fbcon_display_to_var(framebuffer_screen_info_t *var, display_device_t *disp)
{
    // display_mode_videomode_to_screen_info(var, disp->mode);
    var->scr_info_x_res_virt = disp->screen_info.scr_info_x_res_virt;
    var->scr_info_y_res_virt = disp->screen_info.scr_info_y_res_virt;
    var->scr_info_bpp = disp->screen_info.scr_info_bpp;
    // var->grayscale = disp->grayscale;
    // var->nonstd = disp->nonstd;
    // var->accel_flags = disp->accel_flags;
    // var->height = disp->height;
    // var->width = disp->width;
    // var->red = disp->red;
    // var->green = disp->green;
    // var->blue = disp->blue;
    // var->transp = disp->transp;
    // var->rotate = disp->rotate;
}

INTERNAL video_framebuffer_t *fbcon_info_from_console(int console)
{
    // int fb = con2fb_map[console];
    // if (fb < 0 || fb >= ARRAY_SIZE(fbcon_registered_fb))
    // {
    //     return NULL;
    // }

    return fbcon_registered_fb[console];
}

// copies the overlap
INTERNAL status_t fbcon_resize_grid(uint32_t cols, uint32_t rows)
{
    ENTER_FUNC("%u, %u", cols, rows);
    // if (size.cols == cols && size.rows == rows && text_buffer != NULL)
    // {
    //     return KERRNO_SUCCESSES;
    // }

    // size.cols = cols;
    // size.rows = rows;
    return KERRNO_SUCCESS;
}

// recompute cols/rows
INTERNAL status_t fbcon_bind_surface(const video_framebuffer_t *fb)
{
    ENTER_FUNC("%p", fb);
    // active_fb = fb;
    // return fbcon_resize_grid(fb->width / vc->current_font->width, fb->height / vc->current_font->height);
    return KERRNO_UNSUCCESS;
}

// display_listener_t: primary changed or its mode changed.
INTERNAL status_t fbcon_on_display_change(display_device_t *primary_display_dev, display_notify_event_t event_type, void *ctx)
{
    ENTER_FUNC("%p, %p", primary_display_dev, ctx);
    vc_data_t *vc = ctx;

    video_framebuffer_t *fb = &primary_display_dev->frame_buffer;
    if (event_type == DISPLAY_NOTIFY_EVENT_PRIMARY_CHANGE)
    {
        fb_display[vc->vc_index] = primary_display_dev;
        fbcon_registered_fb[vc->vc_index] = fb;
    }
    if (event_type == DISPLAY_NOTIFY_EVENT_MODE_CHANGE)
    {
        vc_resize(vc, fb->current_mode.mode_x_res / vc->current_font->width, fb->current_mode.mode_y_res / vc->current_font->height, false);
        // fbcon_clear(vc);
    }
    // return fbcon_bind_surface(fb);
    // return fbcon_redraw();
    return KERRNO_SUCCESS;
}

INTERNAL_INLINE bool fbcon_is_active(vc_data_t *vc, video_framebuffer_t *info)
{
    return vc_use_text(vc);
}

static inline uint16_t fb_scrollmode(display_device_t *fb)
{
#if CONFIG_FRAMEBUFFER_CONSOLE_LEGACY_ACCELERATION == 1
    return fb->scrollmode;
#else
    /* hardcoded to SCROLL_REDRAW if acceleration was disabled. */
    return SCROLL_REDRAW;
#endif
}

INTERNAL void __fbcon_clear(vc_data_t *vc, uint32_t sy, uint32_t sx, uint32_t height, uint32_t width)
{
    video_framebuffer_t *info = fbcon_info_from_console(vc->vc_index);
    display_device_t *p = fb_display[vc->vc_index];

    if (!fbcon_is_active(vc, info))
    {
        return;
    }

    if (!height || !width)
    {
        return;
    }

    color_t bg = vc->vc_video_erase_char.bg;

    uint32_t y_break = p->virtual_rows - p->y_scroll;
    if (sy < y_break && sy + height - 1 >= y_break)
    {
        // log_debug(MODULE, "clear here1");
        uint32_t b = y_break - sy;
        display_draw_fillrect(info, sx * vc->current_font->width, sy * vc->current_font->height, width * vc->current_font->width, b * vc->current_font->height, bg);
        display_draw_fillrect(info, sx * vc->current_font->width, (sy + b) * vc->current_font->height, width * vc->current_font->width, (height - b) * vc->current_font->height, bg);
    }
    else
    {
        display_draw_fillrect(info, sx * vc->current_font->width, sy * vc->current_font->height, width * vc->current_font->width, height * vc->current_font->height, bg);
    }
}

INTERNAL bool fbcon_scroll_redraw(vc_data_t *vc, uint32_t top, uint32_t bottom, int dir, uint32_t lines)
{
    switch (dir)
    {
        case SM_UP :
            {
                fbcon_redraw_region(vc, top, bottom - top - lines, lines * vc->vc_cols);
                __fbcon_clear(vc, bottom - lines, 0, lines, vc->vc_cols);
                vaddr_t addr = (((vaddr_t)vc->vc_origin) + vc->vc_size_row * (bottom - lines));
                // log_debug(MODULE, "addr = %p", addr);
                scr_memsetw((vt_cell_t *)addr, vc->vc_video_erase_char, vc->vc_size_row * lines);
            }
            break;
        case SM_DOWN :
            {
                fbcon_redraw_region(vc, bottom - 1, bottom - top - lines, -lines * vc->vc_cols);
                __fbcon_clear(vc, top, 0, lines, vc->vc_cols);
                vaddr_t addr = (((vaddr_t)vc->vc_origin) + vc->vc_size_row * top);
                // log_debug(MODULE, "addr = %p", addr);
                scr_memsetw((vt_cell_t *)addr, vc->vc_video_erase_char, vc->vc_size_row * lines);
            }
            break;

        default :
            break;
    }
    return true;
}

// moves grid rows, then redraws
status_t fbcon_scroll(vc_data_t *vc, uint32_t top, uint32_t bottom, int dir, uint32_t lines)
{
    // ENTER_FUNC("%p, %u", vc, top, bottom, dir, lines);
    video_framebuffer_t *info = fbcon_info_from_console(vc->vc_index);
    display_device_t *p = fb_display[vc->vc_index];

    if (!fbcon_is_active(vc, info))
    {
        return KERRNO_SUCCESS;
    }

    if (lines > vc->vc_rows) /* Maximum realistic size */
    {
        lines = vc->vc_rows;
    }

    uint16_t scroll_mode = fb_scrollmode(p);
    switch (scroll_mode)
    {
        case SCROLL_REDRAW :
            return fbcon_scroll_redraw(vc, top, bottom, dir, lines) ? KERRNO_SUCCESS : KERRNO_UNSUCCESS;

        default :
            break;
    }

    // vt_cell_t *src = &vc->vc_screenbuf[lines * vc->vc_cols];
    // vt_cell_t *dst = &vc->vc_screenbuf[0];
    // size_t _size = vc->vc_cols * (vc->vc_rows - lines);
    // vt_cell_t *new = &vc->vc_screenbuf[_size];
    // memmove(dst, src, _size * sizeof(vt_cell_t));

    // memset(new, 0, (lines * vc->vc_cols) * sizeof(fbcon_cell_t));

    // screen_y -= lines;
    // return fbcon_redraw_region(0, save_y, size.cols - 1, screen_y);
    return KERRNO_UNSUCCESS;
}

INTERNAL void fbcon_update_scrollmode(display_device_t *p, video_framebuffer_t *info, vc_data_t *vc)
{
    int font_height = vc->current_font->height;
    int y_res = p->screen_info.scr_info_y_res;
    int virt_y_res = p->screen_info.scr_info_y_res_virt;

    p->virtual_rows = virt_y_res / font_height;
    if (y_res > (font_height * (vc->vc_rows + 1)))
    {
        p->virtual_rows -= (y_res - (font_height * vc->vc_rows)) / font_height;
    }
    if ((y_res % font_height) && (virt_y_res % font_height < y_res % font_height))
    {
        p->virtual_rows--;
    }
}

status_t fbcon_resize(vc_data_t *vc, uint32_t width, uint32_t height, bool from_user)
{
    ENTER_FUNC("%p, %u, %u, %s", vc, width, height, from_user BOOL_TO_STRING);
    video_framebuffer_t *info = fbcon_info_from_console(vc->vc_index);
    display_device_t *p = fb_display[vc->vc_index];
    framebuffer_screen_info_t screen_info = p->screen_info;

    uint32_t virt_w = width;
    uint32_t virt_h = height;
    uint32_t virt_font_w = vc->current_font->width;
    uint32_t virt_font_h = vc->current_font->height;
    p->screen_info.scr_info_x_res = virt_w * virt_font_w;
    p->screen_info.scr_info_y_res = virt_h * virt_font_h;
    p->screen_info.scr_info_x_res_virt = p->screen_info.scr_info_x_res;
    p->screen_info.scr_info_y_res_virt = p->screen_info.scr_info_y_res;
    uint32_t x_diff = p->screen_info.scr_info_x_res - screen_info.scr_info_x_res;
    uint32_t y_diff = p->screen_info.scr_info_y_res - screen_info.scr_info_y_res;
    if (x_diff < 0 || x_diff > virt_font_w || y_diff < 0 || y_diff > virt_font_h)
    {
        pr_debug("attempting resize %ix%i\n", p->screen_info.scr_info_x_res, p->screen_info.scr_info_y_res);
        display_mode_t mode;
        display_mode_find_best_mode(p, &p->screen_info, &mode);

        display_mode_videomode_to_screen_info(&p->screen_info, &mode);

        if (virt_w > p->screen_info.scr_info_x_res / virt_font_w || virt_h > p->screen_info.scr_info_y_res / virt_font_h)
        {
            KERRNO_RETURN(KERRNO_ENTRY_NOT_FOUND, "\n");
        }

        pr_debug("resize now %ix%i\n", p->screen_info.scr_info_x_res, p->screen_info.scr_info_y_res);
    }
    fbcon_update_scrollmode(p, info, vc);
    return KERRNO_SUCCESS;
}

// clears grid and screen, cursor to 0,0
status_t fbcon_clear(vc_data_t *vc)
{
    __fbcon_clear(vc, 0, 0, vc->vc_rows, vc->vc_cols);
    // return fbcon_redraw(vc);
    return KERRNO_SUCCESS;
}

// whole grid onto the current surface
status_t fbcon_redraw(vc_data_t *vc)
{
    // video_framebuffer_t *info = fbcon_info_from_console(vc->vc_index);
    // for (size_t row = 0; row < vc->vc_rows; row++)
    // {
    //     for (size_t col = 0; col < vc->vc_cols; col++)
    //     {
    //         vt_cell_t *call = &vc->vc_screenbuf[row * vc->vc_cols + col];
    //         fbcon_draw_cell(vc, info, call, col, row);
    //     }
    // }
    return KERRNO_SUCCESS;
}

status_t fbcon_redraw_region(vc_data_t *vc, int line, int count, int offset)
{
    vt_cell_t *d = (vt_cell_t *)(((vaddr_t)vc->vc_origin) + vc->vc_size_row * line);
    vt_cell_t *s = d + offset;

    while (count--)
    {
        vt_cell_t *start = s;
        vt_cell_t *le = advance_row(s, 1);
        vt_cell_t c;
        int x = 0;
        uint32_t attr = 1;

        do
        {
            c = scr_readw(s);
            if (attr != c.attr)
            {
                attr = c.attr;
                if (s > start)
                {
                    fbcon_putcs(vc, start, s - start, x, line);
                    x += s - start;
                    start = s;
                }
            }
            if (vt_cell_eq(&c, &scr_readw(d)))
            {
                if (s > start)
                {
                    fbcon_putcs(vc, start, s - start, x, line);
                    x += s - start + 1;
                    start = s + 1;
                }
                else
                {
                    x++;
                    start++;
                }
            }
            scr_writew(c, d);
            s++;
            d++;
        } while (s < le);

        if (s > start)
        {
            fbcon_putcs(vc, start, s - start, x, line);
        }
        if (offset > 0)
        {
            line++;
        }
        else
        {
            line--;
            s -= vc->vc_cols;
            d -= vc->vc_cols;
        }
    }
    return KERRNO_SUCCESS;
}

INTERNAL status_t fbcon_draw_cell(vc_data_t *vc, video_framebuffer_t *info, vt_cell_t *call, uint32_t col, uint32_t row)
{
    // ENTER_FUNC("%p, %p, %p, %u, %u", vc, info, call, col, row);
    if (col >= vc->vc_cols || row >= vc->vc_rows)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_BAD_INDEX, "\n");
    }
    uint8_t *glyph = NULL;
    display_device_t *display_dev = fb_display[vc->vc_index];
    if (!display_dev)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "\n");
    }
    font_t *font = (font_t *)vc->current_font;
    font_get_glyph(font, call->cp, &glyph);
    return display_draw_blit_mono(info, col * font->width, row * font->height, glyph, font->width, font->height, call->fg, call->bg);
}

status_t fbcon_putcs(vc_data_t *vc, const vt_cell_t *s, size_t count, uint32_t xpos, uint32_t ypos)
{
    // ENTER_FUNC("%p, %p, %u, %u, %u", vc, s, count, xpos, ypos);
    video_framebuffer_t *info = fbcon_info_from_console(vc->vc_index);
    display_device_t *p = fb_display[vc->vc_index];
    // struct fbcon_par *par = info->fbcon_par;

    if (fbcon_is_active(vc, info))
    {
        while (count)
        {
            fbcon_draw_cell(vc, info, (vt_cell_t *)s, xpos, ypos);
            s++;
            count--;
            xpos++;
        }
    }
    return KERRNO_SUCCESS;
}

status_t fbcon_switch(vc_data_t *vc)
{
    ENTER_FUNC("%p", vc);
    // log_debug(MODULE, "vc = %p, vc->current_font = %p", vc, vc->current_font);
    video_framebuffer_t *info = fbcon_info_from_console(vc->vc_index);
    display_device_t *p = fb_display[vc->vc_index];

    p->screen_info.scr_info_x_res = info->current_mode.mode_x_res;
    p->screen_info.scr_info_y_res = info->current_mode.mode_y_res;
    p->screen_info.scr_info_x_res_virt = p->screen_info.scr_info_x_res;
    p->screen_info.scr_info_y_res_virt = p->screen_info.scr_info_y_res;

    fbcon_update_scrollmode(p, info, vc);

    if (fbcon_is_active(vc, info))
    {
        p->y_scroll = 0;
    }

    return KERRNO_SUCCESS;
}

status_t fbcon_init(vc_data_t *vc, bool do_init)
{
    ENTER_FUNC("%p, %s", vc, do_init BOOL_TO_STRING);
    if (do_init)
    {
        display_add_listener(fbcon_on_display_change, vc);
        fbcon_registered_fb[vc->vc_index] = NULL;
    }

    display_device_t *display_dev = display_get_primary();
    if (display_dev == NULL)
    {
        vc->vc_cols = 80;
        vc->vc_rows = 40;
    }
    else
    {
        video_framebuffer_t *fb = &display_dev->frame_buffer;
        fbcon_registered_fb[vc->vc_index] = fb;
        fb_display[vc->vc_index] = display_dev;
        // if (!display_dev->font_data)
        // {
        // display_dev->font_data = default_font;
        // }
        vc->vc_cols = fb->current_mode.mode_x_res / vc->current_font->width;
        vc->vc_rows = fb->current_mode.mode_y_res / vc->current_font->height;
        // log_debug(MODULE, "display_dev->frame_buffer = %ux%ux%u", fb->current_mode.mode_x_res, fb->current_mode.mode_y_res, display_dev->frame_buffer.bpp);
        // log_debug(MODULE, "%ux%u", vc->vc_cols, vc->vc_rows);
        // 1280/8=160
        // 1024/16=64
    }
    // log_debug(MODULE, "vc->current_font = %p", vc->current_font);
    return KERRNO_SUCCESS;
}

const virt_con_ops_t fbcon = {
    .con_name = "frame buffer device",
    .con_flags = BIT(VC_FLAGS_UTF8) | BIT(VC_FLAGS_COLOR) | BIT(VC_FLAGS_TEXT),
    .con_init = fbcon_init,

    .con_resize = fbcon_resize,

    .con_switch = fbcon_switch,

    .con_putcs = fbcon_putcs,

    .con_scroll = fbcon_scroll,
};

status_t fbcon_initcall()
{
    // ENTER_FUNC("", 0);
    // default_font = (font_t *)psf_font_builtin();
    vc_take_over_console(&fbcon, first_fb_vc, last_fb_vc, true);
    // return display_add_listener(fbcon_on_display_change, NULL);

    return KERRNO_SUCCESS;
}

SUBSYS_INITCALL(fbcon_initcall)
