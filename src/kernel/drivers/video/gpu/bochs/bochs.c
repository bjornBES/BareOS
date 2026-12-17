/*
 * File: bochs.c
 * File Created: 20 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 20 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/base/driver.h"

#include "drivers/pci/pci.h"

#include "drivers/video/display.h"

#include "resource/resource.h"

#include "mm/ioremap.h"

#include "kerrno.h"

#include "memory.h"
#include "string.h"

#include <array.h>
#include <types.h>

#define VBE_DISPI_IOPORT_INDEX           0x01CE
#define VBE_DISPI_IOPORT_DATA            0x01CF

#define VBE_DISPI_INDEX_ID               0x0
#define VBE_DISPI_INDEX_XRES             0x1
#define VBE_DISPI_INDEX_YRES             0x2
#define VBE_DISPI_INDEX_BPP              0x3
#define VBE_DISPI_INDEX_ENABLE           0x4
#define VBE_DISPI_INDEX_BANK             0x5
#define VBE_DISPI_INDEX_VIRT_WIDTH       0x6
#define VBE_DISPI_INDEX_VIRT_HEIGHT      0x7
#define VBE_DISPI_INDEX_X_OFFSET         0x8
#define VBE_DISPI_INDEX_Y_OFFSET         0x9
#define VBE_DISPI_INDEX_VIDEO_MEMORY_64K 0xA

#define VBE_DISPI_ID0                    0xB0C0
#define VBE_DISPI_ID1                    0xB0C1
#define VBE_DISPI_ID2                    0xB0C2
#define VBE_DISPI_ID3                    0xB0C3
#define VBE_DISPI_ID4                    0xB0C4
#define VBE_DISPI_ID5                    0xB0C5

#define DRV_NAME                         "bochs"

#define MODULE                           "bochs"

typedef struct bochs_device
{
    vaddr_t mmio;

    paddr_t fb_map;
    paddr_t fb_base;
    vaddr_t fb_size;
    unsigned long qext_size;

    /* mode */
    display_mode_t mode;
} bochs_device_t;

/*
 *  Standard video mode definitions (taken from XFree86)
 */

