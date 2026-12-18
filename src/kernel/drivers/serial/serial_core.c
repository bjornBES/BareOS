/*
 * File: serial_core.c
 * File Created: 16 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 16 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/serial/serial_core.h"
#include "drivers/serial/serial_base.h"
#include "drivers/serial/serial_uart_drv.h"
#include "drivers/serial/serial_core_types.h"
#include "drivers/serial/serial_reg.h"
#include "drivers/serial/serial.h"

#include "dev/device.h"

#include "asm/irq_arch.h"

#include "drivers/tty/tty.h"

#include "sync/mutex.h"

#include "ringbuf/ringbuf.h"

#include "asm/page_arch.h"

#include "kerrno.h"
#include "memory.h"
#include "math.h"
#include "string.h"
#include "stdio.h"

#include <defs.h>

#define MODULE "serial-core"

mutex_t port_mutex;

INTERNAL ALWAYS_INLINE void uart_report_port(uart_driver_t *drv, uart_port_t *port);

INTERNAL ALWAYS_INLINE uart_port_t *uart_port_ref(uart_state_t *state)
{
    if (state->refcount != 0)
    {
        state->refcount++;
        return state->uart_port;
    }
    return NULL;
}

INTERNAL ALWAYS_INLINE void uart_port_deref(uart_port_t *uport)
{
    uport->state->refcount--;
    if (uport->state->refcount == 0)
    {
        // TODO
    }
}

INTERNAL ALWAYS_INLINE uart_port_t *uart_port_ref_lock(uart_state_t *state)
{
    uart_port_t *uport = uart_port_ref(state);

    if (uport)
    {
        spinlock_acquire(&state->lock);
    }

    return uport;
}

INTERNAL ALWAYS_INLINE void uart_port_unlock_deref(uart_port_t *uport)
{
    if (uport)
    {
        spinlock_release(&uport->state->lock);
        uart_port_deref(uport);
    }
}

INTERNAL ALWAYS_INLINE uart_port_t *uart_port_check(uart_state_t *state)
{
    // TODO
    return state->uart_port;
}

bool uart_tx_stopped(uart_port_t *port)
{
    tty_struct_t *tty = port->state->tty;
    if ((tty && tty->flow.stopped) || port->hw_stopped)
    {
        return true;
    }
    return false;
}

INTERNAL status_t serial_core_start(uart_state_t *state)
{
    uart_port_t *port = state->uart_port;

    if (!port || FLAG_GET(port->flags, UPF_DEAD) || uart_tx_stopped(port))
    {
        return KERRNO_UNSUCCESS;
    }
    return port->ops->start_tx(port);
}

INTERNAL void uart_change_line_settings(tty_struct_t *tty, uart_state_t *state, const termios_t *old_termios)
{
    uart_port_t *port = uart_port_check(state);
    termios_t *termios;
    bool old_hw_stopped;

    if (!tty || port->type == PORT_UNKNOWN)
    {
        return;
    }

    termios = &tty->termios;
    port->ops->set_termios(port, termios, old_termios);

    spinlock_acquire(&port->lock);
    if (termios->c_cflag & CRTSCTS)
    {
        port->status |= UPSTAT_CTS_ENABLE;
    }
    else
    {
        port->status &= ~UPSTAT_CTS_ENABLE;
    }

    if (termios->c_cflag & CLOCAL)
    {
        port->status &= ~UPSTAT_DCD_ENABLE;
    }
    else
    {
        port->status |= UPSTAT_DCD_ENABLE;
    }

    old_hw_stopped = port->hw_stopped;
    uint32_t mctrl;
    port->ops->get_mctrl(port, &mctrl);
    port->hw_stopped = uart_softcts_mode(port) && !(mctrl & TIOCM_CTS);
    if (port->hw_stopped != old_hw_stopped)
    {
        if (!old_hw_stopped)
        {
            port->ops->stop_tx(port);
        }
        else
        {
            serial_core_start(state);
        }
    }
    spinlock_release(&port->lock);
}

INTERNAL status_t serial_port_startup(tty_struct_t *tty, uart_state_t *state)
{
    uart_port_t *port = uart_port_ref_lock(state);

    if (port->type == PORT_UNKNOWN)
    {
        uart_port_unlock_deref(port);
        KERRNO_RETURN(KERRNO_UNSUCCESS, "port->type = %u\n", port->type);
    }

    status_t ret = ringbuf_init(1, PAGE_SIZE, &port->buffer);
    if (ret)
    {
        uart_port_unlock_deref(port);
        LOG_RETURN(ret);
    }

    trace_info(MODULE, "port = %p\n", port);
    trace_info(MODULE, "state = %p\n", state);
    trace_info(MODULE, "port->ops->startup = %p\n", port->ops->startup);
    ret = port->ops->startup(port);
    if (ret == 0)
    {
        tty->termios.c_oflag |= ONLCR;
        if (uart_console(port) && port->cons->cflag)
        {
            tty->termios.c_cflag = port->cons->cflag;
            tty->termios.c_ispeed = port->cons->ispeed;
            tty->termios.c_ospeed = port->cons->ospeed;
            port->cons->cflag = 0;
            port->cons->ispeed = 0;
            port->cons->ospeed = 0;
        }

        uart_change_line_settings(tty, state, NULL);
    }

    uart_port_unlock_deref(port);
    return ret;
}

INTERNAL status_t serial_startup(tty_struct_t *tty, uart_state_t *state)
{
    if (state->initialized)
    {
        return KERRNO_SUCCESS;
    }

    return serial_port_startup(tty, state);
}

status_t uart_tty_write(tty_struct_t *tty, const uint8_t *buf, size_t count, ssize_t *size_out)
{
    ENTER_FUNC("%p, %p, %u, %p", tty, buf, count, size_out);
    uart_state_t *state = tty->tty_dev->driver_data;

    if (!count)
    {
        *size_out = 0;
        return KERRNO_SUCCESS;
    }

    uart_port_t *port = uart_port_ref_lock(state);

    ssize_t bytes = 0;
    for (size_t i = 0; i < count; i++)
    {
        ringbuf_write(port->buffer, (uint8_t *)&buf[i]);
        bytes++;
    }

    status_t ret = serial_core_start(state);
    if (ret)
    {
        uart_port_unlock_deref(port);
        KERRNO_RETURN_NO_PRINT(KERRNO_PARTIAL_WRITE);
    }

    uart_port_unlock_deref(port);

    if (size_out)
    {
        *size_out = bytes;
    }
    return KERRNO_SUCCESS;
}

status_t serial_tty_open(tty_struct_t *tty, vfs_node_t *filp)
{
    uart_state_t *state = tty->tty_dev->driver_data;

    status_t ret = serial_startup(tty, state);

    if (ret)
    {
        LOG_RETURN(ret);
    }
    state->initialized = 1;

    return KERRNO_SUCCESS;
}

status_t serial_tty_install(tty_driver_t *driver, tty_struct_t *tty)
{
    struct uart_driver *drv = driver->driver_state;
    struct uart_state *state = drv->state + tty->index;

    tty->tty_dev->driver_data = state;

    return tty_standard_install(driver, tty);
}

status_t serial_xchar_out(uart_port_t *uport, int offset)
{
    status_t ret = serial_port_out(uport, offset, uport->x_char);
    uport->icount.tx++;
    uport->x_char = 0;
    return ret;
}

status_t serial_out_buffer(uart_port_t *port, uint8_t *buf, size_t chars, size_t *out_size)
{
    status_t ret = 0;
    size_t byte_count;
    for (size_t i = 0; i < chars; i++)
    {
        size_t obj_size;
        ret = ringbuf_read(port->buffer, &buf[i], &obj_size);
        if (obj_size != sizeof(uint8_t) || ret)
        {
            *out_size = i;
            ret = KERRNO_PARTIAL_READ;
            goto return_out;
        }
        byte_count++;
    }

    *out_size = byte_count;

return_out:
    port->icount.tx += byte_count;

    return ret;
}

status_t serial_get_buffer(uart_port_t *port, uint8_t *ch, size_t *out_size)
{
    size_t chars;

    status_t ret = ringbuf_read(port->buffer, ch, &chars);
    if (ret)
    {
        *out_size = 0;
        KERRNO_RETURN_NO_PRINT(KERRNO_PARTIAL_READ);
    }
    port->icount.tx += chars;
    *out_size = chars;

    return KERRNO_SUCCESS;
}

INTERNAL const char *uart_get_mmio_width(uart_port_t *port)
{
    switch (port->iotype)
    {
        case SERIAL_IO_TYPE_MEM16 :
            return "16";
        case SERIAL_IO_TYPE_MEM32 :
        case SERIAL_IO_TYPE_MEM32BE :
            return "32";
        case SERIAL_IO_TYPE_AU :
        case SERIAL_IO_TYPE_MEM :
        default :
            return "";
    }
}

INTERNAL const char *uart_type(struct uart_port *port)
{
    const char *str = NULL;

    if (port->ops->type)
    {
        port->ops->type(port, &str);
    }

    if (!str)
    {
        str = "unknown";
    }

    return str;
}

bool uart_iotype_mmio(serial_io_type_t iotype)
{
    switch (iotype)
    {
        case SERIAL_IO_TYPE_MEM :
        case SERIAL_IO_TYPE_MEM32 :
        case SERIAL_IO_TYPE_AU :
        case SERIAL_IO_TYPE_TSI :
        case SERIAL_IO_TYPE_MEM32BE :
        case SERIAL_IO_TYPE_MEM16 :
            return true;
        default :
            return false;
    }
}

bool uart_iotype_io(serial_io_type_t iotype)
{
    switch (iotype)
    {
        case SERIAL_IO_TYPE_IO_PORT :
        case SERIAL_IO_TYPE_HUB6 :
            return true;
        default :
            return false;
    }
}

void uart_core_get_ioinfos(uart_port_t *port, char *buf, size_t size)
{
    int end = 0;
    if (uart_iotype_mmio(port->iotype))
    {
        end = scnprintf(buf, size, " MMIO%s:%pa\n", uart_get_mmio_width(port), &port->mapbase);
    }
    else if (uart_iotype_io(port->iotype))
    {
        if (port->iotype == SERIAL_IO_TYPE_IO_PORT)
        {
            end = scnprintf(buf, size, " I/O:0x%lx\n", port->iobase);
        }
        else if (port->iotype == SERIAL_IO_TYPE_HUB6)
        {
            end = scnprintf(buf, size, " I/O:0x%lx, offset 0x%x\n", port->iobase, /* port->hub6 */ 0);
        }
    }
    buf[end] = '\0';
}

