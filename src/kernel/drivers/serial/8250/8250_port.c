/*
 * File: 8250_port.c
 * File Created: 18 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 18 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/serial/8250/8250_port.h"
#include "drivers/serial/8250/8250.h"
#include "drivers/serial/serial_port.h"
#include "drivers/serial/serial_core.h"
#include "drivers/serial/serial_reg.h"
#include "drivers/serial/serial.h"

#include "interrupt/interrupt_flags.h"
#include "irq/irq.h"

#include "resource/resource.h"

#include "mm/ioremap.h"

#include "dev/device.h"
#include "dev/dev_console.h"

#include "drivers/tty/tty.h"

#include "debug/debug.h"

#include "ringbuf/ringbuf.h"

#include "asm/io_arch.h"

#include "timer/timer.h"

#include "string.h"

#include <array.h>
#include <config.h>

#define MODULE "8250-port"

typedef struct serial8250_config
{
    const char *name;
    unsigned short fifo_size;
    unsigned short tx_loadsz;
    unsigned char fcr;
    // unsigned char	rxtrig_bytes[UART_FCR_R_TRIG_MAX_STATE];
    unsigned int flags;
} serial8250_config_t;

static const serial8250_config_t uart_config[] = {
    [PORT_UNKNOWN] = {
        .name = "unknown",
        .fifo_size = 1,
        .tx_loadsz = 1,
    },
    [PORT_8250] = {
        .name = "8250",
        .fifo_size = 1,
        .tx_loadsz = 1,
    },
    [PORT_16450] = {
        .name = "16450",
        .fifo_size = 1,
        .tx_loadsz = 1,
    },
    [PORT_16550] = {
        .name = "16550",
        .fifo_size = 1,
        .tx_loadsz = 1,
    },
    [PORT_16550A] = {
        .name = "16550A",
        .fifo_size = 16,
        .tx_loadsz = 16,
        // .fcr = UART_FCR_ENABLE_FIFO | UART_FCR_R_TRIG_10,
        // .rxtrig_bytes = {1, 4, 8, 14},
        // .flags = UART_CAP_FIFO,
    },
};

INTERNAL void serial_port_out_sync(uart_port_t *p, int offset, int value)
{
    uint32_t _unused;
    if (uart_iotype_mmio(p->iotype))
    {
        p->serial_out(p, offset, value);
        p->serial_in(p, UART_LCR, &_unused);
    }
    else
    {
        p->serial_out(p, offset, value);
    }
}

INTERNAL status_t default_serial_dl_read(uart_8250_port_t *up, uint32_t *out)
{
    uint32_t dll = 0;
    serial_in(up, UART_DLL, &dll);
    uint32_t dlm = 0;
    serial_in(up, UART_DLM, &dlm);

    *out = dll | dlm << 8;
    return KERRNO_SUCCESS;
}

INTERNAL status_t default_serial_dl_write(uart_8250_port_t *up, uint32_t value)
{
    serial_out(up, UART_DLL, value & 0xFF);
    return serial_out(up, UART_DLM, value >> 8 & 0xFF);
}

#ifdef CONFIG_HAS_IOPORT
status_t io_serial_in(uart_port_t *p, off_t offset, uint32_t *data_out)
{
    offset = offset << p->regshift;
    *data_out = inb(p->iobase + offset);
    return KERRNO_SUCCESS;
}

status_t io_serial_out(uart_port_t *p, off_t offset, uint32_t value)
{
    offset = offset << p->regshift;
    outb(p->iobase + offset, value);
    return KERRNO_SUCCESS;
}
#endif

status_t no_serial_in(uart_port_t *p, off_t offset, uint32_t *data_out)
{
    *data_out = ~0u;
    return KERRNO_SUCCESS;
}

status_t no_serial_out(uart_port_t *p, off_t offset, uint32_t value)
{
    return KERRNO_SUCCESS;
}

INTERNAL status_t serial8250_default_handle_irq(uart_port_t *port);

INTERNAL void serial8250_set_io_from_upio(uart_port_t *p)
{
    uart_8250_port_t *up = to_uart_8250_port(p);

    up->dl_read = default_serial_dl_read;
    up->dl_write = default_serial_dl_write;

    switch (p->iotype)
    {
            // #ifdef CONFIG_HAS_IOPORT
            //         case UPIO_HUB6 :
            //             p->serial_in = hub6_serial_in;
            //             p->serial_out = hub6_serial_out;
            //             break;
            // #endif

            //         case UPIO_MEM :
            //             p->serial_in = mem_serial_in;
            //             p->serial_out = mem_serial_out;
            //             break;

            //         case UPIO_MEM16 :
            //             p->serial_in = mem16_serial_in;
            //             p->serial_out = mem16_serial_out;
            //             break;

            //         case UPIO_MEM32 :
            //             p->serial_in = mem32_serial_in;
            //             p->serial_out = mem32_serial_out;
            //             break;

            //         case UPIO_MEM32BE :
            //             p->serial_in = mem32be_serial_in;
            //             p->serial_out = mem32be_serial_out;
            //             break;
            // #ifdef CONFIG_HAS_IOPORT
        case SERIAL_IO_TYPE_IO_PORT :
            p->serial_in = io_serial_in;
            p->serial_out = io_serial_out;
            break;
            // #endif
            // case UPIO_AU :
            //     break;
        default :
            if (p->iotype != SERIAL_IO_TYPE_IO_PORT || p->iobase)
            {
                trace_warn(MODULE, "Unsupported UART type 0x%x\n", p->iotype);
            }
            p->serial_in = no_serial_in;
            p->serial_out = no_serial_out;
    }

    up->cur_iotype = p->iotype;
    p->handle_irq = serial8250_default_handle_irq;
}

void serial8250_clear_fifos(uart_8250_port_t *p)
{
    if (p->capabilities & UART_CAP_FIFO)
    {
        serial_out(p, UART_FCR, UART_FCR_ENABLE_FIFO);
        serial_out(p, UART_FCR, UART_FCR_ENABLE_FIFO | UART_FCR_CLEAR_RCVR | UART_FCR_CLEAR_XMIT);
        serial_out(p, UART_FCR, 0);
    }
}

void serial8250_clear_and_reinit_fifos(uart_8250_port_t *p)
{
    serial8250_clear_fifos(p);
    serial_out(p, UART_FCR, p->fcr);
}

INTERNAL void serial8250_rpm_put_tx(uart_8250_port_t *p)
{
    if (!(p->capabilities & UART_CAP_RPM))
    {
        return;
    }

    p->rpm_tx_active = 0;
    if (!p->rpm_tx_active)
    {
        return;
    }
    // pm_runtime_put_autosuspend(p->port.dev);
}

INTERNAL void serial8250_clear_interrupts(uart_port_t *port)
{
    uint32_t _unused;
    serial_port_in(port, UART_LSR, &_unused);
    serial_port_in(port, UART_RX, &_unused);
    serial_port_in(port, UART_IIR, &_unused);
    serial_port_in(port, UART_MSR, &_unused);
}

INTERNAL void __serial8250_clear_IER(uart_8250_port_t *up)
{
    if (up->capabilities & UART_CAP_UUE)
    {
        serial_out(up, UART_IER, UART_IER_UUE);
    }
    else
    {
        serial_out(up, UART_IER, 0);
    }
}

INTERNAL ALWAYS_INLINE void serial8250_clear_IER(uart_8250_port_t *up)
{
    if (spinlock_is_locked(&up->port.lock))
    {
        return;
    }

    __serial8250_clear_IER(up);
}

INTERNAL int size_fifo(uart_8250_port_t *up)
{
    uint32_t old_fcr;
    uint32_t old_mcr;
    uint32_t old_lcr;
    uint32_t old_dl;
    int count;

    serial_in(up, UART_LCR, &old_lcr);
    serial_out(up, UART_LCR, 0);

    serial_in(up, UART_FCR, &old_fcr);
    old_mcr = serial8250_in_MCR(up);
    serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO | UART_FCR_CLEAR_RCVR | UART_FCR_CLEAR_XMIT);
    serial8250_out_MCR(up, UART_MCR_LOOP);

    serial_out(up, UART_LCR, UART_LCR_CONF_MODE_A);
    serial_dl_read(up, &old_dl);
    serial_dl_write(up, 0x0001);
    serial_out(up, UART_LCR, UART_LCR_WLEN8);

    for (count = 0; count < 256; count++)
    {
        serial_out(up, UART_TX, count);
    }
    // mdelay(20); /* FIXME - schedule_timeout */
    uint32_t data_lsr;
    uint32_t data;
    for (count = 0; (!serial_in(up, UART_LSR, &data_lsr) && data_lsr & UART_LSR_DR) && (count < 256); count++)
    {
        serial_in(up, UART_RX, &data);
    }
    serial_out(up, UART_FCR, old_fcr);
    serial8250_out_MCR(up, old_mcr);
    serial_out(up, UART_LCR, UART_LCR_CONF_MODE_A);
    serial_dl_write(up, old_dl);
    serial_out(up, UART_LCR, old_lcr);

    return count;
}