const display_mode_t modedb[] = {

    /* 640x400 @ 70 Hz, 31.5 kHz hsync */
    {NULL, 70, 640, 400, 39721, 40, 24, 39, 9, 96, 2},

    /* 640x480 @ 60 Hz, 31.5 kHz hsync */
    {NULL, 60, 640, 480, 39721, 40, 24, 32, 11, 96, 2},

    /* 800x600 @ 56 Hz, 35.15 kHz hsync */
    {NULL, 56, 800, 600, 27777, 128, 24, 22, 1, 72, 2},

    /* 1024x768 @ 87 Hz interlaced, 35.5 kHz hsync */
    {NULL, 87, 1024, 768, 22271, 56, 24, 33, 8, 160, 8},

    /* 640x400 @ 85 Hz, 37.86 kHz hsync */
    {NULL, 85, 640, 400, 31746, 96, 32, 41, 1, 64, 3},

    /* 640x480 @ 72 Hz, 36.5 kHz hsync */
    {NULL, 72, 640, 480, 31746, 144, 40, 30, 8, 40, 3},

    /* 640x480 @ 75 Hz, 37.50 kHz hsync */
    {NULL, 75, 640, 480, 31746, 120, 16, 16, 1, 64, 3},

    /* 800x600 @ 60 Hz, 37.8 kHz hsync */
    {NULL, 60, 800, 600, 25000, 88, 40, 23, 1, 128},

    /* 640x480 @ 85 Hz, 43.27 kHz hsync */
    {NULL, 85, 640, 480, 27777, 80, 56, 25, 1, 56, 3},

    /* 1152x864 @ 89 Hz interlaced, 44 kHz hsync */
    {NULL, 89, 1152, 864, 15384, 96, 16, 110, 1, 216, 10},
    /* 800x600 @ 72 Hz, 48.0 kHz hsync */
    {NULL, 72, 800, 600, 20000, 64, 56, 23, 37, 120},

    /* 1024x768 @ 60 Hz, 48.4 kHz hsync */
    {NULL, 60, 1024, 768, 15384, 168, 8, 29, 3, 144, 6},

    /* 640x480 @ 100 Hz, 53.01 kHz hsync */
    {NULL, 100, 640, 480, 21834, 96, 32, 36, 8, 96, 6},

    /* 1152x864 @ 60 Hz, 53.5 kHz hsync */
    {NULL, 60, 1152, 864, 11123, 208, 64, 16, 4, 256, 8},

    /* 800x600 @ 85 Hz, 55.84 kHz hsync */
    {NULL, 85, 800, 600, 16460, 160, 64, 36, 16, 64, 5},

    /* 1024x768 @ 70 Hz, 56.5 kHz hsync */
    {NULL, 70, 1024, 768, 13333, 144, 24, 29, 3, 136, 6},

    /* 1280x1024 @ 87 Hz interlaced, 51 kHz hsync */
    {NULL, 87, 1280, 1024, 12500, 56, 16, 128, 1, 216, 12},

    /* 800x600 @ 100 Hz, 64.02 kHz hsync */
    {NULL, 100, 800, 600, 14357, 160, 64, 30, 4, 64, 6},

    /* 1024x768 @ 76 Hz, 62.5 kHz hsync */
    {NULL, 76, 1024, 768, 11764, 208, 8, 36, 16, 120, 3},

    /* 1152x864 @ 70 Hz, 62.4 kHz hsync */
    {NULL, 70, 1152, 864, 10869, 106, 56, 20, 1, 160, 10},

    /* 1280x1024 @ 61 Hz, 64.2 kHz hsync */
    {NULL, 61, 1280, 1024, 9090, 200, 48, 26, 1, 184, 3},

    /* 1400x1050 @ 60Hz, 63.9 kHz hsync */
    {NULL, 60, 1400, 1050, 9259, 136, 40, 13, 1, 112, 3},

    /* 1400x1050 @ 75,107 Hz, 82,392 kHz +hsync +vsync*/
    {NULL, 75, 1400, 1050, 7190, 120, 56, 23, 10, 112, 13},

    /* 1400x1050 @ 60 Hz, ? kHz +hsync +vsync*/
    {NULL, 60, 1400, 1050, 9259, 128, 40, 12, 0, 112},

    /* 1024x768 @ 85 Hz, 70.24 kHz hsync */
    {NULL, 85, 1024, 768, 10111, 192, 32, 34, 14, 160, 6},

    /* 1152x864 @ 78 Hz, 70.8 kHz hsync */
    {NULL, 78, 1152, 864, 9090, 228, 88, 32, 0, 84, 12},

    /* 1280x1024 @ 70 Hz, 74.59 kHz hsync */
    {NULL, 70, 1280, 1024, 7905, 224, 32, 28, 8, 160, 8},

    /* 1600x1200 @ 60Hz, 75.00 kHz hsync */
    {NULL, 60, 1600, 1200, 6172, 304, 64, 46, 1, 192},

    /* 1152x864 @ 84 Hz, 76.0 kHz hsync */
    {NULL, 84, 1152, 864, 7407, 184, 312, 32, 0, 128, 12},

    /* 1280x1024 @ 74 Hz, 78.85 kHz hsync */
    {NULL, 74, 1280, 1024, 7407, 256, 32, 34, 3, 144, 3},

    /* 1024x768 @ 100Hz, 80.21 kHz hsync */
    {NULL, 100, 1024, 768, 8658, 192, 32, 21, 3, 192, 10},

    /* 1280x1024 @ 76 Hz, 81.13 kHz hsync */
    {NULL, 76, 1280, 1024, 7407, 248, 32, 34, 3, 104, 3},

    /* 1600x1200 @ 70 Hz, 87.50 kHz hsync */
    {NULL, 70, 1600, 1200, 5291, 304, 64, 46, 1, 192, 3},

    /* 1152x864 @ 100 Hz, 89.62 kHz hsync */
    {NULL, 100, 1152, 864, 7264, 224, 32, 17, 2, 128, 19},

    /* 1280x1024 @ 85 Hz, 91.15 kHz hsync */
    {NULL, 85, 1280, 1024, 6349, 224, 64, 44, 1, 160},

    /* 1600x1200 @ 75 Hz, 93.75 kHz hsync */
    {NULL, 75, 1600, 1200, 4938, 304, 64, 46, 1, 192},

    /* 1680x1050 @ 60 Hz, 65.191 kHz hsync */
    {NULL, 60, 1680, 1050, 6848, 280, 104, 30, 3, 176},

    /* 1600x1200 @ 85 Hz, 105.77 kHz hsync */
    {NULL, 85, 1600, 1200, 4545, 272, 16, 37, 4, 192},

    /* 1280x1024 @ 100 Hz, 107.16 kHz hsync */
    {NULL, 100, 1280, 1024, 5502, 256, 32, 26, 7, 128, 15},

    /* 1800x1440 @ 64Hz, 96.15 kHz hsync  */
    {NULL, 64, 1800, 1440, 4347, 304, 96, 46, 1, 192},

    /* 1800x1440 @ 70Hz, 104.52 kHz hsync  */
    {NULL, 70, 1800, 1440, 4000, 304, 96, 46, 1, 192},

    /* 512x384 @ 78 Hz, 31.50 kHz hsync */
    {NULL, 78, 512, 384, 49603, 48, 16, 16, 1, 64, 3},

    /* 512x384 @ 85 Hz, 34.38 kHz hsync */
    {NULL, 85, 512, 384, 45454, 48, 16, 16, 1, 64, 3},

    /* 320x200 @ 70 Hz, 31.5 kHz hsync, 8:5 aspect ratio */
    {NULL, 70, 320, 200, 79440, 16, 16, 20, 4, 48, 1},

    /* 320x240 @ 60 Hz, 31.5 kHz hsync, 4:3 aspect ratio */
    {NULL, 60, 320, 240, 79440, 16, 16, 16, 5, 48, 1},

    /* 320x240 @ 72 Hz, 36.5 kHz hsync */
    {NULL, 72, 320, 240, 63492, 16, 16, 16, 4, 48, 2},

    /* 400x300 @ 56 Hz, 35.2 kHz hsync, 4:3 aspect ratio */
    {NULL, 56, 400, 300, 55555, 64, 16, 10, 1, 32, 1},

    /* 400x300 @ 60 Hz, 37.8 kHz hsync */
    {NULL, 60, 400, 300, 50000, 48, 16, 11, 1, 64, 2},

    /* 400x300 @ 72 Hz, 48.0 kHz hsync */
    {NULL, 72, 400, 300, 40000, 32, 24, 11, 19, 64, 3},

    /* 480x300 @ 56 Hz, 35.2 kHz hsync, 8:5 aspect ratio */
    {NULL, 56, 480, 300, 46176, 80, 16, 10, 1, 40, 1},

    /* 480x300 @ 60 Hz, 37.8 kHz hsync */
    {NULL, 60, 480, 300, 41858, 56, 16, 11, 1, 80, 2},

    /* 480x300 @ 63 Hz, 39.6 kHz hsync */
    {NULL, 63, 480, 300, 40000, 56, 16, 11, 1, 80, 2},

    /* 480x300 @ 72 Hz, 48.0 kHz hsync */
    {NULL, 72, 480, 300, 33386, 40, 24, 11, 19, 80, 3},

    /* 1920x1080 @ 60 Hz, 67.3 kHz hsync */
    {NULL, 60, 1920, 1080, 6734, 148, 88, 36, 4, 44},

    /* 1920x1200 @ 60 Hz, 74.5 Khz hsync */
    {NULL, 60, 1920, 1200, 5177, 128, 336, 1, 38, 208},

    /* 1152x768, 60 Hz, PowerBook G4 Titanium I and II */
    {NULL, 60, 1152, 768, 14047, 158, 26, 29, 3, 136},

    /* 1366x768, 60 Hz, 47.403 kHz hsync, WXGA 16:9 aspect ratio */
    {NULL, 60, 1366, 768, 13806, 120, 10, 14, 3, 32, 5},

    /* 1280x800, 60 Hz, 47.403 kHz hsync, WXGA 16:10 aspect ratio */
    {NULL, 60, 1280, 800, 12048, 200, 64, 24, 1, 136, 3},

    /* 720x576i @ 50 Hz, 15.625 kHz hsync (PAL RGB) */
    {NULL, 50, 720, 576, 74074, 64, 16, 39, 5, 64, 5},

    /* 800x520i @ 50 Hz, 15.625 kHz hsync (PAL RGB) */
    {NULL, 50, 800, 520, 58823, 144, 64, 72, 28, 80, 5},

    /* 864x480 @ 60 Hz, 35.15 kHz hsync */
    {NULL, 60, 864, 480, 27777, 1, 1, 1, 1, 0, 0},
};