INTERNAL ALWAYS_INLINE void uart_report_port(uart_driver_t *drv, uart_port_t *port)
{
    char ioinfos[64];

    uart_core_get_ioinfos(port, ioinfos, sizeof(ioinfos));

    pr_info("%s%s%s%s (irq = %u, base_baud = %u) is a %s\n",
            port->dev ? dev_name(port->dev) : "", port->dev ? ": " : "",
            port->name, ioinfos, port->irq, port->uartclk / 16, uart_type(port));

    if (port->flags & UPF_MAGIC_MULTIPLIER)
    {
        pr_info("%s%s%s extra baud rates supported: %u, %u\n",
                port->dev ? dev_name(port->dev) : "",
                port->dev ? ": " : "",
                port->name,
                port->uartclk / 8, port->uartclk / 4);
    }
}

void uart_core_get_baud_rate(uart_port_t *port, termios_t *termios, const termios_t *old, uint32_t min, uint32_t max, speed_t *out)
{
    // ENTER_FUNC("%p, %p, %p, %u, %u, %p", port, termios, old, min, max, out);
    uint32_t try;
    speed_t baud;
    speed_t altbaud;
    upf_t flags = port->flags & UPF_SPD_MASK;

    switch (flags)
    {
        case UPF_SPD_HI :
            altbaud = 57600;
            break;
        case UPF_SPD_VHI :
            altbaud = 115200;
            break;
        case UPF_SPD_SHI :
            altbaud = 230400;
            break;
        case UPF_SPD_WARP :
            altbaud = 460800;
            break;
        default :
            altbaud = 38400;
            break;
    }

    for (try = 0; try < 2; try++)
    {
        baud = tty_termios_baud_rate(termios);

        if (try == 0 && baud == 38400)
        {
            baud = altbaud;
        }

        if (baud == 0)
        {
            *out = max(min, 9600);
            return;
        }

        if (baud >= min && baud <= max)
        {
            *out = baud;
            return;
        }

        termios->c_cflag &= ~CBAUD;
        if (old)
        {
            baud = tty_termios_baud_rate(old);
            tty_termios_encode_baud_rate(termios, baud, baud);
            old = NULL;
            continue;
        }

        if (baud <= min)
        {
            baud = min + 1;
        }
        else
        {
            baud = max - 1;
        }

        tty_termios_encode_baud_rate(termios, baud, baud);
    }

    KERNEL_PANIC(MODULE, "This should never happen\n");
}

