/*
 * File: vesa.c
 * File Created: 29 Aug 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 29 Aug 2026
 * Modified By: BjornBEs
 * -----
 */

#include "video_detect.h"
#include "memory.h"
#include "bios/bios.h"
#include "stdio.h"
#include "x86.h"

#include <defs.h>

typedef struct vbe_info_block
{
    char vbe_signature[4];      // == "VESA"
    uint16_t vbe_version;       // == 0x0300 for VBE 3.0
    uint16_t oem_string_ptr[2]; // isa vbeFarPtr
    uint32_t capabilities;
    uint16_t video_mode_ptr[2]; // isa vbeFarPtr
    uint16_t total_memory;      // as # of 64KB blocks
    uint8_t Reserved[492];
} PACKED vbe_info_block_t;

typedef struct vesa_mode_info
{
    uint16_t attributes;             // 0x00 deprecated, only bit 7 should be of interest to you, and it indicates the mode supports a linear frame buffer.
    uint8_t window_a;                // 0x02 deprecated
    uint8_t window_b;                // 0x03 deprecated
    uint16_t granularity;            // 0x04 deprecated; used while calculating bank numbers
    uint16_t window_size;            // 0x06
    uint16_t segment_a;              // 0x08
    uint16_t segment_b;              // 0x0A
    uint32_t win_func_ptr;           // 0x0C deprecated; used to switch banks from protected mode without returning to real mode
    uint16_t pitch;                  // 0x10 number of bytes per horizontal line
    uint16_t width;                  // 0x12 width in pixels
    uint16_t height;                 // 0x14 height in pixels
    uint8_t w_char;                  // 0x16 unused...
    uint8_t y_char;                  // 0x17 ...
    uint8_t planes;                  // 0x18
    uint8_t bpp;                     // 0x19 bits per pixel in this mode
    uint8_t banks;                   // 0x1A deprecated; total number of banks in this mode
    uint8_t memory_model;            // 0x1B
    uint8_t bank_size;               // 0x1C deprecated; size of a bank, almost always 64 KB but may be 16 KB...
    uint8_t image_pages;             // 0x1D
    uint8_t reserved0;               // 0x1E

    uint8_t red_mask;                // 0x1F
    uint8_t red_position;            // 0x20
    uint8_t green_mask;              // 0x21
    uint8_t green_position;          // 0x22
    uint8_t blue_mask;               // 0x23
    uint8_t blue_position;           // 0x24
    uint8_t reserved_mask;           // 0x25
    uint8_t reserved_position;       // 0x26
    uint8_t direct_color_attributes; // 0x27

    uint32_t frame_buffer;           // 0x28 physical address of the linear frame buffer; write here to draw to the screen
    uint32_t off_screen_mem_off;     // 0x2C
    uint16_t off_screen_mem_size;    // 0x30 size of memory in the frame_buffer but not being displayed on the screen

    uint16_t bytes_per_scan_line;    // 0x32
    uint8_t bank_num_images;         // 0x34
    uint8_t lin_num_images;          // 0x35

    uint8_t lin_red_mask;            // 0x36
    uint8_t lin_red_position;        // 0x37

    uint8_t lin_green_mask;          // 0x38
    uint8_t lin_green_position;      // 0x39

    uint8_t lin_blue_mask;           // 0x3A
    uint8_t lin_blue_position;       // 0x3B

    uint8_t lin_reserved_size;       // 0x3C
    uint8_t lin_reserved_position;   // 0x3D

    uint32_t max_pixel_clock;        // 0x3E

    uint8_t reserved1[190];
} PACKED vesa_mode_info_t;

