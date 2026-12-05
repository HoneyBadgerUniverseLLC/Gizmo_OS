/* GizmoOS read-only storage service implementation. See storage_service.h. */
#include "storage_service.h"

#include <string.h>

typedef struct {
    size_t len;
    size_t cap;
} writer_t;

static uint16_t req16(const storage_service_t *svc, unsigned offset)
{
    const uint8_t *p = svc->xram + STORAGE_REQ_ADDR + offset;
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static uint32_t req32(const storage_service_t *svc, unsigned offset)
{
    const uint8_t *p = svc->xram + STORAGE_REQ_ADDR + offset;
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void wput(storage_service_t *svc, writer_t *w, uint8_t byte)
{
    if (w->len < w->cap)
        svc->xram[STORAGE_RESP_ADDR + 1 + w->len++] = byte;
}

static void wstr(storage_service_t *svc, writer_t *w, const char *text)
{
    while (*text)
        wput(svc, w, (uint8_t)*text++);
}

static void wdec(storage_service_t *svc, writer_t *w, uint32_t value)
{
    char digits[10];
    unsigned n = 0;
    if (!value)
        digits[n++] = '0';
    while (value)
    {
        digits[n++] = (char)('0' + value % 10u);
        value /= 10u;
    }
    while (n)
        wput(svc, w, (uint8_t)digits[--n]);
}

static uint8_t hex_digit(uint8_t value)
{
    value &= 0x0F;
    return value < 10 ? (uint8_t)('0' + value) : (uint8_t)('A' + value - 10);
}

static void whex2(storage_service_t *svc, writer_t *w, uint8_t value)
{
    wput(svc, w, hex_digit(value >> 4));
    wput(svc, w, hex_digit(value));
}

static uint8_t map_result(const storage_service_t *svc, fat_ro_result_t result)
{
    /* A read refused by the budget is not a media failure; say so. */
    if (result == FAT_RO_IO && svc->budget_hit)
        return STORAGE_BUDGET;
    switch (result)
    {
    case FAT_RO_OK: return STORAGE_OK;
    case FAT_RO_END: return STORAGE_END;
    case FAT_RO_IO: return STORAGE_IO;
    case FAT_RO_FORMAT: return STORAGE_NO_VOLUME;
    case FAT_RO_RANGE: return STORAGE_RANGE;
    case FAT_RO_NOT_FOUND: return STORAGE_NOT_FOUND;
    default: return STORAGE_UNSUPPORTED;
    }
}

static uint32_t media_sectors(const storage_service_t *svc);
static uint32_t media_generation(const storage_service_t *svc);

static void clear_cache(storage_service_t *svc)
{
#if !defined(GIZMO_STORAGE_WRITE) && !defined(GIZMO_STORAGE_NO_CACHE)
    svc->cache_valid = 0;
    svc->cache_next = 0;
#else
    (void)svc;
#endif
}

/* FAT callbacks run with the service as context so the media generation and
 * the per-command read budget are both enforced here. */
static bool sector_read(void *ctx, uint32_t lba, uint8_t *out)
{
    storage_service_t *svc = ctx;
    if (!svc->media.read || lba >= media_sectors(svc) ||
        media_generation(svc) != svc->mounted_generation)
        return false;
#if !defined(GIZMO_STORAGE_WRITE) && !defined(GIZMO_STORAGE_NO_CACHE)
    for (unsigned i = 0; i < 8; ++i)
        if ((svc->cache_valid & (1u << i)) && svc->cache_lba[i] == lba)
        {
            memcpy(out, svc->cache_data[i], FAT_RO_SECTOR_SIZE);
            return true;
        }
#endif
    if (!svc->reads_left)
    {
        svc->budget_hit = true;
        return false;
    }
    svc->reads_left--;
    if (!svc->media.read(svc->media.ctx, svc->mounted_generation, lba, out) ||
        media_generation(svc) != svc->mounted_generation)
    {
        clear_cache(svc);
        return false;
    }
#if !defined(GIZMO_STORAGE_WRITE) && !defined(GIZMO_STORAGE_NO_CACHE)
    unsigned slot = svc->cache_next;
    svc->cache_lba[slot] = lba;
    memcpy(svc->cache_data[slot], out, FAT_RO_SECTOR_SIZE);
    svc->cache_valid |= (uint8_t)(1u << slot);
    svc->cache_next = (uint8_t)((slot + 1u) % 8u);
#endif
    return true;
}

static uint32_t media_sectors(const storage_service_t *svc)
{
    return svc->media.sectors ? svc->media.sectors(svc->media.ctx) : 0;
}

static uint32_t media_generation(const storage_service_t *svc)
{
    return svc->media.generation ? svc->media.generation(svc->media.ctx) : 0;
}

void storage_service_init(storage_service_t *svc, uint8_t *xram,
                          const storage_media_t *media)
{
    memset(svc, 0, sizeof *svc);
    svc->xram = xram;
    if (media)
        svc->media = *media;
    svc->read_limit = STORAGE_MAX_SECTOR_READS;
}

/* Mount or revalidate the volume. A changed medium generation forces a new
 * mount; an unchanged one keeps the existing volume. */
static void refresh_mount(storage_service_t *svc)
{
    uint32_t sectors = media_sectors(svc);
    uint32_t generation = media_generation(svc);
    if (!sectors || !svc->media.read)
    {
        clear_cache(svc);
        svc->mounted = false;
        svc->mount_result = FAT_RO_IO;
        svc->mounted_generation = generation;
        svc->ls_valid = false;
        svc->cwd_depth = 0;
        return;
    }
    if (svc->mounted && svc->mounted_generation == generation)
        return;
    clear_cache(svc);
    svc->mounted_generation = generation;
    svc->cwd_depth = 0;
    svc->reads_left = svc->read_limit ? svc->read_limit : STORAGE_MAX_SECTOR_READS;
    fat_ro_result_t result = fat_ro_mount(&svc->fs, sector_read, svc, sectors);
    svc->mount_result = result;
    svc->mounted = result == FAT_RO_OK;
    svc->ls_valid = false;
}

static uint8_t require_volume(storage_service_t *svc)
{
    refresh_mount(svc);
    if (!media_sectors(svc))
        return STORAGE_NO_MEDIA;
    if (!svc->mounted)
    {
        uint8_t status = map_result(svc, svc->mount_result);
        return status == STORAGE_OK ? STORAGE_NO_VOLUME : status;
    }
    return STORAGE_OK;
}

static bool parse_name(const uint8_t *p, char *out)
{
    unsigned n = 0, dots = 0, base = 0, ext = 0;
    for (; n < STORAGE_NAME_MAX; ++n)
    {
        uint8_t c = p[n];
        if (!c)
            break;
        if (c < 0x21 || c > 0x7E)
            return false;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?')
            return false;
        if (c == '.')
        {
            if (++dots > 1)
                return false;
        }
        else if (dots)
            ++ext;
        else
            ++base;
        out[n] = (char)c;
    }
    if (!n || n == STORAGE_NAME_MAX)
        return false;
    if (out[0] == '.' || out[n - 1] == '.')
        return false;
    if (base > 8 || ext > 3)
        return false;
    out[n] = 0;
    return true;
}

static bool valid_name(const storage_service_t *svc, char *out)
{
    return parse_name(svc->xram + STORAGE_REQ_ADDR, out);
}

static uint8_t mount_text(storage_service_t *svc, writer_t *w)
{
    wstr(svc, w, "GizmoOS storage v");
    wdec(svc, w, STORAGE_VERSION_MAJOR);
    wput(svc, w, '.');
    wdec(svc, w, STORAGE_VERSION_MINOR);
    wstr(svc, w, ": ");
    uint32_t sectors = media_sectors(svc);
    if (!sectors)
    {
        wstr(svc, w, "no USB media\r\n");
        return STORAGE_NO_MEDIA;
    }
    wdec(svc, w, sectors);
    wstr(svc, w, " sectors, ");
    if (svc->mounted)
    {
        wstr(svc, w, svc->fs.bits == 16 ? "FAT16" : "FAT32");
        wstr(svc, w, ", mounted read-only\r\n");
        return STORAGE_OK;
    }
    wstr(svc, w, "no usable FAT volume (code ");
    wdec(svc, w, (uint32_t)svc->mount_result);
    wstr(svc, w, ")\r\n");
    return svc->mount_result == FAT_RO_UNSUPPORTED
        ? STORAGE_UNSUPPORTED : STORAGE_NO_VOLUME;
}

static uint8_t cmd_info(storage_service_t *svc, writer_t *w)
{
    refresh_mount(svc);
    return mount_text(svc, w);
}

static uint8_t cmd_mount(storage_service_t *svc, writer_t *w)
{
    svc->mounted = false;
    svc->ls_valid = false;
    refresh_mount(svc);
    return mount_text(svc, w);
}

/* Resolve a bounded 8.3 path without mutating the current directory.
 * Parent traversal uses the verified stack, never untrusted dot entries. */
static fat_ro_result_t open_current(storage_service_t *svc,
                                    const fat_ro_entry_t *stack, unsigned depth,
                                    fat_ro_dir_t *dir)
{
    if (!depth) { fat_ro_root(&svc->fs, dir); return FAT_RO_OK; }
    return fat_ro_open_dir(&svc->fs, &stack[depth-1], dir);
}
static uint8_t resolve_path(storage_service_t *svc, const char *path, bool directory,
                            fat_ro_entry_t *stack, unsigned *depth, fat_ro_entry_t *entry)
{
    *depth = svc->cwd_depth;
    memcpy(stack, svc->cwd, sizeof svc->cwd);
    if (*path == '/') { *depth = 0; ++path; }
    if (!*path) return directory ? STORAGE_OK : STORAGE_BAD_REQUEST;
    while (*path)
    {
        uint8_t raw[STORAGE_NAME_MAX] = {0};
        char name[STORAGE_NAME_MAX];
        unsigned n=0;
        while (*path && *path!='/')
        {
            if (n>=sizeof raw-1) return STORAGE_BAD_REQUEST;
            raw[n++]=(uint8_t)*path++;
        }
        bool more = *path=='/';
        if (more) ++path;
        if (!n || (more && !*path)) return STORAGE_BAD_REQUEST;
        if (!strcmp((char *)raw,".") || !strcmp((char *)raw,".."))
        {
            if (!directory && !more) return STORAGE_IS_DIR;
            if (raw[1] && *depth) --*depth;
            continue;
        }
        if (!parse_name(raw,name)) return STORAGE_BAD_REQUEST;
        fat_ro_dir_t dir;
        fat_ro_result_t r=open_current(svc,stack,*depth,&dir);
        if (r!=FAT_RO_OK) return map_result(svc,r);
        while ((r=fat_ro_next(&svc->fs,&dir,entry))==FAT_RO_OK)
        {
            unsigned j=0;
            for (; name[j] && entry->name[j]; ++j)
            {
                unsigned a=(unsigned char)name[j], b=(unsigned char)entry->name[j];
                if (a>='a' && a<='z') a-=32;
                if (b>='a' && b<='z') b-=32;
                if (a!=b) break;
            }
            if (!name[j] && !entry->name[j]) break;
        }
        if (r!=FAT_RO_OK) return r==FAT_RO_END ? STORAGE_NOT_FOUND : map_result(svc,r);
        if (!directory && !more) return STORAGE_OK;
        if (!(entry->attr&0x10)) return STORAGE_BAD_REQUEST;
        if (*depth>=STORAGE_DIR_DEPTH) return STORAGE_RANGE;
        r=fat_ro_open_dir(&svc->fs,entry,&dir);
        if (r!=FAT_RO_OK) return map_result(svc,r);
        stack[(*depth)++]=*entry;
    }
    return directory ? STORAGE_OK : STORAGE_BAD_REQUEST;
}

static bool get_path(const storage_service_t *svc, char *out)
{
    const uint8_t *p=svc->xram+STORAGE_REQ_ADDR+STORAGE_PATH_ADDR;
    unsigned n=0;
    for (;n<STORAGE_PATH_MAX;++n) {
        out[n]=(char)p[n];
        if (!p[n]) return n!=0;
    }
    return false;
}
static uint8_t cwd_text(storage_service_t *svc, writer_t *w)
{
    wstr(svc,w,"pwd: /");
    for (unsigned n=0;n<svc->cwd_depth;++n) {
        if(n) wput(svc,w,'/');
        wstr(svc,w,svc->cwd[n].name);
    }
    wstr(svc,w,"\r\n");
    return STORAGE_OK;
}
static uint8_t cmd_cd(storage_service_t *svc, writer_t *w)
{
    char path[STORAGE_PATH_MAX];
    if (!get_path(svc,path)) return STORAGE_BAD_REQUEST;
    uint8_t status=require_volume(svc);
    if(status!=STORAGE_OK) return status;
    fat_ro_entry_t stack[STORAGE_DIR_DEPTH], entry;
    unsigned depth;
    status=resolve_path(svc,path,true,stack,&depth,&entry);
    if(status!=STORAGE_OK) return status;
    memcpy(svc->cwd,stack,sizeof svc->cwd);
    svc->cwd_depth=(uint8_t)depth;
    svc->ls_valid=false;
    return cwd_text(svc,w);
}
static uint8_t cmd_pwd(storage_service_t *svc, writer_t *w)
{
    uint8_t status=require_volume(svc);
    return status==STORAGE_OK ? cwd_text(svc,w) : status;
}
static uint8_t find_requested(storage_service_t *svc, const char *name, bool extended,
                              fat_ro_entry_t *entry)
{
    if (!extended) return map_result(svc,fat_ro_find(&svc->fs,name,entry));
    fat_ro_entry_t stack[STORAGE_DIR_DEPTH];
    unsigned depth;
    return resolve_path(svc,name,false,stack,&depth,entry);
}

static uint8_t cmd_ls(storage_service_t *svc, writer_t *w)
{
    uint8_t status = require_volume(svc);
    if (status != STORAGE_OK)
        return status;
    uint16_t index = req16(svc, 13);
    if (index >= STORAGE_MAX_ENTRIES)
        return STORAGE_RANGE;

    fat_ro_entry_t entry;
    if (!svc->ls_valid || index < svc->ls_next)
    {
        fat_ro_result_t opened=open_current(svc,svc->cwd,svc->cwd_depth,&svc->ls_dir);
        if(opened!=FAT_RO_OK) return map_result(svc,opened);
        svc->ls_next = 0;
        svc->ls_valid = true;
    }
    while (svc->ls_next < index)
    {
        fat_ro_entry_t skipped;
        fat_ro_result_t result = fat_ro_next(&svc->fs, &svc->ls_dir, &skipped);
        if (result != FAT_RO_OK)
        {
            svc->ls_valid = false;
            return result == FAT_RO_END ? STORAGE_END : map_result(svc, result);
        }
        ++svc->ls_next;
    }
    {
        fat_ro_result_t result = fat_ro_next(&svc->fs, &svc->ls_dir, &entry);
        if (result != FAT_RO_OK)
        {
            svc->ls_valid = false;
            return result == FAT_RO_END ? STORAGE_END : map_result(svc, result);
        }
        ++svc->ls_next;
    }

    unsigned n = 0;
    while (entry.name[n])
    {
        wput(svc, w, (uint8_t)entry.name[n]);
        ++n;
    }
    while (n < 13)
    {
        wput(svc, w, ' ');
        ++n;
    }
    if (entry.attr & 0x10)
        wstr(svc, w, "dir");
    else
    {
        wdec(svc, w, entry.size);
        wstr(svc, w, " F");
    }
    wstr(svc, w, "\r\n");
    return STORAGE_OK;
}

static uint8_t cmd_stat(storage_service_t *svc, writer_t *w, bool extended)
{
    char name[STORAGE_PATH_MAX];
    if (!(extended ? get_path(svc,name) : valid_name(svc,name)))
        return STORAGE_BAD_REQUEST;
    uint8_t status = require_volume(svc);
    if (status != STORAGE_OK)
        return status;

    fat_ro_entry_t entry;
    status=find_requested(svc,name,extended,&entry);
    if (status!=STORAGE_OK) return status;

    wstr(svc, w, name);
    wstr(svc, w, ": ");
    if (entry.attr & 0x10)
        wstr(svc, w, "directory, attr ");
    else
    {
        wdec(svc, w, entry.size);
        wstr(svc, w, " bytes, file, attr ");
    }
    whex2(svc, w, entry.attr);
    wstr(svc, w, "\r\n");
    return STORAGE_OK;
}

static uint8_t cmd_cat(storage_service_t *svc, writer_t *w, bool extended)
{
    char name[STORAGE_PATH_MAX];
    if (!(extended ? get_path(svc,name) : valid_name(svc,name)))
        return STORAGE_BAD_REQUEST;
    uint8_t status = require_volume(svc);
    if (status != STORAGE_OK)
        return status;

    fat_ro_entry_t entry;
    status=find_requested(svc,name,extended,&entry);
    if (status!=STORAGE_OK) return status;
    fat_ro_result_t result;
    if (entry.attr & 0x10)
        return STORAGE_IS_DIR;
    if (entry.attr & 0x08)
        return STORAGE_UNSUPPORTED;

    uint32_t offset = req32(svc, 13);
    if (offset > entry.size)
        return STORAGE_RANGE;
    w->len = STORAGE_CAT_HEADER;
    if (offset == entry.size)
    {
        uint8_t *p = svc->xram + STORAGE_RESP_ADDR + 1;
        p[0] = p[1] = p[2] = 0;
        return STORAGE_END;
    }

    uint8_t raw[64];
    uint32_t consumed = 0;
    while (w->len < w->cap)
    {
        size_t got = 0;
        result = fat_ro_read(&svc->fs, &entry, offset + consumed,
                             raw, sizeof raw, &got);
        if (result != FAT_RO_OK)
            return map_result(svc, result);
        size_t i = 0;
        for (; i < got; ++i)
        {
            uint8_t c = raw[i];
            uint8_t esc[4];
            size_t need;
            if ((c >= 0x20 && c < 0x7F) || c == '\n' || c == '\r' || c == '\t')
            {
                esc[0] = c;
                need = 1;
            }
            else
            {
                esc[0] = '\\';
                esc[1] = 'x';
                esc[2] = hex_digit(c >> 4);
                esc[3] = hex_digit(c);
                need = 4;
            }
            if (w->len + need > w->cap)
                break;
            for (size_t k = 0; k < need; ++k)
                wput(svc, w, esc[k]);
        }
        consumed += (uint32_t)i;
        if (i < got || offset + consumed >= entry.size)
            break;
    }

    uint8_t *header = svc->xram + STORAGE_RESP_ADDR + 1;
    header[0] = (uint8_t)(consumed & 0xFF);
    header[1] = (uint8_t)(consumed >> 8);
    header[2] = (uint8_t)(w->len - STORAGE_CAT_HEADER);
    return STORAGE_OK;
}

/* Raw read for loaders: same request layout as CAT (name at +0, u32 offset
 * at +13) but the bytes are copied verbatim, because escaping would corrupt
 * a binary image. */
static uint8_t cmd_read(storage_service_t *svc, writer_t *w, bool extended)
{
    char name[STORAGE_PATH_MAX];
    if (!(extended ? get_path(svc,name) : valid_name(svc,name)))
        return STORAGE_BAD_REQUEST;
    uint8_t status = require_volume(svc);
    if (status != STORAGE_OK)
        return status;

    fat_ro_entry_t entry;
    status=find_requested(svc,name,extended,&entry);
    if (status!=STORAGE_OK) return status;
    fat_ro_result_t result;
    if (entry.attr & 0x10)
        return STORAGE_IS_DIR;
    if (entry.attr & 0x08)
        return STORAGE_UNSUPPORTED;

    uint32_t offset = req32(svc, 13);
    if (offset > entry.size)
        return STORAGE_RANGE;
    w->len = STORAGE_READ_HEADER;
    if (offset == entry.size)
    {
        uint8_t *p = svc->xram + STORAGE_RESP_ADDR + 1;
        p[0] = p[1] = 0;
        return STORAGE_END;
    }

    uint32_t consumed = 0;
    while (w->len < w->cap)
    {
        size_t got = 0;
        result = fat_ro_read(&svc->fs, &entry, offset + consumed,
                             svc->xram + STORAGE_RESP_ADDR + 1 + w->len,
                             w->cap - w->len, &got);
        if (result != FAT_RO_OK)
            return map_result(svc, result);
        if (!got)
            return STORAGE_IO;
        consumed += (uint32_t)got;
        w->len += got;
        if (offset + consumed >= entry.size)
            break;
    }
    uint8_t *header = svc->xram + STORAGE_RESP_ADDR + 1;
    header[0] = (uint8_t)(consumed & 0xFF);
    header[1] = (uint8_t)(consumed >> 8);
    return STORAGE_OK;
}

#ifdef GIZMO_STORAGE_WRITE
static bool sector_write(void *ctx, uint32_t lba, const uint8_t *in)
{
    storage_service_t *svc = ctx;
    if (!svc->media.write || !svc->writes_left)
        return false;
    svc->writes_left--;
    return svc->media.write(svc->media.ctx, svc->mounted_generation, lba, in);
}

static uint8_t map_rw(const storage_service_t *svc, fat_rw_result_t r)
{
    switch (r)
    {
    case FAT_RW_OK: return STORAGE_OK;
    case FAT_RW_EXISTS: return STORAGE_EXISTS;
    case FAT_RW_NOT_FOUND: return STORAGE_NOT_FOUND;
    case FAT_RW_FULL: return STORAGE_FULL;
    case FAT_RW_IO: return svc->budget_hit ? STORAGE_BUDGET : STORAGE_IO;
    case FAT_RW_FORMAT: return STORAGE_NO_VOLUME;
    case FAT_RW_RANGE: return STORAGE_RANGE;
    case FAT_RW_IS_DIR: return STORAGE_IS_DIR;
    case FAT_RW_BAD_NAME: return STORAGE_BAD_REQUEST;
    default: return STORAGE_UNSUPPORTED;
    }
}

/* Mount (or revalidate) the writable volume for the current medium. */
static uint8_t require_rw(storage_service_t *svc)
{
    refresh_mount(svc);
    if (!media_sectors(svc))
        return STORAGE_NO_MEDIA;
    if (!svc->media.write || !svc->media.read)
        return STORAGE_UNSUPPORTED;
    if (!svc->mounted)
        return map_result(svc, svc->mount_result);
    uint32_t generation = media_generation(svc);
    if (svc->cwd_depth) return STORAGE_UNSUPPORTED;
    if (svc->rw_ready && svc->rw_generation == generation)
        return STORAGE_OK;
    svc->rw_generation = generation;
    svc->rw_ready = false;
    svc->reads_left = svc->read_limit ? svc->read_limit : STORAGE_MAX_SECTOR_READS;
    fat_rw_result_t r = fat_rw_mount(&svc->rw, sector_read, sector_write, svc,
                                    media_sectors(svc));
    if (r == FAT_RW_OK)
    {
        svc->rw_ready = true;
        return STORAGE_OK;
    }
    return map_rw(svc, r);
}

/* Any successful mutation invalidates the read mount and listing cursor so
 * later reads cannot serve a stale directory. */
static void invalidate_reads(storage_service_t *svc)
{
    svc->mounted = false;
    svc->ls_valid = false;
}

static uint8_t cmd_write(storage_service_t *svc, writer_t *w)
{
    char name[STORAGE_NAME_MAX];
    if (!valid_name(svc, name))
        return STORAGE_BAD_REQUEST;
    uint16_t len = req16(svc, 13);
    if (len > STORAGE_WRITE_DATA_MAX)
        return STORAGE_RANGE;
    uint8_t status = require_rw(svc);
    if (status != STORAGE_OK)
        return status;

    const uint8_t *data = svc->xram + STORAGE_REQ_ADDR + 15;
    svc->writes_left = STORAGE_MAX_SECTOR_WRITES;
    fat_rw_result_t r = fat_rw_create(&svc->rw, name, len ? data : NULL, len);
    if (r != FAT_RW_OK)
        return map_rw(svc, r);
    invalidate_reads(svc);
    wstr(svc, w, "created ");
    wstr(svc, w, name);
    wstr(svc, w, ", ");
    wdec(svc, w, len);
    wstr(svc, w, " bytes\r\n");
    return STORAGE_OK;
}

static uint8_t cmd_delete(storage_service_t *svc, writer_t *w)
{
    char name[STORAGE_NAME_MAX];
    if (!valid_name(svc, name))
        return STORAGE_BAD_REQUEST;
    uint8_t status = require_rw(svc);
    if (status != STORAGE_OK)
        return status;

    svc->writes_left = STORAGE_MAX_SECTOR_WRITES;
    fat_rw_result_t r = fat_rw_delete(&svc->rw, name);
    if (r != FAT_RW_OK)
        return map_rw(svc, r);
    invalidate_reads(svc);
    wstr(svc, w, "deleted ");
    wstr(svc, w, name);
    wstr(svc, w, "\r\n");
    return STORAGE_OK;
}

static uint8_t cmd_rename(storage_service_t *svc, writer_t *w)
{
    char from[STORAGE_NAME_MAX];
    if (!valid_name(svc, from))
        return STORAGE_BAD_REQUEST;
    /* The new name lives at +16; reuse the same 8.3 rules. */
    char to[STORAGE_NAME_MAX];
    if (!parse_name(svc->xram + STORAGE_REQ_ADDR + 16, to))
        return STORAGE_BAD_REQUEST;

    uint8_t status = require_rw(svc);
    if (status != STORAGE_OK)
        return status;
    svc->writes_left = STORAGE_MAX_SECTOR_WRITES;
    fat_rw_result_t r = fat_rw_rename(&svc->rw, from, to);
    if (r != FAT_RW_OK)
        return map_rw(svc, r);
    invalidate_reads(svc);
    wstr(svc, w, "renamed ");
    wstr(svc, w, from);
    wstr(svc, w, " to ");
    wstr(svc, w, to);
    wstr(svc, w, "\r\n");
    return STORAGE_OK;
}
#endif /* GIZMO_STORAGE_WRITE */

uint8_t storage_service_execute(storage_service_t *svc, uint8_t command)
{
    writer_t writer = { 0, STORAGE_PAYLOAD_MAX };
    uint8_t status;
    if (!svc || !svc->xram)
        return STORAGE_IO;
    svc->reads_left = svc->read_limit ? svc->read_limit : STORAGE_MAX_SECTOR_READS;
    svc->budget_hit = false;
    switch (command & 0x7F)
    {
    case STORAGE_CMD_INFO: status = cmd_info(svc, &writer); break;
    case STORAGE_CMD_MOUNT: status = cmd_mount(svc, &writer); break;
    case STORAGE_CMD_LS: status = cmd_ls(svc, &writer); break;
    case STORAGE_CMD_CAT: status = cmd_cat(svc, &writer, false); break;
    case STORAGE_CMD_STAT: status = cmd_stat(svc, &writer, false); break;
    case STORAGE_CMD_CD: status=cmd_cd(svc,&writer); break;
    case STORAGE_CMD_PWD: status=cmd_pwd(svc,&writer); break;
    case STORAGE_CMD_PATH_STAT: status=cmd_stat(svc,&writer,true); break;
    case STORAGE_CMD_PATH_CAT: status=cmd_cat(svc,&writer,true); break;
    case STORAGE_CMD_PATH_READ: status=cmd_read(svc,&writer,true); break;
    case STORAGE_CMD_READ: status = cmd_read(svc, &writer, false); break;
#ifdef GIZMO_STORAGE_WRITE
    case STORAGE_CMD_WRITE: status = cmd_write(svc, &writer); break;
    case STORAGE_CMD_DELETE: status = cmd_delete(svc, &writer); break;
    case STORAGE_CMD_RENAME: status = cmd_rename(svc, &writer); break;
#else
    case STORAGE_CMD_WRITE:
    case STORAGE_CMD_DELETE:
    case STORAGE_CMD_RENAME:
        status = STORAGE_UNSUPPORTED;
        break;
#endif
    default: status = STORAGE_BAD_REQUEST; break;
    }
    /* A failed command reports through the control register, not the
     * payload, so stale text cannot be mistaken for output. CAT keeps its
     * header-only payload for the same reason: the kernel stops on status. */
    if (status != STORAGE_OK && command != STORAGE_CMD_INFO &&
        command != STORAGE_CMD_MOUNT && command != STORAGE_CMD_CAT &&
        command != STORAGE_CMD_READ && command != STORAGE_CMD_PATH_CAT &&
        command != STORAGE_CMD_PATH_READ)
        writer.len = 0;
    if (writer.len > STORAGE_PAYLOAD_MAX)
        writer.len = STORAGE_PAYLOAD_MAX;
    svc->xram[STORAGE_RESP_ADDR] = (uint8_t)writer.len;
    return status;
}