void serial8250_handle_irq_locked(uart_port_t *port, uart_8250_port_t *up, uint32_t iir)
{
    // struct tty_port *tport = &port->state->port;
    bool skip_rx = false;
    uint32_t _unused;
    uint16_t status;

    spinlock_acquire(&port->lock);

    status = serial_lsr_in(up);

    if (!(status & UART_LSR_DR) && (status & UART_LSR_FIFOE))
    {
        serial8250_clear_and_reinit_fifos(up);
    }

    if (!(status & (UART_LSR_FIFOE | UART_LSR_BRK_ERROR_BITS)) && (port->status & (UPSTAT_AUTOCTS | UPSTAT_AUTORTS)) && !(up->ier & (UART_IER_RLSI | UART_IER_RDI)))
    {
        skip_rx = true;
    }

    if (status & (UART_LSR_DR | UART_LSR_BI) && !skip_rx)
    {
        // struct irq_data *d;

        // d = irq_get_irq_data(port->irq);
        // if (d && irqd_is_wakeup_set(d))
        // {
        //     pm_wakeup_event(tport->tty->dev, 0);
        // }
        // if (!up->dma || handle_rx_dma(up, iir))
        // {
        //     status = serial8250_rx_chars(up, status);
        // }
    }

    serial8250_modem_status(up, &_unused);
    if ((status & UART_LSR_THRE) && (up->ier & UART_IER_THRI))
    {
        {
            serial8250_tx_chars(up);
        }
        // else if (!up->dma->tx_running)
        // {
        //     __stop_tx(up);
        // }
    }
    spinlock_release(&port->lock);
}

status_t serial8250_handle_irq(uart_port_t *port, uint32_t iir)
{
    ENTER_FUNC("%p, 0x%x", port, iir);
    uart_8250_port_t *up = to_uart_8250_port(port);
    if (iir & UART_IIR_NO_INT)
    {
        return 0;
    }

    // spinlock_acquire(&port->lock);
    serial8250_handle_irq_locked(port, up, iir);
    // spinlock_release(&port->lock);

    return 1;
}

INTERNAL status_t serial8250_default_handle_irq(uart_port_t *port)
{
    uint32_t iir;
    status_t ret;

    serial_port_in(port, UART_IIR, &iir);
    ret = serial8250_handle_irq(port, iir);

    return ret;
}

INTERNAL status_t serial8250_tx_threshold_handle_irq(uart_port_t *port)
{
    uart_8250_port_t *up = to_uart_8250_port(port);
    uint32_t iir;
    serial_port_in(port, UART_IIR, &iir);

    /* TX Threshold IRQ triggered so load up FIFO */
    if ((iir & UART_IIR_ID) == UART_IIR_THRI)
    {
        uart_port_lock_irqsave(port);
        serial8250_tx_chars(up);
        uart_port_unlock_irqsave(port);
    }

    serial_port_in(port, UART_IIR, &iir);
    return serial8250_handle_irq(port, iir);
}

void serial8250_do_set_mctrl(uart_port_t *port, uint32_t mctrl)
{
    uart_8250_port_t *up = to_uart_8250_port(port);
    uint8_t mcr;

    mcr = serial8250_TIOCM_to_MCR(mctrl);

    mcr |= up->mcr;

    serial8250_out_MCR(up, mcr);
}

INTERNAL void serial8250_set_mctrl(uart_port_t *port, uint32_t mctrl)
{
    // ENTER_FUNC("%p, %p, %u", port, up, mctrl);
    if (port->set_mctrl)
    {
        port->set_mctrl(port, mctrl);
    }
    else
    {
        serial8250_do_set_mctrl(port, mctrl);
    }
}

INTERNAL bool wait_for_lsr(uart_8250_port_t *up, int bits)
{
    // ENTER_FUNC("%p, 0x%x", up, bits);
    uint32_t status;
    uint32_t tmout;

    if (up->port.frame_time)
    {
        tmout = up->port.frame_time * 2 / NSEC_PER_USEC;
    }
    else
    {
        tmout = 10000;
    }

    for (;;)
    {
        status = serial_lsr_in(up);

        if ((status & bits) == bits)
        {
            break;
        }
        if (--tmout == 0)
        {
            break;
        }
        // udelay(1);
        // touch_nmi_watchdog();
    }

    return tmout != 0;
}

void serial8250_wait_for_xmitr(uart_8250_port_t *up, int bits)
{
    uint32_t tmout;
    bool tx_ready;

    tx_ready = wait_for_lsr(up, bits);

    if (serial_console_hwflow_active(&up->port) && !up->canary)
    {
        for (tmout = 1000000; tmout; tmout--)
        {
            uint32_t msr;
            serial_in(up, UART_MSR, &msr);
            up->msr_saved_flags |= msr & MSR_SAVE_FLAGS;
            if (msr & UART_MSR_CTS)
            {
                if (!tx_ready)
                {
                    wait_for_lsr(up, bits);
                }
                break;
            }
            // udelay(1);
            // touch_nmi_watchdog();
        }
    }
}

INTERNAL void serial8250_set_fcr(uart_port_t *port, uart_8250_port_t *up, termios_t *termios)
{
    // ENTER_FUNC("%p, %p, %p", port, up, termios);
    bool is_16750 = port->type == PORT_16750;

    if (is_16750)
    {
        serial_port_out(port, UART_FCR, up->fcr);
    }

    serial_port_out(port, UART_LCR, up->lcr);

    if (is_16750)
    {
        return;
    }

    if (up->fcr & UART_FCR_ENABLE_FIFO)
    {
        serial_port_out(port, UART_FCR, UART_FCR_ENABLE_FIFO);
    }

    serial_port_out(port, UART_FCR, up->fcr);
}