uint16_t bochs_dispi_read(bochs_device_t *bochs_dev, uint16_t reg)
{
    if (bochs_dev->mmio)
    {
        return *(volatile uint16_t *)((0x500) + (reg << 1) + bochs_dev->mmio);
    }

    return 0;
}

status_t bochs_dispi_write(bochs_device_t *bochs_dev, uint16_t reg, uint16_t val)
{
    if (bochs_dev->mmio)
    {
        *(volatile uint16_t *)((0x500) + (reg << 1) + bochs_dev->mmio) = val;
        return KERRNO_SUCCESS;
    }

    return 0;
}

status_t bochs_set_mode(display_device_t *display_dev, const display_mode_t *mode)
{
    ENTER_FUNC("%p, %p", display_dev, mode);
    // trace_debug(MODULE, "mode @ %p, %ix%i\n", mode, mode->mode_x_res, mode->mode_y_res);
    bochs_device_t *b = display_dev->priv;
    video_framebuffer_t *framebuffer = &display_dev->frame_buffer;

    if (mode->mode_x_res * mode->mode_y_res * framebuffer->bpp == 0)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_BAD_ARGUMENT, "\n");
    }

    if ((uint32_64_t)mode->mode_x_res * (uint32_64_t)mode->mode_y_res * (uint32_64_t)framebuffer->bpp / 8 > b->fb_size)
    {
        // log_debug(MODULE, "mode->mode_x_res = 0x%x", mode->mode_x_res);
        // log_debug(MODULE, "mode->mode_y_res = 0x%x", mode->mode_y_res);
        // log_debug(MODULE, "framebuffer->bpp = 0x%x", framebuffer->bpp);
        // log_debug(MODULE, "b->fb_size = 0x%x", b->fb_size);
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "\n");
    }

    bochs_dispi_write(b, VBE_DISPI_INDEX_ENABLE, 0);
    bochs_dispi_write(b, VBE_DISPI_INDEX_XRES, mode->mode_x_res);
    bochs_dispi_write(b, VBE_DISPI_INDEX_YRES, mode->mode_y_res);
    bochs_dispi_write(b, VBE_DISPI_INDEX_BPP, display_dev->frame_buffer.bpp);
    bochs_dispi_write(b, VBE_DISPI_INDEX_ENABLE, 0x01 | 0x40);

    memcpy(&b->mode, mode, sizeof(display_mode_t));
    memcpy(&framebuffer->current_mode, mode, sizeof(display_mode_t));

    display_dev->screen_info.scr_info_x_res_virt = bochs_dispi_read(b, VBE_DISPI_INDEX_VIRT_WIDTH);
    display_dev->screen_info.scr_info_y_res_virt = bochs_dispi_read(b, VBE_DISPI_INDEX_VIRT_HEIGHT);

    display_dev->frame_buffer.pitch = bochs_dispi_read(b, VBE_DISPI_INDEX_VIRT_WIDTH) * display_dev->frame_buffer.bpp / 8;
    return KERRNO_SUCCESS;
}

