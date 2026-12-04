/* GizmoOS RIA boot orchestrator implementation. See boot.h. */
#include "boot.h"

#include <string.h>

void boot_init(boot_state_t *boot, const boot_cb_t *cb)
{
    memset(boot, 0, sizeof *boot);
    boot->phase = BOOT_SAFE;
    boot->result = BOOT_OK;
    boot->cb = *cb;
}

bool boot_task(boot_state_t *boot, ria_core_t *core)
{
    boot_cb_t *cb = &boot->cb;
    switch (boot->phase)
    {
    case BOOT_SAFE:
        boot->phase = BOOT_WAIT_BOARD;
        return false;

    case BOOT_WAIT_BOARD:
        if (!cb->board_verified(cb->ctx))
            return false;
        ria_core_bus_ready(core);
        boot->phase = BOOT_LOAD;
        return false;

    case BOOT_LOAD:
        /* Write the image and verify each byte by reading it back before
         * the next write, so a shorted or stuck data line is caught during
         * load rather than after reset is released. */
        {
            uint8_t buf[256];
            size_t n;
            while ((n = cb->image_read(cb->ctx, buf, sizeof buf)) > 0)
            {
                for (size_t i = 0; i < n; i++)
                {
                    if (boot->bytes_loaded >= BOOT_IMAGE_MAX)
                    {
                        boot->result = BOOT_ERR_IMAGE_TOO_LARGE;
                        boot->phase = BOOT_FAILED;
                        return false;
                    }
                    uint16_t addr = (uint16_t)(0x0200 + boot->bytes_loaded);
                    cb->bus_write(cb->ctx, addr, buf[i]);
                    if (cb->bus_read(cb->ctx, addr) != buf[i])
                    {
                        boot->result = BOOT_ERR_VERIFY_FAILED;
                        boot->phase = BOOT_FAILED;
                        return false;
                    }
                    boot->bytes_loaded++;
                }
            }
        }
        boot->phase = BOOT_VECTOR;
        ria_core_memory_loaded(core);
        return false;

    case BOOT_VECTOR:
        if (!ria_core_set_reset_vector(core, boot->reset_vector))
        {
            boot->result = BOOT_ERR_VECTOR_UNSET;
            boot->phase = BOOT_FAILED;
            return false;
        }
        if (!ria_core_release_reset(core))
        {
            boot->result = BOOT_ERR_VECTOR_UNSET;
            boot->phase = BOOT_FAILED;
            return false;
        }
        boot->phase = BOOT_RUNNING;
        return true;

    case BOOT_RUNNING:
        return true;

    case BOOT_FAILED:
    default:
        return false;
    }
}