void serial8250_do_set_divisor(uart_port_t *port, uart_8250_port_t *up, speed_t baud, uint32_t quot)
{
    // ENTER_FUNC("%p, %p, %u, %u", port, up, baud, quot);
    // if (is_omap1510_8250(up))
    // {
    //     if (baud == 115200)
    //     {
    //         quot = 1;
    //         serial_port_out(port, UART_OMAP_OSC_12M_SEL, 1);
    //     }
    //     else
    //     {
    //         serial_port_out(port, UART_OMAP_OSC_12M_SEL, 0);
    //     }
    // }

    /*
     * For NatSemi, switch to bank 2 not bank 1, to avoid resetting EXCR2,
     * otherwise just set DLAB
     */
    if (up->capabilities & UART_NATSEMI)
    {
        serial_port_out(port, UART_LCR, 0xE0);
    }
    else
    {
        serial_port_out(port, UART_LCR, up->lcr | UART_LCR_DLAB);
    }

    serial_dl_write(up, quot);
}

INTERNAL void serial8250_set_divisor(uart_port_t *port, uart_8250_port_t *up, speed_t baud, uint32_t quot, uint32_t quot_frac)
{
    // ENTER_FUNC("%p, %p, %u, %u, %u", port, up, baud, quot, quot_frac);
    if (port->set_divisor)
    {
        port->set_divisor(port, baud, quot, quot_frac);
    }
    else
    {
        serial8250_do_set_divisor(port, up, baud, quot);
    }
}

INTERNAL void serial8250_set_efr(uart_port_t *port, uart_8250_port_t *up, termios_t *termios)
{
    uint8_t efr_reg = UART_EFR;
    uint8_t efr = 0;

    if (!(up->capabilities & UART_CAP_EFR))
    {
        return;
    }

    if (termios->c_cflag & CRTSCTS)
    {
        efr |= UART_EFR_CTS;
    }

    if (port->flags & UPF_EXAR_EFR)
    {
        efr_reg = UART_XR_EFR;
    }

    serial_port_out(port, UART_LCR, UART_LCR_CONF_MODE_B);
    serial_port_out(port, efr_reg, efr);
}

INTERNAL void serial8250_set_ier(uart_port_t *port, uart_8250_port_t *up, termios_t *termios)
{
    /* CTS flow control flag and modem status interrupts */
    up->ier &= ~UART_IER_MSI;
    if (!(up->bugs & UART_BUG_NOMSR) && UART_ENABLE_MS(&up->port, termios->c_cflag))
    {
        up->ier |= UART_IER_MSI;
    }
    if (up->capabilities & UART_CAP_UUE)
    {
        up->ier |= UART_IER_UUE;
    }
    if (up->capabilities & UART_CAP_RTOIE)
    {
        up->ier |= UART_IER_RTOIE;
    }

    serial_port_out(port, UART_IER, up->ier);
}

INTERNAL void serial8250_set_errors_and_ignores(uart_port_t *port, uart_8250_port_t *up, termios_t *termios)
{

    port->read_status_mask = UART_LSR_OE | UART_LSR_DR;
    if (termios->c_iflag & INPCK)
    {
        port->read_status_mask |= UART_LSR_FE | UART_LSR_PE;
    }
    if (termios->c_iflag & (IGNBRK | BRKINT | PARMRK))
    {
        port->read_status_mask |= UART_LSR_BI;
    }

    /* Characters to ignore */
    port->ignore_status_mask = 0;
    if (termios->c_iflag & IGNPAR)
    {
        port->ignore_status_mask |= UART_LSR_PE | UART_LSR_FE;
    }
    if (termios->c_iflag & IGNBRK)
    {
        port->ignore_status_mask |= UART_LSR_BI;

        if (termios->c_iflag & IGNPAR)
        {
            port->ignore_status_mask |= UART_LSR_OE;
        }
    }

    if ((termios->c_cflag & CREAD) == 0)
    {
        port->ignore_status_mask |= UART_LSR_DR;
    }
}

INTERNAL void serial8250_set_afe(uart_port_t *port, uart_8250_port_t *up, termios_t *termios)
{
    if (!(up->capabilities & UART_CAP_AFE))
    {
        return;
    }

    up->mcr &= ~UART_MCR_AFE;
    if (termios->c_cflag & CRTSCTS)
    {
        up->mcr |= UART_MCR_AFE;
    }
}

INTERNAL void serial8250_set_trigger_for_slow_speed(uart_port_t *port, uart_8250_port_t *up, termios_t *termios, unsigned int baud)
{
    // ENTER_FUNC("%p, %p, %p, %u", port, up, termios, baud);
    if (!(up->capabilities & UART_CAP_FIFO))
    {
        return;
    }
    if (port->fifosize <= 1)
    {
        return;
    }
    if (baud >= 2400)
    {
        return;
    }
    // if (up->dma)
    // {
    //     return;
    // }

    up->fcr &= ~UART_FCR_TRIGGER_MASK;
    up->fcr |= UART_FCR_TRIGGER_1;
}

INTERNAL void serial8250_startup_special(uart_port_t *port)
{
    uart_8250_port_t *up = to_uart_8250_port(port);

    switch (port->type)
    {
        case PORT_16C950 :
            {
                uart_port_lock_irqsave(port);
                up->acr = 0;
                serial_port_out(port, UART_LCR, UART_LCR_CONF_MODE_B);
                serial_port_out(port, UART_EFR, UART_EFR_ECB);
                serial_port_out(port, UART_IER, 0);
                serial_port_out(port, UART_LCR, 0);
                serial_icr_write(up, UART_CSR, 0); /* Reset the UART */
                serial_port_out(port, UART_LCR, UART_LCR_CONF_MODE_B);
                serial_port_out(port, UART_EFR, UART_EFR_ECB);
                serial_port_out(port, UART_LCR, 0);
                uart_port_unlock_irqsave(port);
                break;
            }
        case PORT_DA830 :
            {
                uart_port_lock_irqsave(port);
                {
                    serial_port_out(port, UART_IER, 0);
                    serial_port_out(port, UART_DA830_PWREMU_MGMT, 0);
                }
                // mdelay(10);

                serial_port_out(port, UART_DA830_PWREMU_MGMT, UART_DA830_PWREMU_MGMT_UTRST | UART_DA830_PWREMU_MGMT_URRST | UART_DA830_PWREMU_MGMT_FREE);
                uart_port_unlock_irqsave(port);
            }
            break;
        case PORT_RSA :
            {
                // rsa_enable(up);
            }
            break;
    }
}

