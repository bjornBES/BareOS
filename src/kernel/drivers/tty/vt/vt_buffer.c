/*
 * File: vt_buffer.c
 * File Created: 15 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 15 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/tty/vt/vt_buffer.h"
#include "drivers/tty/vt/vtt.h"

#include "memory.h"

#include <defs.h>
#include <types.h>

void scr_memsetw(vt_cell_t *s, vt_cell_t c, size_t count)
{
    // void *p_c = &c;
    // memset64(s, *((long long*)&c), count / sizeof(vt_cell_t));
    for (size_t i = 0; i < count / sizeof(vt_cell_t); i++)
    {
        s[i] = c;
    }
    // memset(s, c, count / 2);
}

void scr_memmovew(vt_cell_t *d, const vt_cell_t *s, size_t count)
{
	memmove(d, s, count / sizeof(vt_cell_t));
}