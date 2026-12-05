/* Test adapter: run the real storage service in the host bus model.
 *
 * storage_service.c and fat_ro.c are compiled unchanged. The model supplies
 * the medium as a flat byte image, so the C service exercises the same code
 * path as the firmware while machine.py drives the 65C02. Not part of any
 * firmware build.
 */
#include "storage_service.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *disk;
    uint32_t sectors;
    uint32_t present;
    storage_service_t svc;
} model_media_t;

static uint32_t m_sectors(void *ctx)
{
    model_media_t *m = ctx;
    return m->present ? m->sectors : 0;
}

static uint32_t m_generation(void *ctx)
{
    (void)ctx;
    return 1;
}

#ifdef GIZMO_STORAGE_WRITE
static bool m_write(void *ctx, uint32_t generation, uint32_t lba,
                    const uint8_t *in)
{
    model_media_t *m = ctx;
    if (generation != 1 || !m->present || lba >= m->sectors)
        return false;
    memcpy(m->disk + (size_t)lba * 512u, in, 512u);
    return true;
}
#endif

static bool m_read(void *ctx, uint32_t generation, uint32_t lba, uint8_t *out)
{
    model_media_t *m = ctx;
    if (generation != 1 || !m->present || lba >= m->sectors)
        return false;
    memcpy(out, m->disk + (size_t)lba * 512u, 512u);
    return true;
}

model_media_t *gizmo_model_storage_new(const uint8_t *disk, uint32_t sectors)
{
    if (!disk || !sectors)
        return NULL;
    model_media_t *m = calloc(1, sizeof *m);
    if (!m)
        return NULL;
    m->disk = malloc((size_t)sectors * 512u);
    if (!m->disk)
    {
        free(m);
        return NULL;
    }
    memcpy(m->disk, disk, (size_t)sectors * 512u);
    m->sectors = sectors;
    m->present = 1;
    storage_media_t media = {
        .sectors = m_sectors,
        .generation = m_generation,
        .read = m_read,
#ifdef GIZMO_STORAGE_WRITE
        .write = m_write,
#endif
        .ctx = m
    };
    storage_service_init(&m->svc, NULL, &media);
    return m;
}

void gizmo_model_storage_set_media(model_media_t *m, uint32_t present)
{
    if (m)
        m->present = present;
}

void gizmo_model_storage_free(model_media_t *m)
{
    if (!m)
        return;
    free(m->disk);
    free(m);
}

uint8_t gizmo_model_storage_exec(model_media_t *m, uint8_t *xram, uint8_t command)
{
    if (!m || !xram)
        return STORAGE_IO;
    m->svc.xram = xram;
    return storage_service_execute(&m->svc, command);
}