INTERNAL void serial8250_set_TRG_levels(uart_port_t *port, uart_8250_port_t *up)
{
    switch (port->type)
    {
        case PORT_16850 :
            {
                uint32_t fctr;

                serial_out(up, UART_LCR, UART_LCR_CONF_MODE_B);

                serial_in(up, UART_FCTR, &fctr);
                fctr &= ~(UART_FCTR_RX | UART_FCTR_TX);
                fctr |= UART_FCTR_TRGD;
                serial_port_out(port, UART_FCTR, fctr | UART_FCTR_RX);
                serial_port_out(port, UART_TRG, UART_TRG_96);
                serial_port_out(port, UART_FCTR, fctr | UART_FCTR_TX);
                serial_port_out(port, UART_TRG, UART_TRG_96);

                serial_port_out(port, UART_LCR, 0);
                break;
            }
        case PORT_ALTR_16550_F32 :
        case PORT_ALTR_16550_F64 :
        case PORT_ALTR_16550_F128 :
            if (port->fifosize <= 1)
            {
                return;
            }

            if (up->tx_loadsz < 2 || up->tx_loadsz > port->fifosize)
            {
                dev_err(port->dev, "TX FIFO Threshold errors, skipping\n");
                return;
            }
            serial_port_out(port, UART_ALTR_AFR, UART_ALTR_EN_TXFIFO_LW);
            serial_port_out(port, UART_ALTR_TX_LOW, port->fifosize - up->tx_loadsz);
            port->handle_irq = serial8250_tx_threshold_handle_irq;
            break;
    }
}

INTERNAL void serial8250_THRE_test(uart_port_t *port, uart_8250_port_t *up)
{
    ENTER_FUNC("%p, %p", port, up);
    uint32_t iir_noint1;
    uint32_t iir_noint2;

    if (!port->irq)
    {
        return;
    }

    if (up->port.flags & UPF_NO_THRE_TEST)
    {
        return;
    }

    irq_mask(port->irq);

    uart_port_lock_irqsave(port);
    {
        // trace_debug(MODULE, "here1");
        serial8250_wait_for_xmitr(up, UART_LSR_THRE);
        serial_port_out_sync(port, UART_IER, UART_IER_THRI);
        // udelay(1); /* allow THRE to set */
        serial_port_in(port, UART_IIR, &iir_noint1);
        iir_noint1 &= UART_IIR_NO_INT;
        serial_port_out(port, UART_IER, 0);
        serial_port_out_sync(port, UART_IER, UART_IER_THRI);
        // udelay(1); /* allow a working UART time to re-assert THRE */
        serial_port_in(port, UART_IIR, &iir_noint2);
        iir_noint2 &= UART_IIR_NO_INT;
        serial_port_out(port, UART_IER, 0);
    }
    uart_port_unlock_irqsave(port);

    irq_unmask(port->irq);

    if ((!iir_noint1 && iir_noint2) || up->port.flags & UPF_BUG_THRE)
    {
        up->bugs |= UART_BUG_THRE;
    }
}

INTERNAL void serial8250_init_mctrl(uart_port_t *port, uart_8250_port_t *up)
{
    if (port->flags & UPF_FOURPORT)
    {
        if (!port->irq)
        {
            port->mctrl |= TIOCM_OUT1;
        }
    }
    else
    {
        if (port->irq)
        {
            port->mctrl |= TIOCM_OUT2;
        }
    }

    serial8250_set_mctrl(port, port->mctrl);
}

INTERNAL void serial8250_iir_txen_test(uart_port_t *port, uart_8250_port_t *up)
{
    uint32_t lsr_temt;
    uint32_t iir_noint;

    serial_port_out(port, UART_IER, UART_IER_THRI);
    serial_port_in(port, UART_LSR, &lsr_temt);
    lsr_temt &= UART_LSR_TEMT;
    serial_port_in(port, UART_IIR, &iir_noint);
    iir_noint &= UART_IIR_NO_INT;
    serial_port_out(port, UART_IER, 0);

    if (lsr_temt && iir_noint)
    {
        if (!(up->bugs & UART_BUG_TXEN))
        {
            up->bugs |= UART_BUG_TXEN;
            dev_info(port->dev, "enabling bad tx status workarounds\n");
        }
        return;
    }
}

INTERNAL void serial8250_initialize(uart_port_t *port)
{
    ENTER_FUNC("%p", port);
    uart_8250_port_t *up = to_uart_8250_port(port);

    uart_port_lock_irqsave(port);

    serial_port_out(port, UART_LCR, UART_LCR_WLEN8);
    serial8250_init_mctrl(port, up);
    serial8250_iir_txen_test(port, up);

    uart_port_unlock_irqsave(port);
}

status_t serial8250_do_startup(uart_port_t *port)
{
    ENTER_FUNC("%p", port);
    uart_8250_port_t *up = to_uart_8250_port(port);
    status_t ret = 0;

    if (!port->fifosize)
    {
        port->fifosize = uart_config[port->type].fifo_size;
    }
    if (!up->tx_loadsz)
    {
        up->tx_loadsz = uart_config[port->type].tx_loadsz;
    }
    if (!up->capabilities)
    {
        up->capabilities = uart_config[port->type].flags;
    }
    up->mcr = 0;

    if (port->iotype != up->cur_iotype)
    {
        serial8250_set_io_from_upio(port);
    }

    serial8250_startup_special(port);

    serial8250_clear_fifos(up);

    serial8250_clear_interrupts(port);

    uint32_t value = 0;
    ret = serial_port_in(port, UART_LSR, &value);
    if (!(port->flags & UPF_BUGGY_UART) && (ret && value == 0xFF))
    {
        dev_info(port->dev, "LSR safety check engaged!\n");
        KERRNO_RETURN(KERRNO_DEVICE_NOT_EXIST, "\n");
    }

    serial8250_set_TRG_levels(port, up);

    /* Check if we need to have shared IRQs */
    if (port->irq && (up->port.flags & UPF_SHARE_IRQ))
    {
        up->port.irqflags |= INT_FLAG_DEV_SHARE;
    }

    ret = up->ops->setup_irq(up);
    KERRNO_CHECK_AND_RETURN(ret);

    serial8250_THRE_test(port, up);

    // up->ops->setup_timer(up);

    serial8250_initialize(port);

    serial8250_clear_interrupts(port);
    up->lsr_saved_flags = 0;
    up->msr_saved_flags = 0;

    up->ier = UART_IER_RLSI | UART_IER_RDI;

    if (port->flags & UPF_FOURPORT)
    {
        uint16_t icp;
        icp = (uint16_t)(port->iobase & 0xFE0) | 0x01F;
        outb(icp, 0x80);
        inb(icp);
    }

    return 0;
}

INTERNAL void serial8250_do_get_divisor(uart_port_t *port, uart_8250_port_t *up, unsigned int baud, uint32_t *out)
{
    // ENTER_FUNC("%p, %p, %u, %p", port, up, baud, out);
    upf_t magic_multiplier = port->flags & UPF_MAGIC_MULTIPLIER;
    uint32_t quot;

    if (magic_multiplier && baud >= port->uartclk / 6)
    {
        quot = 0x8001;
    }
    else if (magic_multiplier && baud >= port->uartclk / 12)
    {
        quot = 0x8002;
    }
    else
    {
        uart_core_get_divisor(port, baud, &quot);
    }

    if (up->bugs & UART_BUG_QUOT && (quot & 0xFF) == 0)
    {
        quot++;
    }

    *out = quot;
}

INTERNAL status_t serial8250_get_divisor(uart_port_t *port, uart_8250_port_t *up, speed_t baud, uint32_t *frac, uint32_t *out)
{
    // ENTER_FUNC("%p, %p, %u, %p, %p", port, up, baud, frac, out);
    if (port->get_divisor)
    {
        return port->get_divisor(port, baud, frac, out);
    }

    serial8250_do_get_divisor(port, up, baud, out);
    return KERRNO_SUCCESS;
}

