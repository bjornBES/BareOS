/*
 * File: msi.c
 * File Created: 03 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 03 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/pci/msi/msi.h"
#include "drivers/pci/pci.h"

#include "cpu/cpu.h"
#include "irq/irq.h"

#include "kerrno.h"

#define MODULE "pci-msi"

status_t msi_pci_read8(pci_device_t *pci_dev, uint16_t offset, uint8_t *out)
{
    return pci_config_read8(pci_dev, pci_dev->msi_cap + offset, out);
}

status_t msi_pci_read16(pci_device_t *pci_dev, uint16_t offset, uint16_t *out)
{
    return pci_config_read16(pci_dev, pci_dev->msi_cap + offset, out);
}

status_t msi_pci_read32(pci_device_t *pci_dev, uint16_t offset, uint32_t *out)
{
    return pci_config_read32(pci_dev, pci_dev->msi_cap + offset, out);
}

status_t msi_pci_write8(pci_device_t *pci_dev, uint16_t offset, uint8_t val)
{
    return pci_config_write8(pci_dev, pci_dev->msi_cap + offset, val);
}

status_t msi_pci_write16(pci_device_t *pci_dev, uint16_t offset, uint16_t val)
{
    return pci_config_write16(pci_dev, pci_dev->msi_cap + offset, val);
}

status_t msi_pci_write32(pci_device_t *pci_dev, uint16_t offset, uint32_t val)
{
    return pci_config_write32(pci_dev, pci_dev->msi_cap + offset, val);
}

status_t msi_handler(intr_frame_t *frame, kernel_irq_t irq, void *ctx)
{
    ENTER_FUNC("%p, %p", frame, ctx);
    pci_device_t *pci_dev = ctx;
    status_t ret = pci_dev->ops.handler(pci_dev);
    irq_eoi(irq);
    if (ret)
    {
        return KERRNO_IRQ_UNHANDLED;
    }
    return KERRNO_IRQ_HANDLED;
}

status_t pci_msi_register_irq(pci_device_t *pci_dev, interrupt_vector_t *out_line, kernel_irq_t *out_pin)
{
    *out_pin = pci_dev->kernel_irq;
    /*
    pci_dev->irq_range.first = min_vecs;
    pci_dev->irq_range.last = max_vecs;
    pci_dev->irq_count = count;
    */
   irq_request_msi(pci_dev->irq_range, pci_dev->irq_count, msi_handler, INT_FLAG_HIGH | INT_FLAG_EDGE, (const char *)pci_dev->dev.name, pci_dev);
    // irq_request(IRQ_SOURCE_MSI, msi_handler, INT_FLAG_HIGH | INT_FLAG_EDGE, (const char *)pci_dev->dev.name, pci_dev);
    return KERRNO_SUCCESS;
}

status_t pci_msi_set_enable(pci_device_t *pci_dev, uint8_t enable)
{
    uint32_t control;

    status_t ret = msi_pci_read32(pci_dev, 0, &control);
    if (ret != KERRNO_SUCCESS)
    {
        return ret;
    }
    control &= ~PCI_MSI_FLAGS_ENABLE;
    if (enable)
    {
        control |= PCI_MSI_FLAGS_ENABLE;
    }
    ret = msi_pci_write32(pci_dev, 0, control);
    if (ret != KERRNO_SUCCESS)
    {
        return ret;
    }

    pci_dev->msi_enabled = enable;

    return KERRNO_SUCCESS;
}

status_t msi_enable(pci_device_t *pci_dev)
{
    return pci_msi_set_enable(pci_dev, 1);
}

status_t msi_disable(pci_device_t *pci_dev)
{
    return pci_msi_set_enable(pci_dev, 0);
}

int pci_msi_vec_count(pci_device_t *pci_dev)
{
    int ret;
    uint16_t msgctl;

    if (!pci_dev->msi_cap)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "\n");
    }

    msi_pci_read16(pci_dev, PCI_MSI_FLAGS, &msgctl);
    // trace_debug(MODULE, "msgctl = 0x%x\n", msgctl);
    ret = 1 << FLAG_GET(msgctl, PCI_MSI_FLAGS_QMASK);

    return ret;
}

status_t pci_enable_msi_range(pci_device_t *pci_dev, size_t min_vecs, size_t max_vecs)
{
    ENTER_FUNC("%p, %u, %u", pci_dev, min_vecs, max_vecs);
    if (pci_dev->msix_enabled)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "Can't enable MSI, while MIS-X is already enabled\n");
    }

    int count = pci_msi_vec_count(pci_dev);
    // trace_debug(MODULE, "count = %u\n", count);

    // irq_range_t range = {.first = min_vecs, .last = max_vecs};
    // irq_pick_free_range_size(range, count, IRQ_SOURCE_MSI, ANY_CPU, &pci_dev->kernel_irq);

    pci_dev->irq_range.first = min_vecs;
    pci_dev->irq_range.last = max_vecs;
    pci_dev->irq_count = count;

    // pci_msi_set_enable(pci_dev, 1);
    return KERRNO_SUCCESS;
}