status_t bochs_get_mode(display_device_t *display_dev, display_mode_t *mode)
{
    ENTER_FUNC("%p, %p", display_dev, mode);
    bochs_device_t *b = display_dev->priv;

    if (b->mode.mode_x_res * b->mode.mode_y_res == 0)
    {
        mode->mode_x_res = bochs_dispi_read(b, VBE_DISPI_INDEX_XRES);
        mode->mode_y_res = bochs_dispi_read(b, VBE_DISPI_INDEX_YRES);
    }

    memcpy(mode, &b->mode, sizeof(display_mode_t));

    return KERRNO_SUCCESS;
}

status_t bochs_enum_mode(display_device_t *display_dev, uint32_t index, display_mode_t *out)
{
    ENTER_FUNC("%p, %u, %p", display_dev, index, out);
    if (index >= ARRAY_SIZE(modedb))
    {
        KERRNO_RETURN(KERRNO_ENTRY_NOT_FOUND, "\n");
    }

    *out = modedb[index];

    return KERRNO_SUCCESS;
}

status_t bochs_check_mode(display_device_t *display_dev, const display_mode_t *mode)
{
    bochs_device_t *b = display_dev->priv;
    if (mode->mode_x_res * mode->mode_y_res * display_dev->frame_buffer.bpp / 8 > b->fb_size)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "\n");
    }
    return KERRNO_SUCCESS;
}