INTERNAL void serial8250_get_baud_rate(uart_port_t *port, uart_8250_port_t *up, termios_t *termios, const termios_t *old, speed_t *out)
{
    unsigned int tolerance = port->uartclk / 100;
    unsigned int min;
    unsigned int max;

    if (port->flags & UPF_MAGIC_MULTIPLIER)
    {
        min = port->uartclk / 16 / UART_DIV_MAX >> 1;
        max = (port->uartclk + tolerance) / 4;
    }
    else
    {
        min = port->uartclk / 16 / UART_DIV_MAX;
        max = (port->uartclk + tolerance) / 16;
    }

    uart_core_get_baud_rate(port, termios, old, min, max, out);
}

INTERNAL void serial8250_compute_lcr(uart_8250_port_t *up, tcflag_t c_cflag, uint8_t *out)
{
    uint8_t lcr = UART_LCR_WLEN(tty_get_char_size(c_cflag));

    if (c_cflag & CSTOPB)
    {
        lcr |= UART_LCR_STOP;
    }
    if (c_cflag & PARENB)
    {
        lcr |= UART_LCR_PARITY;
    }
    if (!(c_cflag & PARODD))
    {
        lcr |= UART_LCR_EPAR;
    }
    if (c_cflag & CMSPAR)
    {
        lcr |= UART_LCR_SPAR;
    }

    *out = lcr;
}

INTERNAL void serial8250_set_mini(uart_port_t *port, uart_8250_port_t *up, termios_t *termios)
{
    if (!(up->capabilities & UART_CAP_MINI))
    {
        return;
    }

    termios->c_cflag &= ~(CSTOPB | PARENB | PARODD | CMSPAR);

    tcflag_t csize = termios->c_cflag & CSIZE;
    if (csize == CS5 || csize == CS6)
    {
        termios->c_cflag &= ~CSIZE;
        termios->c_cflag |= CS7;
    }
}

status_t serial8250_do_set_termios(uart_port_t *port, termios_t *termios, const termios_t *old)
{
    ENTER_FUNC("%p, %p, %p", port, termios, old);
    uart_8250_port_t *up = to_uart_8250_port(port);
    speed_t baud;
    uint32_t quot;
    uint32_t frac = 0;
    uint8_t lcr;

    serial8250_set_mini(port, up, termios);
    serial8250_compute_lcr(up, termios->c_cflag, &lcr);
    serial8250_get_baud_rate(port, up, termios, old, &baud);
    serial8250_get_divisor(port, up, baud, &frac, &quot);

    {
        uart_port_lock_irqsave(port);

        up->lcr = lcr;
        serial8250_set_trigger_for_slow_speed(port, up, termios, baud);
        serial8250_set_afe(port, up, termios);
        // uart_update_timeout(port, termios->c_cflag, baud);
        serial8250_set_errors_and_ignores(port, up, termios);
        serial8250_set_ier(port, up, termios);
        serial8250_set_efr(port, up, termios);
        serial8250_set_divisor(port, up, baud, quot, frac);
        serial8250_set_fcr(port, up, termios);
        if (uart_console(port) && termios->c_cflag & CRTSCTS)
        {
            port->mctrl |= TIOCM_RTS;
        }
        serial8250_set_mctrl(port, port->mctrl);
        uart_port_unlock_irqsave(port);
    }

    /* Don't rewrite B0 */
    if (tty_termios_baud_rate(termios))
    {
        tty_termios_encode_baud_rate(termios, baud, baud);
    }
    return KERRNO_SUCCESS;
}

INTERNAL void autoconfig_16550a(struct uart_8250_port *up)
{
    uint32_t status1;
    uint32_t status2;
    uint32_t iersave;

    /* Port locked to synchronize UART_IER access against the console. */
    // spinlock_acquire(&up->port.lock);

    up->port.type = PORT_16550A;
    up->capabilities |= UART_CAP_FIFO;

    // if (!IS_ENABLED(CONFIG_SERIAL_8250_16550A_VARIANTS) && !(up->port.flags & UPF_FULL_PROBE))
    // {
    // return;
    // }

    serial_out(up, UART_LCR, UART_LCR_CONF_MODE_A);
    uint32_t ier;
    serial_in(up, UART_EFR, &ier);
    if (ier == 0)
    {
        serial_out(up, UART_EFR, 0xA8);
        serial_in(up, UART_EFR, &ier);
        if (ier != 0)
        {
            up->port.type = PORT_16650;
            up->capabilities |= UART_CAP_EFR | UART_CAP_SLEEP;
        }
        else
        {
            serial_out(up, UART_LCR, 0);
            serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO | UART_FCR7_64BYTE);
            serial_in(up, UART_IIR, &status1);
            status1 &= UART_IIR_FIFO_ENABLED_16750;
            serial_out(up, UART_FCR, 0);
            serial_out(up, UART_LCR, 0);

            if (status1 == UART_IIR_FIFO_ENABLED_16750)
            {
                up->port.type = PORT_16550A_FSL64;
            }
        }
        serial_out(up, UART_EFR, 0);
        return;
    }

    serial_out(up, UART_LCR, UART_LCR_CONF_MODE_B);

    serial_in(up, UART_EFR, &ier);
    if (ier == 0)
    {
        FUNC_NOT_IMPLEMENTED();
        // autoconfig_has_efr(up);
        return;
    }

    serial_out(up, UART_LCR, 0);
    status1 = serial8250_in_MCR(up);
    serial_out(up, UART_LCR, 0xE0);
    serial_in(up, 0x02, &status2);

    if (!((status2 ^ status1) & UART_MCR_LOOP))
    {
        serial_out(up, UART_LCR, 0);
        serial8250_out_MCR(up, status1 ^ UART_MCR_LOOP);
        serial_out(up, UART_LCR, 0xE0);
        serial_in(up, 0x02, &status2);
        serial_out(up, UART_LCR, 0);
        serial8250_out_MCR(up, status1);

        if ((status2 ^ status1) & UART_MCR_LOOP)
        {
            uint32_t quot;

            serial_out(up, UART_LCR, 0xE0);

            serial_dl_read(up, &quot);
            quot <<= 3;

            if (ns16550a_goto_highspeed(up))
            {
                serial_dl_write(up, quot);
            }

            serial_out(up, UART_LCR, 0);

            up->port.uartclk = 921600 * 16;
            up->port.type = PORT_NS16550A;
            up->capabilities |= UART_NATSEMI;
            return;
        }
    }

    serial_out(up, UART_LCR, 0);
    serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO | UART_FCR7_64BYTE);
    serial_in(up, UART_IIR, &status1);
    status1 &= UART_IIR_FIFO_ENABLED_16750;
    serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO);

    serial_out(up, UART_LCR, UART_LCR_CONF_MODE_A);
    serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO | UART_FCR7_64BYTE);
    serial_in(up, UART_IIR, &status2);
    status2 &= UART_IIR_FIFO_ENABLED_16750;
    serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO);

    serial_out(up, UART_LCR, 0);

    if (status1 == UART_IIR_FIFO_ENABLED_16550A &&
        status2 == UART_IIR_FIFO_ENABLED_16750)
    {
        up->port.type = PORT_16750;
        up->capabilities |= UART_CAP_AFE | UART_CAP_SLEEP;
        return;
    }
    serial_in(up, UART_IER, &iersave);
    serial_out(up, UART_IER, iersave & ~UART_IER_UUE);
    serial_in(up, UART_EFR, &ier);
    if (!(ier & UART_IER_UUE))
    {
        serial_out(up, UART_IER, iersave | UART_IER_UUE);
        serial_in(up, UART_EFR, &ier);
        if (ier & UART_IER_UUE)
        {
            up->port.type = PORT_XSCALE;
            up->capabilities |= UART_CAP_UUE | UART_CAP_RTOIE;
            return;
        }
    }
    serial_out(up, UART_IER, iersave);

    if (up->port.type == PORT_16550A && size_fifo(up) == 64)
    {
        up->port.type = PORT_U6_16550A;
        up->capabilities |= UART_CAP_AFE;
    }
}