void mm_arch_detect_video(boot_params_t *bt)
{
    vbe_info_block_t block;
    bios_regs_t out_regs;

    bios_arch_init_regs(&out_regs);
    bios_regs_t regs;
    bios_arch_init_regs(&regs);
    regs.ax = 0x4F00;
    seg_off_t memory = mem_linear_to_segoff(&block);
    regs.es = memory.segment;
    regs.di = memory.offset;
    regs.flags = 0;
    memset(&block, 0, sizeof(vbe_info_block_t));
    bios_arch_intcall(0x10, &regs, &out_regs);
    bios_arch_dump_frame(&out_regs);
    if (out_regs.al != 0x4F)
    {
        printf("VESA is some how not supported... HOW? Got code 0x%x\n", out_regs.al);
        return;
    }

    bios_arch_init_regs(&out_regs);
    vesa_mode_info_t mode;
    memset(&mode, 0, sizeof(vesa_mode_info_t));
    bios_arch_init_regs(&regs);
    regs.ax = 0x4F01;
    memory = mem_linear_to_segoff(&mode);
    regs.es = memory.segment;
    regs.di = memory.offset;
    regs.cx = 0x4000 | 0x11b;
    regs.flags = 0;
    bios_arch_intcall(0x10, &regs, &out_regs);
    if (out_regs.al != 0x4F)
    {
        printf("VESA get mode is some how not supported... HOW? Got code 0x%x", out_regs.al);
        return;
    }
    bt->video_entry.mode = 0x11b;
    bt->video_entry.addr = mode.frame_buffer;
    bt->video_entry.width = mode.width;
    bt->video_entry.height = mode.height;
    bt->video_entry.pitch = mode.pitch;
    bt->video_entry.bpp = mode.bpp;
    printf("VESA mode.memory_model = 0x%x\n", mode.memory_model);
    printf("VESA mode.attributes = 0x%x\n", mode.attributes);
    if (mode.attributes & 0x80)
    {
        printf("VESA mode.lin_red_position = 0x%x\n", mode.lin_red_position);
        printf("VESA mode.lin_red_mask = 0x%x\n", mode.lin_red_mask);
        bt->video_entry.pitch = mode.bytes_per_scan_line;
        bt->video_entry.red_shift = mode.lin_red_position;
        bt->video_entry.green_shift = mode.lin_green_position;
        bt->video_entry.blue_shift = mode.lin_blue_position;
        bt->video_entry.red_size = mode.lin_red_mask;
        bt->video_entry.green_size = mode.lin_green_mask;
        bt->video_entry.blue_size = mode.lin_blue_mask;
    }
    else
    {
        bt->video_entry.red_shift = mode.red_position;
        bt->video_entry.green_shift = mode.green_position;
        bt->video_entry.blue_shift = mode.blue_position;
        bt->video_entry.red_size = mode.red_mask;
        bt->video_entry.green_size = mode.green_mask;
        bt->video_entry.blue_size = mode.blue_mask;
    }
    bt->video_entry.fmt = FB_PIXEL_RGB;

    bios_arch_init_regs(&regs);
    regs.ax = 0x4F02;
    regs.bx = 0x4000 | 0x11b;
    regs.flags = 0;
    bios_arch_init_regs(&out_regs);
    bios_arch_intcall(0x10, &regs, &out_regs);
    bios_arch_dump_frame(&out_regs);
    if (out_regs.al != 0x4F)
    {
        printf("VESA set mode is some how not supported... HOW? Got code 0x%x\n", out_regs.al);
        return;
    }

    bios_arch_init_regs(&regs);
    regs.ax = 0x4F03;
    regs.flags = 0;
    bios_arch_init_regs(&out_regs);
    bios_arch_intcall(0x10, &regs, &out_regs);
    if (out_regs.al != 0x4F)
    {
        printf("VESA set mode is some how not supported... HOW? Got code 0x%x\n", out_regs.al);
        return;
    }

    bios_arch_dump_frame(&out_regs);

    if (out_regs.bx != (0x4000 | 0x11b))
    {
        printf("VESA set mode is some how not supported... HOW? mode is 0x%x\n", out_regs.bx);
        return;
    }
}