display_driver_t bochs_video_device = {
    .name = DRV_NAME,
    .get_current_mode = bochs_get_mode,
    .enum_mode = bochs_enum_mode,
    .check_mode = bochs_check_mode,
    .set_mode = bochs_set_mode,
};
// MODULE_VIDEO_DRIVER(bochs_video_device)

status_t bochs_pci_probe(pci_device_t *pci_dev, pci_device_id_t *ent)
{
    ENTER_FUNC("%p, %p", pci_dev, ent);

    status_t ret = 0;

    ret = pci_set_bus_master(pci_dev, 1);
    ret |= pci_set_command_flags(pci_dev, PCI_COMMAND_MEMORY | PCI_COMMAND_IO);
    ret |= pci_clear_command_flags(pci_dev, PCI_COMMAND_INTX_DISABLE);
    if (ret != KERRNO_SUCCESS)
    {
        return KERRNO_UNSUCCESS;
    }

    resource_t *framebuffer = resource_create();

    pci_bar_t memory_bar;
    pci_bar_t io_bar;
    ret = pci_get_bar(pci_dev, 0, &memory_bar);
    if (ret != KERRNO_SUCCESS)
    {
        return KERRNO_UNSUCCESS;
    }

    // trace_debug(MODULE, "%p, is 64: %s, is mmio: %s, pre: %s, size: %p\n", memory_bar.base, memory_bar.is_64bit BOOL_TO_STRING, memory_bar.is_mmio BOOL_TO_STRING, memory_bar.prefetchable BOOL_TO_STRING, memory_bar.size);
    resource_request(&mem_space.root, framebuffer, memory_bar.base, memory_bar.base + memory_bar.size, "framebuffer", RES_TYPE_PCI_BAR, RES_FLAG_NONE);

    resource_t *bochs_io = resource_create();
    resource_request(&io_space.root, bochs_io, 0x1CE, 0x1DE, "bochs vbe io", 0, RES_FLAG_NONE);

    bochs_device_t *bochs_dev = kzmalloc(sizeof(bochs_device_t));
    bochs_dev->fb_base = framebuffer->start;
    bochs_dev->fb_size = memory_bar.size;
    ret = ioremap(framebuffer->start, memory_bar.size, (vaddr_t *)&bochs_dev->fb_map);
    KERRNO_CHECK_AND_RETURN(ret);

    memset((void*)bochs_dev->fb_map, 0, memory_bar.size);

    display_device_t *display_dev = display_create();
    display_dev->driver = &bochs_video_device;
    display_dev->priority = 5;

    ret = pci_get_bar(pci_dev, 2, &io_bar);
    if (ret == KERRNO_SUCCESS)
    {
        // trace_debug(MODULE, "%p, is 64: %s, is mmio: %s, pre: %s, size: %p\n", io_bar.base, io_bar.is_64bit BOOL_TO_STRING, io_bar.is_mmio BOOL_TO_STRING, io_bar.prefetchable BOOL_TO_STRING, io_bar.size);
        resource_request(&mem_space.root, &pci_dev->driver_exclusive_resource, io_bar.base, io_bar.base + io_bar.size, "mmio", RES_TYPE_PCI_BAR, RES_FLAG_NONE);
        ret = ioremap(io_bar.base, io_bar.size, &bochs_dev->mmio);
        KERRNO_CHECK_AND_RETURN(ret);
        resource_t *vga_io = resource_create();
        resource_request(&io_space.root, vga_io, 0x3C0, 0x3DF, "standard vga io", 0, RES_FLAG_NONE);
    }
    else
    {
        resource_request(&io_space.root, &pci_dev->driver_exclusive_resource, 0x3C0, 0x3DF, "standard vga io", 0, RES_FLAG_NONE);
    }

    uint16_t id = bochs_dispi_read(bochs_dev, VBE_DISPI_INDEX_ID);
    size_t mem = bochs_dispi_read(bochs_dev, VBE_DISPI_INDEX_VIDEO_MEMORY_64K) * 64 * 1024;
    if ((id & 0xFFF0) != VBE_DISPI_ID0)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "\n");
    }

    if (mem != memory_bar.size)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "bochs size is not the same as bar size\n");
    }

    display_dev->screen_info.scr_info_x_res = modedb[0].mode_x_res;
    display_dev->screen_info.scr_info_y_res = modedb[0].mode_y_res;
    display_dev->screen_info.scr_info_bpp = 32;

    display_dev->frame_buffer.addr = bochs_dev->fb_map;
    display_dev->frame_buffer.phys_addr = framebuffer->start;
    display_dev->frame_buffer.bpp = 32;
    display_dev->frame_buffer.size = mem;
    display_dev->frame_buffer.blue_shift = 0;
    display_dev->frame_buffer.green_shift = 8;
    display_dev->frame_buffer.red_shift = 16;
    display_dev->frame_buffer.blue_mask = 0xFF;
    display_dev->frame_buffer.green_mask = 0xFF;
    display_dev->frame_buffer.red_mask = 0xFF;

    device_set_name(&display_dev->dev, "bochs");

    trace_info(MODULE, "mem = %p, id = 0x%x\n", mem, id);
    trace_info(MODULE, "mem = %p, id = 0x%x\n", mem, id);

    display_dev->priv = bochs_dev;

    display_register(display_dev);

    pr_info("Hello world1\n");
    pr_info("Hello world2\n");
    pr_info("Hello world3\n");

    return KERRNO_SUCCESS;
}