INTERNAL void serial8250_autoconfig(uart_8250_port_t *up)
{
    ENTER_FUNC("%p", up);
    uart_port_t *port = &up->port;
    if (!port->iobase && !port->mapbase && !port->membase)
    {
        LOG_RETURN_NO();
    }

    spinlock_acquire(&port->lock);
    irq_arch_disable();

    up->capabilities = 0;
    up->bugs = 0;

    uint32_t dlab = 0;
    serial_in(up, UART_LCR, &dlab);
    dlab &= UART_LCR_DLAB;
    serial_out(up, UART_LCR, dlab);

    if (!FLAG_GET(port->flags, UPF_BUGGY_UART))
    {
        uint32_t scratch = 0;
        serial_in(up, UART_IER, &scratch);
        serial_out(up, UART_IER, 0);
#if defined(__i386__) && defined(CONFIG_HAS_IOPORT)
        outb(0xFF, 0x080);
#endif
        uint32_t scratch2 = 0;
        serial_in(up, UART_IER, &scratch2);
        scratch2 &= UART_IER_ALL_INTR;

        serial_out(up, UART_IER, UART_IER_ALL_INTR);
#if defined(__i386__) && defined(CONFIG_HAS_IOPORT)
        outb(0, 0x080);
#endif
        uint32_t scratch3 = 0;
        serial_in(up, UART_IER, &scratch3);
        scratch3 &= UART_IER_ALL_INTR;

        serial_out(up, UART_IER, scratch);

        if (scratch2 != 0 || scratch3 != UART_IER_ALL_INTR)
        {
            irq_arch_enable();
            spinlock_release(&port->lock);
            LOG_RETURN_NO();
        }
    }

    uint32_t save_mcr = serial8250_in_MCR(up);
    uint32_t save_lcr;
    serial_in(up, UART_LCR, &save_lcr);

    if (!(port->flags & UPF_SKIP_TEST))
    {
        serial8250_out_MCR(up, UART_MCR_LOOP | UART_MCR_OUT2 | UART_MCR_RTS);
        uint32_t status1;
        serial_in(up, UART_MSR, &status1);
        status1 &= UART_MSR_STATUS_BITS;
        serial8250_out_MCR(up, save_mcr);
        if (status1 != (UART_MSR_DCD | UART_MSR_CTS))
        {
            irq_arch_enable();
            spinlock_release(&port->lock);
            LOG_RETURN_NO();
        }
    }

    serial_out(up, UART_LCR, UART_LCR_CONF_MODE_B);
    serial_out(up, UART_EFR, 0);
    serial_out(up, UART_LCR, 0);

    serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO);

    uint32_t type;
    serial_in(up, UART_IIR, &type);
    switch (type & UART_IIR_FIFO_ENABLED)
    {
        case UART_IIR_FIFO_ENABLED_8250 :
            // autoconfig_8250(up);
            FUNC_NOT_IMPLEMENTED();
            break;
        case UART_IIR_FIFO_ENABLED_16550 :
            port->type = PORT_16550;
            break;
        case UART_IIR_FIFO_ENABLED_16550A :
            autoconfig_16550a(up);
            break;
        default :
            trace_err(MODULE, "PORT_UNKNOWN");
            port->type = PORT_UNKNOWN;
            break;
    }

    // rsa_autoconfig(up);

    serial_out(up, UART_LCR, save_lcr);

    uint32_t _unused;

    port->fifosize = uart_config[up->port.type].fifo_size;
    uint32_t old_capabilities = up->capabilities;
    up->capabilities = uart_config[port->type].flags;
    up->tx_loadsz = uart_config[port->type].tx_loadsz;

    if (port->type != PORT_UNKNOWN)
    {
        // rsa_reset(up);
        serial8250_out_MCR(up, save_mcr);
        serial8250_clear_fifos(up);
        serial_in(up, UART_RX, &_unused);
        serial8250_clear_IER(up);
    }

    irq_arch_enable();
    spinlock_release(&port->lock);

    if (up->capabilities != old_capabilities)
    {
        dev_warn(port->dev, "detected caps %08x should be %08x\n",
                 old_capabilities, up->capabilities);
    }
    trace_info(MODULE, "port->type = %u\n", port->type);
}

INTERNAL ALWAYS_INLINE void serial8250_do_stop_tx(uart_8250_port_t *up)
{
    if (serial8250_clear_THRI(up))
    {
        serial8250_rpm_put_tx(up);
    }
}

INTERNAL ALWAYS_INLINE void serial8250_do_start_tx(uart_port_t *port)
{
    uart_8250_port_t *up = to_uart_8250_port(port);

    if (serial8250_set_THRI(up))
    {
        if (up->bugs & UART_BUG_TXEN)
        {
            uint16_t lsr = serial_lsr_in(up);

            if (lsr & UART_LSR_THRE)
            {
                serial8250_tx_chars(up);
            }
        }
    }

    if (port->type == PORT_16C950 && up->acr & UART_ACR_TXDIS)
    {
        up->acr &= ~UART_ACR_TXDIS;
        serial_icr_write(up, UART_ACR, up->acr);
    }

    // uint32_t mcr;
    // serial_in(up, UART_MCR, &mcr);
    // trace_warn(MODULE, "mcr = 0x%x", mcr);
    // uint32_t iir;
    // serial_in(up, UART_IIR, &iir);
    // trace_warn(MODULE, "iir = 0x%x", iir);
}

INTERNAL uint32_t serial8250_port_size(uart_8250_port_t *pt)
{
    if (pt->port.mapsize)
    {
        return pt->port.mapsize;
    }
    // if (is_omap1_8250(pt))
    // {
    // return 0x16 << pt->port.regshift;
    // }

    return 8 << pt->port.regshift;
}