void uart_core_get_divisor(uart_port_t *port, speed_t baud, uint32_t *out)
{
    uint32_t quot;

    /*
     * Old custom speed handling.
     */
    if (baud == 38400 && (port->flags & UPF_SPD_MASK) == UPF_SPD_CUST)
    {
        quot = port->custom_divisor;
    }
    else
    {
        quot = DIV_ROUND_CLOSEST(port->uartclk, 16 * baud);
    }

    *out = quot;
}

#if CONFIG_SERIAL_CORE_CONSOLE == 1

status_t uart_core_console_write(struct uart_port *port, const char *s, size_t count, status_t (*putchar)(uart_port_t *, unsigned char))
{
    size_t i;

    for (i = 0; i < count; i++, s++)
    {
        if (*s == '\n')
        {
            putchar(port, '\r');
        }
        putchar(port, *s);
    }
    return KERRNO_SUCCESS;
}

void uart_core_parse_options(const char *options, uint32_t *baud, int *parity, int *bits, int *flow)
{
    const char *s = options;

    strtoul(s, 10, baud);
    while (*s >= '0' && *s <= '9')
    {
        s++;
    }
    if (*s)
    {
        *parity = *s++;
    }
    if (*s)
    {
        *bits = *s++ - '0';
    }
    if (*s)
    {
        *flow = *s;
    }
}

