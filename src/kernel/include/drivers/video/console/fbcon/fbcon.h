/*
 * File: fbcon.h
 * File Created: 25 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 25 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "drivers/video/displayt.h"
#include "drivers/tty/vt/vtt.h"

#include <types.h>

typedef struct fbcon_size
{
    uint32_t cols;
    uint32_t rows;
} fbcon_size_t;

#define SCROLL_MOVE       0x001
#define SCROLL_PAN_MOVE   0x002
#define SCROLL_WRAP_MOVE  0x003
#define SCROLL_REDRAW     0x004
#define SCROLL_PAN_REDRAW 0x005

status_t fbcon_write(const char *s, size_t len);
status_t fbcon_clear();                           // clears grid and screen, cursor to 0,0

status_t fbcon_set_color(color_t fg, color_t bg); // applies to following output
status_t fbcon_get_size(fbcon_size_t *out);
status_t fbcon_set_cursor(uint32_t col, uint32_t row);
status_t fbcon_get_cursor(uint32_t *col, uint32_t *row);
status_t fbcon_show_cursor(int visible);

status_t fbcon_redraw(); // whole grid onto the current surface

status_t fbcon_putcs(vc_data_t *vc, const vt_cell_t *s, size_t count, uint32_t xpos, uint32_t ypos);
status_t fbcon_redraw_region(vc_data_t *vc, int line, int count, int offset);