INTERNAL status_t serial8250_request_std_resource(uart_8250_port_t *up)
{
    uint32_t size = serial8250_port_size(up);
    uart_port_t *port = &up->port;

    if (uart_iotype_mmio(port->iotype))
    {
        if (!port->mapbase)
        {
            KERRNO_RETURN(KERRNO_BAD_VALUE, "\n");
        }

        resource_t *mem_res = resource_create();
        if (resource_request(&mem_space.root, mem_res, port->mapbase, port->mapbase + size, "serial", RES_TYPE_PLATFORM_FIXED, RES_FLAG_NONE))
        {
            KERRNO_RETURN(KERRNO_BUSY, "\n");
        }

        if (port->flags & UPF_IOREMAP)
        {
            status_t ret = ioremap(port->mapbase, size, &port->membase);
            if (ret)
            {
                resource_release(mem_res);
                KERRNO_RETURN(KERRNO_ALLOC_FAILED, "\n");
            }
        }
    }
    else if (uart_iotype_io(port->iotype))
    {
        if (resource_request(&io_space.root, NULL, port->iobase, port->iobase + size, "serial", RES_TYPE_PLATFORM_FIXED, 0))
        {
            KERRNO_RETURN(KERRNO_BUSY, "\n");
        }
    }

    return KERRNO_SUCCESS;
}

status_t serial8250_do_get_mctrl(uart_port_t *port, uint32_t *out)
{
    uart_8250_port_t *up = to_uart_8250_port(port);
    uint32_t status;
    uint32_t val;

    serial8250_modem_status(up, &status);
    val = serial8250_MSR_to_TIOCM(status);
    // if (up->gpios)
    // return mctrl_gpio_get(up->gpios, &val);

    *out = val;
    return KERRNO_SUCCESS;
}

INTERNAL status_t serial8250_get_mctrl(uart_port_t *port, uint32_t *out)
{
    if (port->get_mctrl)
    {
        return port->get_mctrl(port, out);
    }
    return serial8250_do_get_mctrl(port, out);
}

status_t serial8250_stop_tx(uart_port_t *port)
{
    uart_8250_port_t *up = to_uart_8250_port(port);

    serial8250_do_stop_tx(up);

    if (port->type == PORT_16C950)
    {
        up->acr |= UART_ACR_TXDIS;
        serial_icr_write(up, UART_ACR, up->acr);
    }

    return KERRNO_SUCCESS;
}

status_t serial8250_start_tx(uart_port_t *port)
{
    spinlock_acquire(&port->lock);

    if (!port->x_char && ringbuf_is_empty(port->buffer))
    {
        spinlock_release(&port->lock);
        KERRNO_RETURN(KERRNO_DIRECTORY_NOT_EMPTY, "\n");
    }

    serial8250_do_start_tx(port);

    spinlock_release(&port->lock);

    return KERRNO_SUCCESS;
}

status_t serial8250_startup(uart_port_t *port)
{
    if (port->startup)
    {
        return port->startup(port);
    }
    return serial8250_do_startup(port);
}

status_t serial8250_set_termios(uart_port_t *port, termios_t *termios, const termios_t *old)
{
    if (port->set_termios)
    {
        return port->set_termios(port, termios, old);
    }
    else
    {
        return serial8250_do_set_termios(port, termios, old);
    }
}

status_t serial8250_type(uart_port_t *port, const char **str_out)
{
    uint32_t type = port->type;

    if (type >= ARRAY_SIZE(uart_config))
    {
        type = 0;
    }
    *str_out = uart_config[type].name;
    return KERRNO_SUCCESS;
}

status_t serial8250_config_port(uart_port_t *port, int flags)
{
    uart_8250_port_t *up = to_uart_8250_port(port);

    status_t ret = serial8250_request_std_resource(up);
    KERRNO_CHECK_AND_RETURN(ret);

    if (port->iotype != up->cur_iotype)
    {
        serial8250_set_io_from_upio(port);
    }

    if (flags & UART_CONFIG_TYPE)
    {
        serial8250_autoconfig(up);
    }

    up->fcr = uart_config[up->port.type].fcr;
    return KERRNO_SUCCESS;
}

const uart_ops_t serial8250_pops = {
    // .tx_empty	= serial8250_tx_empty,
    // .set_mctrl	= serial8250_set_mctrl,
    .get_mctrl = serial8250_get_mctrl,
    .stop_tx = serial8250_stop_tx,
    .start_tx = serial8250_start_tx,
    // .throttle	= serial8250_throttle,
    // .unthrottle	= serial8250_unthrottle,
    // .stop_rx	= serial8250_stop_rx,
    // .enable_ms	= serial8250_enable_ms,
    // .break_ctl	= serial8250_break_ctl,
    .startup = serial8250_startup,
    // .shutdown	= serial8250_shutdown,
    // .flush_buffer	= serial8250_flush_buffer,
    .set_termios = serial8250_set_termios,
    // .set_ldisc	= serial8250_set_ldisc,
    // .pm		= serial8250_pm,
    .type = serial8250_type,
    // .release_port	= serial8250_release_port,
    // .request_port	= serial8250_request_port,
    .config_port = serial8250_config_port,
// .verify_port	= serial8250_verify_port,
#ifdef CONFIG_CONSOLE_POLL
// .poll_get_char = serial8250_get_poll_char,
// .poll_put_char = serial8250_put_poll_char,
#endif
};

status_t serial8250_tx_chars(uart_8250_port_t *up)
{
    ENTER_FUNC("%p", up);
    uart_port_t *port = &up->port;
    int count;

    if (port->x_char)
    {
        return serial_xchar_out(port, UART_TX);
    }
    if (uart_tx_stopped(port))
    {
        serial8250_stop_tx(port);
        return KERRNO_SUCCESS;
    }
    if (ringbuf_is_empty(port->buffer))
    {
        serial8250_do_stop_tx(up);
        return KERRNO_SUCCESS;
    }

    uint32_t _unused;
    count = up->tx_loadsz;
    do
    {
        uint8_t c;
        size_t bytes_read;

        status_t ret = serial_get_buffer(port, &c, &bytes_read);
        if (ret || bytes_read != 1)
        {
            break;
        }

        ret = serial_out(up, UART_TX, c);
        if (up->bugs & UART_BUG_TXRACE)
        {
            ret = serial_in(up, UART_SCR, &_unused);
        }

        uint32_t lsr;
        if (FLAG_IS_SET(up->capabilities, UART_CAP_HFIFO))
        {
            ret = serial_in(up, UART_LSR, &lsr);
            if (!uart_lsr_tx_empty(lsr))
            {
                break;
            }
        }

        if (FLAG_IS_SET(up->capabilities, UART_CAP_MINI))
        {
            ret = serial_in(up, UART_LSR, &lsr);
            if (!(lsr & UART_LSR_THRE))
            {
                break;
            }
        }
    } while (--count > 0);

    // if (kfifo_len(&tport->xmit_fifo) < WAKEUP_CHARS)
    // {
    //     uart_write_wakeup(port);
    // }

    if (ringbuf_is_empty(port->buffer) && !FLAG_IS_SET(up->capabilities, UART_CAP_RPM))
    {
        serial8250_do_stop_tx(up);
    }
    return KERRNO_SUCCESS;
}

status_t serial8250_modem_status(uart_8250_port_t *up, uint32_t *out_status)
{
    uart_port_t *port = &up->port;
    uint32_t status;
    serial_in(up, UART_MSR, &status);

    status |= up->msr_saved_flags;
    up->msr_saved_flags = 0;
    if (status & UART_MSR_ANY_DELTA && up->ier & UART_IER_MSI && port->state != NULL)
    {
        if (status & UART_MSR_TERI)
        {
            port->icount.rng++;
        }
        if (status & UART_MSR_DDSR)
        {
            port->icount.dsr++;
        }
        if (status & UART_MSR_DDCD)
        {
            FUNC_NOT_IMPLEMENTED();
            // uart_handle_dcd_change(port, status & UART_MSR_DCD);
        }
        if (status & UART_MSR_DCTS)
        {
            FUNC_NOT_IMPLEMENTED();
            // uart_handle_cts_change(port, status & UART_MSR_CTS);
        }

        // wake_up_interruptible(&port->state->port.delta_msr_wait);
    }

    *out_status = status;
    return KERRNO_SUCCESS;
}