status_t uart_core_parse_earlycon(char *p, serial_io_type_t *iotype, paddr_t *addr, char **options)
{
    if (strncmp(p, "mmio,", 5) == 0)
    {
        *iotype = SERIAL_IO_TYPE_MEM;
        p += 5;
    }
    else if (strncmp(p, "mmio16,", 7) == 0)
    {
        *iotype = SERIAL_IO_TYPE_MEM16;
        p += 7;
    }
    else if (strncmp(p, "mmio32,", 7) == 0)
    {
        *iotype = SERIAL_IO_TYPE_MEM32;
        p += 7;
    }
    else if (strncmp(p, "mmio32be,", 9) == 0)
    {
        *iotype = SERIAL_IO_TYPE_MEM32BE;
        p += 9;
    }
    else if (strncmp(p, "mmio32native,", 13) == 0)
    {
        *iotype = IS_ENABLED(CONFIG_CPU_BIG_ENDIAN) ? SERIAL_IO_TYPE_MEM32BE : SERIAL_IO_TYPE_MEM32;
        p += 13;
    }
    else if (strncmp(p, "io,", 3) == 0)
    {
        *iotype = SERIAL_IO_TYPE_IO_PORT;
        p += 3;
    }
    else if (strncmp(p, "0x", 2) == 0)
    {
        *iotype = SERIAL_IO_TYPE_MEM;
    }
    else
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_BAD_VALUE, "");
    }

    strtoull(p, 0, (uint64_t *)addr);
    p = strchr(p, ',');
    if (p)
    {
        p++;
    }

    *options = p;
    return KERRNO_SUCCESS;
}

status_t uart_core_set_options(uart_port_t *port, console_t *co, int baud, int parity, int bits, int flow)
{
    ENTER_FUNC("%p, %p, %u, %u, %u, %u", port, co, baud, parity, bits, flow);
    if (/* !uart_console_registered_locked(port) && */ !port->console_reinit)
    {
        // uart_port_spin_lock_init(port);
    }

    termios_t termios;
    memset(&termios, 0, sizeof(termios_t));

    termios.c_cflag |= CREAD | HUPCL | CLOCAL;
    tty_termios_encode_baud_rate(&termios, baud, baud);

    if (bits == 7)
    {
        termios.c_cflag |= CS7;
    }
    else
    {
        termios.c_cflag |= CS8;
    }

    switch (parity)
    {
        case 'o' :
        case 'O' :
            termios.c_cflag |= PARODD;
            FALLTHROUGH;
        case 'e' :
        case 'E' :
            termios.c_cflag |= PARENB;
            break;
    }

    if (flow == 'r')
    {
        termios.c_cflag |= CRTSCTS;
    }

    port->mctrl |= TIOCM_DTR;

    termios_t dummy;
    port->ops->set_termios(port, &termios, &dummy);
    // trace_debug(MODULE, "here1");
    if (flow == 'r' && (termios.c_cflag & CRTSCTS))
    {
        uart_port_lock_irqsave(port);
        port->status |= UPSTAT_CTS_ENABLE;
        uart_port_unlock_irqsave(port);
    }

    if (co)
    {
        co->cflag = termios.c_cflag;
        co->ispeed = termios.c_ispeed;
        co->ospeed = termios.c_ospeed;
    }

    return KERRNO_SUCCESS;
}

#endif

