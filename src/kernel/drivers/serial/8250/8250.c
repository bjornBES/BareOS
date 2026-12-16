/*
 * File: 8250.c
 * File Created: 14 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 14 Dec 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/serial/8250/8250t.h"
#include "drivers/serial/8250/8250_port.h"
#include "drivers/serial/serial_reg.h"
#include "drivers/serial/serial_uart_drv.h"

#include "assert/assert.h"

#include <types.h>

status_t serial_in(uart_8250_port_t *up, off_t offset, uint32_t *out)
{
    return up->port.serial_in(&up->port, offset, out);
}

status_t serial_out(uart_8250_port_t *up, off_t offset, uint32_t value)
{
    return up->port.serial_out(&up->port, offset, value);
}

int ns16550a_goto_highspeed(uart_8250_port_t *up)
{
    uint32_t status;

    serial_in(up, 0x04, &status);
#define PRESL(x) ((x) & 0x30)
    if (PRESL(status) == 0x10)
    {
        return false;
    }
    else
    {
        status &= ~0xB0;
        status |= 0x10;
        serial_out(up, 0x04, status);
    }
    return true;
}

uint16_t serial_lsr_in(uart_8250_port_t *up)
{
    uint16_t lsr = up->lsr_saved_flags;

    uint32_t new_lsr;
    serial_in(up, UART_LSR, &new_lsr);
    lsr |= new_lsr;
    up->lsr_saved_flags = lsr & up->lsr_save_mask;
    return lsr;
}

bool serial8250_set_THRI(uart_8250_port_t *up)
{
    /* Port locked to synchronize UART_IER access against the console. */
    ASSERT_RETURN(spinlock_arch_is_locked(&up->port.lock), false);

    if (up->ier & UART_IER_THRI)
    {
        return false;
    }
    up->ier |= UART_IER_THRI;
    serial_out(up, UART_IER, up->ier);
    return true;
}

bool serial8250_clear_THRI(uart_8250_port_t *up)
{
    /* Port locked to synchronize UART_IER access against the console. */
    ASSERT_RETURN(spinlock_arch_is_locked(&up->port.lock), false);

    if (!(up->ier & UART_IER_THRI))
    {
        return false;
    }
    up->ier &= ~UART_IER_THRI;
    serial_out(up, UART_IER, up->ier);
    return true;
}

/*
 * For the 16C950
 */
void serial_icr_write(uart_8250_port_t *up, off_t offset, uint32_t value)
{
    serial_out(up, UART_SCR, offset);
    serial_out(up, UART_ICR, value);
}

uint8_t serial8250_TIOCM_to_MCR(uint32_t tiocm)
{
    uint8_t mcr = 0;

    if (tiocm & TIOCM_RTS)
    {
        mcr |= UART_MCR_RTS;
    }
    if (tiocm & TIOCM_DTR)
    {
        mcr |= UART_MCR_DTR;
    }
    if (tiocm & TIOCM_OUT1)
    {
        mcr |= UART_MCR_OUT1;
    }
    if (tiocm & TIOCM_OUT2)
    {
        mcr |= UART_MCR_OUT2;
    }
    if (tiocm & TIOCM_LOOP)
    {
        mcr |= UART_MCR_LOOP;
    }

    return mcr;
}

uint32_t serial8250_MSR_to_TIOCM(uint32_t msr)
{
    uint32_t tiocm = 0;

    if (msr & UART_MSR_DCD)
    {
        tiocm |= TIOCM_CAR;
    }
    if (msr & UART_MSR_RI)
    {
        tiocm |= TIOCM_RNG;
    }
    if (msr & UART_MSR_DSR)
    {
        tiocm |= TIOCM_DSR;
    }
    if (msr & UART_MSR_CTS)
    {
        tiocm |= TIOCM_CTS;
    }

    return tiocm;
}