void bochs_pci_remove(pci_device_t *pci_dev)
{
}

pci_device_id_t bochs_pci_tbl[] = {
    {
        .device = 0x1111,
        .vendor = 0x1234,
        .class = PCI_CLASS_DISPLAY_VGA,
        .class_mask = 0xFFFF00,
        // .vendor = PCI_SUBVENDOR_ID_REDHAT_QUMRANET,
        // .device = PCI_SUBDEVICE_ID_QEMU,
        // .driver_data = BOCHS_QEMU_STDVGA,
    },
    {
        .device = 0x1111,
        .vendor = 0x1234,
        .class = 0,
        .class_mask = 0,
        // .vendor = PCI_ANY_ID,
        // .device = PCI_ANY_ID,
        // .driver_data = BOCHS_UNKNOWN,
    },
    {
        .device = 0x1111,
        .vendor = 0x4321,
        .class = 0,
        .class_mask = 0,
        // .vendor = PCI_ANY_ID,
        // .device = PCI_ANY_ID,
        // .driver_data = BOCHS_SIMICS,
    },
    {} /* terminate list */
};

pci_driver_t bochs_pci_driver = {
    .name = DRV_NAME,
    .id_table = bochs_pci_tbl,
    .probe = bochs_pci_probe,
    .remove = bochs_pci_remove,
};

MODULE_PCI_DRIVER(bochs_pci_driver)
