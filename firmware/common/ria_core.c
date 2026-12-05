/* GizmoOS RIA core implementation. See ria_core.h. */
#include "ria_core.h"

#include <string.h>

static uint16_t rw_addr(const ria_core_t *core, uint8_t base)
{
    return (uint16_t)core->regs[base] | ((uint16_t)core->regs[base + 1] << 8);
}

static int8_t rw_step(const ria_core_t *core, uint8_t base)
{
    return (int8_t)core->regs[base];
}

static void rw_advance(ria_core_t *core, uint8_t addr_base, uint8_t step_base)
{
    uint16_t addr = (uint16_t)(rw_addr(core, addr_base) + rw_step(core, step_base));
    core->regs[addr_base] = addr & 0xFF;
    core->regs[addr_base + 1] = addr >> 8;
}

void ria_core_init(ria_core_t *core, uint8_t *xram)
{
    memset(core, 0, sizeof *core);
    core->xram = xram;
    core->xstack_ptr = RIA_XSTACK_SIZE;
    core->reset_held = true;
    core->bus_high_z = true;
    core->phi2_khz = 8000;
}

void ria_core_bus_ready(ria_core_t *core)
{
    core->bus_high_z = false;
}

bool ria_core_tx_empty(const ria_core_t *core)
{
    return core->tx_count == 0;
}

bool ria_core_tx_push(ria_core_t *core, uint8_t byte)
{
    if (core->tx_count == RIA_TX_FIFO)
        return false;
    core->tx_fifo[(core->tx_head + core->tx_count) % RIA_TX_FIFO] = byte;
    core->tx_count++;
    return true;
}

bool ria_core_rx_push(ria_core_t *core, uint8_t byte)
{
    if (core->rx_count == RIA_RX_FIFO)
        return false;
    core->rx_fifo[(core->rx_head + core->rx_count) % RIA_RX_FIFO] = byte;
    core->rx_count++;
    return true;
}

void ria_core_publish(ria_core_t *core, uint8_t reg)
{
    reg &= 0x1F;
    /* During the bootstrap loop the window holds loop code, not register
     * state, so nothing is republished and the loop bytes stay intact. */
    if (core->action_active)
        return;
    switch (reg)
    {
    case 0x00: /* READY */
    {
        uint8_t flags = 0;
        if (core->tx_count < RIA_TX_FIFO)
            flags |= RIA_TX_READY;
        if (core->rx_count)
            flags |= RIA_RX_READY;
        core->regs[0x00] = flags;
        return;
    }
    case 0x02: /* RX */
        core->regs[0x02] = core->rx_count ? core->rx_fifo[core->rx_head] : 0;
        return;
    case RIA_SVC_CTL: /* storage control: busy flag and last result */
        core->regs[RIA_SVC_CTL] = core->svc_pending
            ? RIA_SVC_BUSY : (core->svc_status & RIA_SVC_RESULT);
        return;
    case 0x04: /* RW0 */
        core->regs[0x04] = core->xram[rw_addr(core, 0x06)];
        return;
    case 0x08: /* RW1 */
        core->regs[0x08] = core->xram[rw_addr(core, 0x0A)];
        return;
    case 0x0C: /* XSTACK */
        core->regs[0x0C] = core->xstack_ptr < RIA_XSTACK_SIZE
            ? core->xstack[core->xstack_ptr] : 0;
        return;
    case 0x10: /* IRQ */
        core->regs[0x10] = core->irq_pending;
        return;
    default:
        return;
    }
}

uint8_t ria_core_reg_serve(ria_core_t *core, uint8_t reg)
{
    reg &= 0x1F;
    ria_core_publish(core, reg);
    return core->regs[reg];
}

void ria_core_reg_effect(ria_core_t *core, uint8_t reg)
{
    reg &= 0x1F;
    if (core->action_active)
        return;
    switch (reg)
    {
    case 0x02: /* RX: pop after serving */
        if (core->rx_count)
        {
            core->rx_head = (core->rx_head + 1) % RIA_RX_FIFO;
            core->rx_count--;
        }
        return;
    case 0x04: /* RW0: advance */
        rw_advance(core, 0x06, 0x05);
        return;
    case 0x08: /* RW1: advance */
        rw_advance(core, 0x0A, 0x09);
        return;
    case 0x0C: /* XSTACK: pop */
        if (core->xstack_ptr < RIA_XSTACK_SIZE)
            core->xstack_ptr++;
        return;
    case 0x10: /* IRQ: read acknowledges */
        core->irq_pending = 0;
        return;
    default:
        return;
    }
}

uint8_t ria_core_reg_read(ria_core_t *core, uint8_t reg)
{
    uint8_t value = ria_core_reg_serve(core, reg);
    ria_core_reg_effect(core, reg);
    return value;
}

void ria_core_reg_write(ria_core_t *core, uint8_t reg, uint8_t value)
{
    reg &= 0x1F;
    switch (reg)
    {
    case 0x01: /* TX: drop when the FIFO is full */
        ria_core_tx_push(core, value);
        return;
    case 0x02: /* RX */
        ria_core_rx_push(core, value);
        return;
    case RIA_SVC_CTL: /* storage command: queue once, never inside the bus */
        if (!core->svc_pending)
        {
            core->svc_command = value & 0x7F;
            core->svc_pending = true;
            core->svc_status = RIA_SVC_BUSY;
        }
        return;
    case 0x04: /* RW0 data */
        core->xram[rw_addr(core, 0x06)] = value;
        rw_advance(core, 0x06, 0x05);
        return;
    case 0x08: /* RW1 data */
        core->xram[rw_addr(core, 0x0A)] = value;
        rw_advance(core, 0x0A, 0x09);
        return;
    case 0x0C: /* XSTACK push */
        if (core->xstack_ptr > 0)
            core->xstack[--core->xstack_ptr] = value;
        return;
    case 0x10: /* IRQ: enable mask also acknowledges the enabled sources */
        core->regs[0x10] = value;
        core->irq_enabled = value;
        core->irq_pending &= ~value;
        return;
    default:
        core->regs[reg] = value;
        return;
    }
}

bool ria_core_set_reset_vector(ria_core_t *core, uint16_t vector)
{
    if (!core->reset_held)
        return false;
    core->regs[0x1C] = vector & 0xFF;
    core->regs[0x1D] = vector >> 8;
    core->reset_vector = vector;
    core->vector_set = true;
    return true;
}

void ria_core_memory_loaded(ria_core_t *core)
{
    core->memory_loaded = true;
}

bool ria_core_load_memory(ria_core_t *core, const uint8_t *image, size_t len,
                          uint16_t base, ria_core_bus_write write_cb,
                          ria_core_bus_read read_cb, void *ctx)
{
    if (!core->reset_held || core->bus_high_z || !write_cb || !read_cb)
        return false;

    for (size_t i = 0; i < len; i++)
    {
        uint16_t addr = (uint16_t)(base + i);
        write_cb(ctx, addr, image[i]);
    }
    for (size_t i = 0; i < len; i++)
    {
        uint16_t addr = (uint16_t)(base + i);
        if (read_cb(ctx, addr) != image[i])
            return false;
    }
    core->memory_loaded = true;
    return true;
}

bool ria_core_release_reset(ria_core_t *core)
{
    if (core->bus_high_z || !core->memory_loaded || !core->vector_set)
        return false;
    core->reset_held = false;
    return true;
}

void ria_core_trigger_irq(ria_core_t *core, uint8_t flags)
{
    core->irq_pending |= flags;
}

bool ria_core_irq_asserted(const ria_core_t *core)
{
    return (core->irq_pending & core->irq_enabled) != 0;
}