void serial8250_port_init_port(uart_8250_port_t *up)
{
    uart_port_t *port = &up->port;

    // spin_lock_init(&port->lock);
    port->ctrl_id = 1;
    // port->pm = NULL;
    port->ops = &serial8250_pops;
    // port->has_sysrq = IS_ENABLED(CONFIG_SERIAL_8250_CONSOLE);

    up->cur_iotype = SERIAL_IO_TYPE_UNKNOWN;
}

void serial8250_port_set_defaults(uart_8250_port_t *up)
{
    uart_port_t *port = &up->port;

    if (up->port.flags & UPF_FIXED_TYPE)
    {
        uint32_t type = up->port.type;

        if (!up->port.fifosize)
        {
            up->port.fifosize = uart_config[type].fifo_size;
        }
        if (!up->tx_loadsz)
        {
            up->tx_loadsz = uart_config[type].tx_loadsz;
        }
        if (!up->capabilities)
        {
            up->capabilities = uart_config[type].flags;
        }
    }

    serial8250_set_io_from_upio(port);

    /* default dma handlers */
    // if (up->dma)
    // {
    //     if (!up->dma->tx_dma)
    //     {
    //         up->dma->tx_dma = serial8250_tx_dma;
    //     }
    //     if (!up->dma->rx_dma)
    //     {
    //         up->dma->rx_dma = serial8250_rx_dma;
    //     }
    // }
}

INTERNAL void serial8250_fifo_wait_for_lsr_thre(uart_8250_port_t *up, size_t count)
{
    for (int i = 0; i < count; i++)
    {
        bool tx_ready;

        tx_ready = wait_for_lsr(up, UART_LSR_THRE);

        if (tx_ready)
        {
            break;
        }
    }
}

#ifdef CONFIG_SERIAL_8250_CONSOLE

INTERNAL void serial8250_console_putchar(uart_8250_port_t *up, uart_port_t *port, unsigned char ch)
{
    serial_port_out(port, UART_TX, ch);

    up->console_line_ended = (ch == '\n');
}

status_t serial8250_console_wait_putchar(uart_port_t *port, unsigned char ch)
{
    uart_8250_port_t *up = to_uart_8250_port(port);

    serial8250_wait_for_xmitr(up, UART_LSR_THRE);
    serial8250_console_putchar(up, port, ch);

    return KERRNO_SUCCESS;
}

INTERNAL void serial8250_console_fifo_write(uart_8250_port_t *up, uart_port_t *port, console_message_t *console_msg, const char *s, size_t count)
{
    const char *end = s + count;
    uint32_t fifosize = up->tx_loadsz;
    uint32_t tx_count = 0;
    bool cr_sent = false;

    while (s != end)
    {
        serial8250_fifo_wait_for_lsr_thre(up, fifosize);

        int i;
        for (i = 0; i < fifosize && s != end; ++i)
        {
            if (*s == '\n' && !cr_sent)
            {
                serial8250_console_putchar(up, port, '\r');
                cr_sent = true;
            }
            else
            {
                serial8250_console_putchar(up, port, *s++);
                cr_sent = false;
            }
        }
        tx_count = i;
    }

    serial8250_fifo_wait_for_lsr_thre(up, tx_count);
}

INTERNAL void serial8250_console_byte_write(uart_8250_port_t *up, uart_port_t *port, console_message_t *console_msg, const char *s, size_t count)
{
    const char *end = s + count;

    while (s != end)
    {

        uart_core_console_write(port, s++, 1, serial8250_console_wait_putchar);
    }
}

INTERNAL bool serial8250_fifo_capable(uart_8250_port_t *up, uart_port_t *port)
{
    return (up->capabilities & UART_CAP_FIFO) &&
        up->tx_loadsz > 1 &&
        (up->fcr & UART_FCR_ENABLE_FIFO) &&
        port->state;
}

INTERNAL void __serial8250_console_write(uart_8250_port_t *up, uart_port_t *port, console_message_t *console_msg, const char *s, size_t count)
{
    bool use_fifo = serial8250_fifo_capable(up, port);

    if (use_fifo)
    {
        serial8250_console_fifo_write(up, port, console_msg, s, count);
    }
    else
    {
        serial8250_console_byte_write(up, port, console_msg, s, count);
    }
}

status_t serial8250_console_write(uart_8250_port_t *up, console_message_t *console_msg, const char *s, size_t count)
{
    uart_port_t *port = &up->port;

    bool port_was_locked = true;
    for (size_t i = 0; i < 100000; i++)
    {
        if (!uart_port_is_locked(port))
        {
            port_was_locked = false;
            __uart_port_lock_irqsave(port);
        }
    }

    irq_arch_disable();

    uint32_t ier;
    serial_port_in(port, UART_IER, &ier);

    __serial8250_clear_IER(up);

    __serial8250_console_write(up, port, console_msg, s, count);

    serial_port_out(port, UART_IER, ier);

    if (!port_was_locked)
    {
        __uart_port_unlock_irqrestore(port);
    }

    return KERRNO_SUCCESS;
}

INTERNAL uint32_t probe_baud(struct uart_port *port)
{

    uint32_t lcr;
    serial_port_in(port, UART_LCR, &lcr);

    serial_port_out(port, UART_LCR, lcr | UART_LCR_DLAB);

    uint32_t dll;
    serial_port_in(port, UART_DLL, &dll);

    uint32_t dlm;
    serial_port_in(port, UART_DLM, &dlm);

    serial_port_out(port, UART_LCR, lcr);

    uint32_t quot = (dlm << 8) | dll;
    return (port->uartclk / 16) / quot;
}

status_t serial8250_port_console_setup(uart_port_t *port, char *options, bool probe)
{
    ENTER_FUNC("%p, %p, %s", port, options, probe BOOL_TO_STRING);
    uart_8250_port_t *up = to_uart_8250_port(port);
    uint32_t baud = 9600;
    int bits = 8;
    int parity = 'n';
    int flow = 'n';
    status_t ret;

    if (!port->iobase && !port->membase)
    {
        KERRNO_RETURN(KERRNO_DEV_NOT_FOUND, "\n");
    }

    // up->console_line_ended = true;
    // up->console_msr_work_allow = true;
    // init_irq_work(&up->console_msr_work, console_msr_handler);

    if (options)
    {
        uart_core_parse_options(options, &baud, &parity, &bits, &flow);
    }
    else if (probe)
    {
        baud = probe_baud(port);
    }

    ret = uart_core_set_options(port, port->cons, baud, parity, bits, flow);
    if (ret)
    {
        return ret;
    }

    /* Track user-specified console flow control. */
    uart_port_set_cons_flow_enabled(port, flow == 'r');

    if (port->dev)
    {
        // pm_runtime_get_sync(port->dev);
    }

    return 0;
}
#endif
