/*
 * File: i8042.c
 * File Created: 27 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 27 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "i8042.h"
#include "ps2kbd.h"

#include "drivers/platform/platform.h"
#include "drivers/input/serio/serio.h"
#include "drivers/input/input_dev.h"

#include "drivers/base/class.h"

#include "irq/irq.h"

#include "debug/debug.h"

#include "dev/device.h"

#include "string.h"
#include "memory.h"

#include "kerrno.h"

#define MODULE            "i8042-driver"

#define DRV_NAME          "i8042"

#define I8042_KBD_PORT_NO 0
#define I8042_AUX_PORT_NO 1
#define I8042_MUX_PORT_NO 2
#define I8042_NUM_PORTS   (4 + 2)

static mutex_t i8042_mutex;

static i8042_port_t i8042_ports[I8042_NUM_PORTS];

status_t i8042_interrupt(intr_frame_t *frame, kernel_irq_t irq, void *ctx)
{
    ENTER_FUNC("%p, %p", frame, ctx);

    i8042_port_t *port = ctx;
    input_dev_t *input_dev = to_input_dev(port->dev);

    i8042_kbd_handler(input_dev);
    // if (unlikely(!i8042_handle_data(irq))) {
    // 	dbg("Interrupt %d, without any data\n", irq);
    // 	return IRQ_NONE;
    // }

    irq_eoi(irq);
    return KERRNO_IRQ_HANDLED;
}

INTERNAL status_t i8042_create_kbd_port(platform_device_t *platform_dev)
{
    i8042_port_t *port = &i8042_ports[I8042_KBD_PORT_NO];
    serio_dev_t *serio_dev = kzmalloc(sizeof(serio_dev_t));
    if (!serio_dev)
    {
        KERRNO_RETURN(KERRNO_ALLOC_FAILED, "\n");
    }

    serio_dev->id.type = SERIO_8042;
    // serio_dev->start = i8042_start;
    // serio_dev->stop = i8042_stop;
    // serio_dev->close = i8042_port_close;
    // serio_dev->ps2_cmd_mutex = &i8042_mutex;
    serio_dev->port_data = port;
    serio_dev->dev.controller = &platform_dev->dev;
    serio_dev->parent = NULL;
    kstrscpy(serio_dev->name, "i8042 KBD port", sizeof(serio_dev->name), NULL);

    port->serio = serio_dev;
    port->irq = I8042_KBD_IRQ;
    return KERRNO_SUCCESS;
}

INTERNAL status_t i8042_setup_kbd(platform_device_t *platform_dev)
{
    status_t ret = i8042_create_kbd_port(platform_dev);
    KERRNO_CHECK_AND_RETURN(ret);

    i8042_port_t *port = &i8042_ports[I8042_KBD_PORT_NO];
    ret = irq_request(I8042_KBD_IRQ, IRQ_SOURCE_IRQ, i8042_interrupt, INT_FLAG_HIGH | INT_FLAG_EDGE | INT_FLAG_DEV_SHARE, "i8042", port, NULL);
    KERRNO_CHECK_AND_RETURN(ret);

    ret = i8042_kbd_probe(port);
    KERRNO_CHECK_RETURN(ret);
    return KERRNO_SUCCESS;
}

INTERNAL void i8042_register_ports()
{
    int i;

    for (i = 0; i < I8042_NUM_PORTS; i++)
    {
        serio_dev_t *serio = i8042_ports[i].serio;

        if (!serio)
        {
            continue;
        }

        console_write(CONSOLE_WRITE_LEVEL_NORMAL, TRACE_LEVEL_INFO, "serio: %s at %#lx,%#lx irq %d\n", serio->name, (unsigned long)I8042_DATA_REG, (unsigned long)I8042_COMMAND_REG, i8042_ports[i].irq);
        serio_register_port(serio);
    }
}

status_t i8042_probe(platform_device_t *platform_dev)
{
    ENTER_FUNC("%p", platform_dev);

    device_set_name(&platform_dev->dev, "i8042_ctrl");

    i8042_setup_kbd(platform_dev);

    i8042_register_ports();

    // device_add(&platform_dev->dev);

    // FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

platform_driver_t i8042_driver = {
    .driver = {
        .name = DRV_NAME,
    },
    .probe = i8042_probe,
};
MODULE_PLATFORM_DRIVER(i8042_driver);