const tty_ops_t uart_ops = {
    .tty_install = serial_tty_install,
    .tty_open = serial_tty_open,
    // .close		= uart_close,
    .tty_write = uart_tty_write,
    // .put_char	= uart_put_char,
    // .flush_chars	= uart_flush_chars,
    // .write_room	= uart_write_room,
    // .chars_in_buffer= uart_chars_in_buffer,
    // .flush_buffer	= uart_flush_buffer,
    // .ioctl		= uart_ioctl,
    // .throttle	= uart_throttle,
    // .unthrottle	= uart_unthrottle,
    // .send_xchar	= uart_send_xchar,
    // .set_termios	= uart_set_termios,
    // .set_ldisc	= uart_set_ldisc,
    // .stop		= uart_stop,
    // .start		= uart_start,
    // .hangup		= uart_hangup,
    // .break_ctl	= uart_break_ctl,
    // .wait_until_sent= uart_wait_until_sent,
    // #ifdef CONFIG_PROC_FS
    // .proc_show	= uart_proc_show,
    // #endif
    // .tiocmget	= uart_tiocmget,
    // .tiocmset	= uart_tiocmset,
    // .set_serial	= uart_set_info_user,
    // .get_serial	= uart_get_info_user,
    // .get_icount	= uart_get_icount,
    // #ifdef CONFIG_CONSOLE_POLL
    // 	.poll_init	= uart_poll_init,
    // 	.poll_get_char	= uart_poll_get_char,
    // 	.poll_put_char	= uart_poll_put_char,
    // #endif
};

status_t uart_core_register_driver(uart_driver_t *uart_drv)
{
    uart_drv->state = kzmalloc(sizeof(uart_state_t) * uart_drv->nr);
    if (!uart_drv->state)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_ALLOC_FAILED);
    }

    tty_driver_t *tty_drv;
    status_t ret = tty_alloc_driver(uart_drv->nr, TTY_DRIVER_REAL_RAW | TTY_DRIVER_RESET_TERMIOS, &tty_drv);
    if (ret)
    {
        KERNEL_PANIC(MODULE, "Couldn't allocate uart driver\n");
    }

    uart_drv->tty_driver = tty_drv;

    tty_drv->driver_name = uart_drv->driver_name;
    tty_drv->name = uart_drv->dev_name;
    tty_drv->device = 2;
    tty_drv->major = uart_drv->major;
    tty_drv->minor_start = 1;
    tty_drv->type = TTY_DRIVER_TYPE_SERIAL;
    tty_drv->subtype = SERIAL_TYPE_NORMAL;
    tty_drv->init_termios = tty_std_termios;
    tty_drv->init_termios.c_cflag = B9600 | CS8 | CREAD | HUPCL | CLOCAL;
    tty_drv->init_termios.c_ispeed = tty_drv->init_termios.c_ospeed = 9600;
    tty_drv->driver_state = uart_drv;
    tty_set_operations(tty_drv, &uart_ops);

    ret = tty_register_driver(tty_drv, NULL);
    if (!ret)
    {
        for (int i = 0; i < uart_drv->nr; i++)
        {
            uart_state_t *state = uart_drv->state + i;
            state->tty = tty_drv->ttys[i];
        }
        LOG_RETURN(ret);
    }
    KERNEL_PANIC(MODULE, "Couldn't register uart driver\n");
    return ret;
}

status_t uart_core_console_device(console_t *co, int *index, tty_driver_t **out_drv)
{
    ENTER_FUNC("%p, %p, %p", co, index, out_drv);
    uart_driver_t *p = co->data;
    *index = co->index;
    *out_drv = p->tty_driver;
    return KERRNO_SUCCESS;
}

INTERNAL void uart_configure_port(uart_driver_t *drv, uart_state_t *state, uart_port_t *port)
{
    if (uart_iotype_mmio(port->iotype) || uart_iotype_io(port->iotype))
    {
        if (!port->iobase && !port->mapbase && !port->membase)
        {
            return;
        }
    }

    uint32_t flags = 0;
    if (port->flags & UPF_AUTO_IRQ)
    {
        flags |= UART_CONFIG_IRQ;
    }
    if (port->flags & UPF_BOOT_AUTOCONF)
    {
        if (!(port->flags & UPF_FIXED_TYPE))
        {
            port->type = PORT_UNKNOWN;
            flags |= UART_CONFIG_TYPE;
        }

        if (uart_console(port))
        {
            console_lock();
        }
        port->ops->config_port(port, flags);
        if (uart_console(port))
        {
            console_unlock();
        }
    }

    if (port->type != PORT_UNKNOWN)
    {
        uart_report_port(drv, port);

        if (uart_console(port))
        {
            console_lock();
        }

        spinlock_acquire(&port->lock);
        {
            unsigned int mask = TIOCM_DTR;

            if (serial_console_hwflow_active(port))
            {
                mask |= TIOCM_RTS;
            }

            port->mctrl &= mask;
        }
        spinlock_release(&port->lock);

        // uart_rs485_config(port);

        if (uart_console(port))
        {
            console_unlock();
        }

        if (port->cons && !console_is_registered(port->cons))
        {
            console_register(port->cons);
        }
    }
}

INTERNAL status_t serial_core_add_one_port(uart_driver_t *drv, uart_port_t *port)
{
    ENTER_FUNC("%p, %p", drv, port);
    if (port->line >= drv->nr)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_BAD_VALUE);
    }

    uart_state_t *state = drv->state + port->line;
    if (state->uart_port)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_BAD_VALUE);
    }

    port->name = (char *)kzmalloc(strlen(drv->dev_name) + 2);
    sprintf(port->name, "%s%u", drv->dev_name, drv->tty_driver->name_base + port->line);
    if (!port->name)
    {
        KERRNO_RETURN_NO_PRINT(KERRNO_ALLOC_FAILED);
    }

    state->refcount++;
    state->uart_port = port;
    port->state = state;

    uart_port_set_cons(port, drv->cons);
    port->minor = drv->tty_driver->minor_start + port->line;

    uart_configure_port(drv, state, port);

    port->flags &= ~UPF_DEAD;

    tty_struct_t *tty = state->tty;
    tty_dev_t *dev = tty->tty_dev;
    dev->driver_data = state;

    trace_info(MODULE, "state->uart_port = %p\n", state->uart_port);
    trace_info(MODULE, "port->type = %u\n", port->type);
    trace_info(MODULE, "state = %p\n", state);
    trace_info(MODULE, "port = %p\n", port);

    return KERRNO_SUCCESS;
}

INTERNAL serial_ctrl_device_t *serial_core_get_ctrl_dev(serial_port_device_t *port_dev)
{
    device_t *dev = &port_dev->dev;

    return to_serial_base_ctrl_device(dev->parent);
}

serial_ctrl_device_t *serial_core_ctrl_find(uart_driver_t *drv, device_t *phys_dev, int ctrl_id)
{
    ENTER_FUNC("%p, %p, 0x%x", drv, phys_dev, ctrl_id);
    uart_state_t *state;
    int i;

    for (i = 0; i < drv->nr; i++)
    {
        state = drv->state + i;
        if (!state->uart_port || !state->uart_port->port_dev)
        {
            continue;
        }

        if (state->uart_port->dev == phys_dev && state->uart_port->ctrl_id == ctrl_id)
        {
            return serial_core_get_ctrl_dev(state->uart_port->port_dev);
        }
    }

    return NULL;
}

INTERNAL status_t serial_core_ctrl_device_add(uart_port_t *uart_port, serial_ctrl_device_t **out)
{
    return serial_base_ctrl_add(uart_port, uart_port->dev, out);
}

INTERNAL status_t serial_core_port_device_add(serial_ctrl_device_t *ctrl_dev, uart_port_t *uart_port)
{
    serial_port_device_t *port_dev = NULL;

    status_t ret = 0;

    ret = serial_base_port_add(uart_port, ctrl_dev, &port_dev);
    if (ret)
    {
        return ret;
    }

    uart_port->port_dev = port_dev;

    return KERRNO_SUCCESS;
}

status_t serial_core_register_port(uart_driver_t *uart_drv, uart_port_t *uart_port)
{
    ENTER_FUNC("%p, %p", uart_drv, uart_port)
    uart_port->flags |= UPF_DEAD;

    status_t ret = 0;
    serial_ctrl_device_t *ctrl_dev = serial_core_ctrl_find(uart_drv, uart_port->dev, uart_port->ctrl_id);
    if (!ctrl_dev)
    {
        ret = serial_core_ctrl_device_add(uart_port, &ctrl_dev);
        KERRNO_CHECK_AND_RETURN(ret);
    }

    ret = serial_core_port_device_add(ctrl_dev, uart_port);
    KERRNO_CHECK_AND_RETURN(ret);

    ret = serial_core_add_one_port(uart_drv, uart_port);
    KERRNO_CHECK_AND_RETURN(ret);

    return KERRNO_SUCCESS;
}

