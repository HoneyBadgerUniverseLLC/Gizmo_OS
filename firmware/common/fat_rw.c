/* Safe FAT write layer. See fat_rw.h. */
#include "fat_rw.h"

#include <string.h>

#define SECTOR FAT_RO_SECTOR_SIZE
#define ENTRIES_PER_SECTOR 16u

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static uint32_t cluster_bytes(const fat_rw_t *rw)
{
    return (uint32_t)rw->fs.spc * SECTOR;
}

static bool valid_cluster(const fat_rw_t *rw, uint32_t c)
{
    return c >= 2 && c - 2 < rw->fs.clusters;
}

static uint32_t eoc_value(const fat_rw_t *rw)
{
    return rw->fs.bits == 16 ? 0xFFFFu : 0x0FFFFFFFu;
}

static bool is_eoc(const fat_rw_t *rw, uint32_t v)
{
    return rw->fs.bits == 16 ? v >= 0xFFF8u : v >= 0x0FFFFFF8u;
}

static fat_rw_result_t read_sector(fat_rw_t *rw, uint32_t lba)
{
    if (lba >= rw->fs.sectors)
        return FAT_RW_RANGE;
    rw->reads++;
    return rw->fs.read(rw->fs.ctx, lba, rw->sec) ? FAT_RW_OK : FAT_RW_IO;
}

static fat_rw_result_t flush_sector(fat_rw_t *rw, uint32_t lba)
{
    if (lba >= rw->fs.sectors)
        return FAT_RW_RANGE;
    rw->writes++;
    return rw->write(rw->ctx, lba, rw->sec) ? FAT_RW_OK : FAT_RW_IO;
}

/* Read the first FAT only: the copies are kept identical and a mismatch is
 * not recoverable here. */
static fat_rw_result_t fat_read(fat_rw_t *rw, uint32_t cluster,
                                uint32_t *value)
{
    uint32_t bytes = rw->fs.bits / 8u;
    uint32_t pos = cluster * bytes;
    uint32_t rel = pos / SECTOR;
    if (rel >= rw->fs.fat_sectors)
        return FAT_RW_FORMAT;
    fat_rw_result_t r = read_sector(rw, rw->fs.fat + rel);
    if (r != FAT_RW_OK)
        return r;
    const uint8_t *p = rw->sec + pos % SECTOR;
    *value = rw->fs.bits == 16 ? le16(p) : le32(p) & 0x0FFFFFFFu;
    return FAT_RW_OK;
}

/* Update every FAT copy so a mount that reads the second FAT stays valid. */
static fat_rw_result_t fat_write(fat_rw_t *rw, uint32_t cluster,
                                 uint32_t value)
{
    uint32_t bytes = rw->fs.bits / 8u;
    uint32_t pos = cluster * bytes;
    uint32_t rel = pos / SECTOR;
    if (rel >= rw->fs.fat_sectors)
        return FAT_RW_FORMAT;
    for (uint8_t copy = 0; copy < rw->fs.fat_count; ++copy)
    {
        uint32_t lba = rw->fs.fat + (uint32_t)copy * rw->fs.fat_sectors + rel;
        fat_rw_result_t r = read_sector(rw, lba);
        if (r != FAT_RW_OK)
            return r;
        uint8_t *p = rw->sec + pos % SECTOR;
        if (rw->fs.bits == 16)
            put16(p, (uint16_t)value);
        else
            put32(p, (le32(p) & 0xF0000000u) | (value & 0x0FFFFFFFu));
        r = flush_sector(rw, lba);
        if (r != FAT_RW_OK)
            return r;
    }
    return FAT_RW_OK;
}

/* Build the 11-byte directory form of a validated 8.3 name. */
static bool make_short(const char *name, uint8_t out[11])
{
    unsigned base = 0, ext = 0, part = 0;
    memset(out, ' ', 11);
    if (!name || !*name)
        return false;
    for (const char *p = name; *p; ++p)
    {
        unsigned char c = (unsigned char)*p;
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        if (c == '.')
        {
            if (part)
                return false;
            part = 1;
            continue;
        }
        if (c < 0x21 || c > 0x7E || c == '"' || c == '*' || c == '+' ||
            c == ',' || c == '/' || c == ':' || c == ';' || c == '<' ||
            c == '=' || c == '>' || c == '?' || c == '[' || c == '\\' ||
            c == ']' || c == '|')
            return false;
        if (!part)
        {
            if (base >= 8)
                return false;
            out[base++] = c;
        }
        else
        {
            if (ext >= 3)
                return false;
            out[8 + ext++] = c;
        }
    }
    return base != 0;
}

static bool entry_matches(const uint8_t *p, const uint8_t short_name[11])
{
    if (p[0] == 0x00 || p[0] == 0xE5 || p[11] == 0x0F)
        return false;
    return memcmp(p, short_name, 11) == 0;
}

/* Root directory iteration that exposes raw slots, which the read-only
 * reader's entry API does not. */
typedef struct {
    uint32_t index;    /* FAT16: entry index */
    uint32_t cluster;  /* FAT32: current cluster */
    uint32_t sector;   /* sector within cluster */
    uint32_t steps;
    bool ended;
} root_it_t;

static void root_begin(fat_rw_t *rw, root_it_t *it)
{
    memset(it, 0, sizeof *it);
    it->cluster = rw->fs.root_cluster;
}

static fat_rw_result_t root_next_lba(fat_rw_t *rw, root_it_t *it,
                                     uint32_t *lba)
{
    if (it->ended)
        return FAT_RW_NOT_FOUND;
    if (rw->fs.bits == 16)
    {
        if (it->index >= rw->fs.root_entries)
        {
            it->ended = true;
            return FAT_RW_NOT_FOUND;
        }
        *lba = rw->fs.root + it->index / ENTRIES_PER_SECTOR;
        return FAT_RW_OK;
    }
    if (it->sector >= rw->fs.spc)
    {
        uint32_t next;
        if (++it->steps >= rw->fs.clusters)
            return FAT_RW_FORMAT;
        fat_rw_result_t r = fat_read(rw, it->cluster, &next);
        if (r != FAT_RW_OK)
            return r;
        if (is_eoc(rw, next))
        {
            it->ended = true;
            return FAT_RW_NOT_FOUND;
        }
        if (!valid_cluster(rw, next))
            return FAT_RW_FORMAT;
        it->cluster = next;
        it->sector = 0;
    }
    *lba = rw->fs.data + (it->cluster - 2u) * rw->fs.spc + it->sector;
    return FAT_RW_OK;
}

typedef struct {
    uint32_t lba;
    uint16_t offset;
    fat_ro_entry_t entry;
} slot_t;

/* Look for a named entry, or for the first free slot when name is NULL. */
static fat_rw_result_t scan_root(fat_rw_t *rw, const char *name,
                                 slot_t *out)
{
    uint8_t short_name[11];
    if (name && !make_short(name, short_name))
        return FAT_RW_BAD_NAME;

    root_it_t it;
    root_begin(rw, &it);
    uint32_t lba;
    fat_rw_result_t r;
    while ((r = root_next_lba(rw, &it, &lba)) == FAT_RW_OK)
    {
        r = read_sector(rw, lba);
        if (r != FAT_RW_OK)
            return r;
        for (unsigned i = 0; i < ENTRIES_PER_SECTOR; ++i)
        {
            uint16_t off = (uint16_t)(i * 32);
            const uint8_t *p = rw->sec + off;
            if (!name)
            {
                if (p[0] == 0x00 || p[0] == 0xE5)
                {
                    out->lba = lba;
                    out->offset = off;
                    memset(&out->entry, 0, sizeof out->entry);
                    return FAT_RW_OK;
                }
                continue;
            }
            if (p[0] == 0)
                return FAT_RW_NOT_FOUND;
            if (!entry_matches(p, short_name))
                continue;
            out->lba = lba;
            out->offset = off;
            out->entry.attr = p[11];
            out->entry.cluster = le16(p + 26);
            if (rw->fs.bits == 32)
                out->entry.cluster |= (uint32_t)(le16(p + 20) & 0x0FFF) << 16;
            out->entry.size = le32(p + 28);
            out->entry.name[0] = 0;
            return FAT_RW_OK;
        }
        if (rw->fs.bits == 16)
            it.index += ENTRIES_PER_SECTOR;
        else
            ++it.sector;
    }
    return r == FAT_RW_NOT_FOUND ? FAT_RW_NOT_FOUND : r;
}

static fat_rw_result_t invalidate(fat_rw_t *rw)
{
    rw->fs.dir_valid = false;
    return FAT_RW_OK;
}

/* Collect `need` free clusters without modifying anything. */
static fat_rw_result_t allocate(fat_rw_t *rw, uint32_t need)
{
    uint32_t found = 0, cached = UINT32_MAX;
    uint32_t bytes = rw->fs.bits / 8u;
    for (uint32_t c = 2; c - 2 < rw->fs.clusters && found < need; ++c)
    {
        uint32_t pos = c * bytes, rel = pos / SECTOR;
        if (rel >= rw->fs.fat_sectors)
            return FAT_RW_FORMAT;
        if (rel != cached)
        {
            fat_rw_result_t r = read_sector(rw, rw->fs.fat + rel);
            if (r != FAT_RW_OK)
                return r;
            cached = rel;
        }
        const uint8_t *p = rw->sec + pos % SECTOR;
        uint32_t value = bytes == 2 ? le16(p) : le32(p) & 0x0FFFFFFFu;
        if (value == 0)
            rw->chain[found++] = c;
    }
    return found == need ? FAT_RW_OK : FAT_RW_FULL;
}

static fat_rw_result_t write_entry(fat_rw_t *rw, const slot_t *slot,
                                   const uint8_t short_name[11],
                                   uint32_t first, uint32_t size)
{
    fat_rw_result_t r = read_sector(rw, slot->lba);
    if (r != FAT_RW_OK)
        return r;
    uint8_t *p = rw->sec + slot->offset;
    memset(p, 0, 32);
    memcpy(p, short_name, 11);
    p[11] = 0x20;
    put16(p + 20, (uint16_t)(first >> 16));
    put16(p + 26, (uint16_t)first);
    put32(p + 28, size);
    return flush_sector(rw, slot->lba);
}

fat_rw_result_t fat_rw_mount(fat_rw_t *rw, fat_ro_read_sector read,
                             fat_rw_write_sector write, void *ctx,
                             uint32_t sectors)
{
    if (!rw || !read || !write)
        return FAT_RW_IO;
    memset(rw, 0, sizeof *rw);
    rw->write = write;
    rw->ctx = ctx;
    fat_ro_result_t r = fat_ro_mount(&rw->fs, read, ctx, sectors);
    switch (r)
    {
    case FAT_RO_OK: return FAT_RW_OK;
    case FAT_RO_FORMAT: return FAT_RW_FORMAT;
    case FAT_RO_RANGE: return FAT_RW_RANGE;
    case FAT_RO_UNSUPPORTED: return FAT_RW_UNSUPPORTED;
    default: return FAT_RW_IO;
    }
}

fat_rw_result_t fat_rw_create(fat_rw_t *rw, const char *name,
                              const uint8_t *data, uint32_t len)
{
    if (!rw || !rw->fs.mounted)
        return FAT_RW_FORMAT;
    uint8_t short_name[11];
    if (!make_short(name, short_name))
        return FAT_RW_BAD_NAME;
    if (len && !data)
        return FAT_RW_RANGE;

    slot_t found;
    fat_rw_result_t r = scan_root(rw, name, &found);
    if (r == FAT_RW_OK)
        return FAT_RW_EXISTS;
    if (r != FAT_RW_NOT_FOUND)
        return r;

    uint32_t cbytes = cluster_bytes(rw);
    uint32_t need = len ? (len + cbytes - 1u) / cbytes : 0;
    if (need > FAT_RW_MAX_CLUSTERS)
        return FAT_RW_RANGE;

    /* Fail before writing anything if the directory is full. */
    slot_t slot;
    r = scan_root(rw, NULL, &slot);
    if (r != FAT_RW_OK)
        return r == FAT_RW_NOT_FOUND ? FAT_RW_FULL : r;

    if (need)
    {
        r = allocate(rw, need);
        if (r != FAT_RW_OK)
            return r;
    }

    /* 1. Data first, zero padded, so a crash leaves only unreferenced
     * clusters behind. */
    for (uint32_t i = 0; i < need; ++i)
    {
        uint32_t base = i * cbytes;
        for (uint32_t s = 0; s < rw->fs.spc; ++s)
        {
            memset(rw->sec, 0, SECTOR);
            uint32_t at = base + s * SECTOR;
            if (at < len)
            {
                uint32_t take = len - at;
                if (take > SECTOR)
                    take = SECTOR;
                memcpy(rw->sec, data + at, take);
            }
            uint32_t lba = rw->fs.data +
                (rw->chain[i] - 2u) * rw->fs.spc + s;
            r = flush_sector(rw, lba);
            if (r != FAT_RW_OK)
                return r;
        }
    }

    /* 2. FAT chain. */
    for (uint32_t i = 0; i < need; ++i)
    {
        uint32_t value = (i + 1 < need) ? rw->chain[i + 1] : eoc_value(rw);
        r = fat_write(rw, rw->chain[i], value);
        if (r != FAT_RW_OK)
            return r;
    }

    /* 3. Directory entry last: it is the commit point. */
    r = write_entry(rw, &slot, short_name, need ? rw->chain[0] : 0, len);
    if (r != FAT_RW_OK)
        return r;
    return invalidate(rw);
}

fat_rw_result_t fat_rw_delete(fat_rw_t *rw, const char *name)
{
    if (!rw || !rw->fs.mounted)
        return FAT_RW_FORMAT;
    slot_t slot;
    fat_rw_result_t r = scan_root(rw, name, &slot);
    if (r != FAT_RW_OK)
        return r;
    if (slot.entry.attr & 0x10)
        return FAT_RW_IS_DIR;
    if (slot.entry.attr & 0x08)
        return FAT_RW_UNSUPPORTED;

    /* Commit the removal first, then release the chain. A failure between
     * the two leaks clusters but cannot resurrect a half-linked file. */
    r = read_sector(rw, slot.lba);
    if (r != FAT_RW_OK)
        return r;
    rw->sec[slot.offset] = 0xE5;
    r = flush_sector(rw, slot.lba);
    if (r != FAT_RW_OK)
        return r;
    invalidate(rw);

    uint32_t c = slot.entry.cluster;
    uint32_t steps = 0;
    while (valid_cluster(rw, c))
    {
        uint32_t next;
        r = fat_read(rw, c, &next);
        if (r != FAT_RW_OK)
            return r;
        r = fat_write(rw, c, 0);
        if (r != FAT_RW_OK)
            return r;
        if (is_eoc(rw, next))
            break;
        if (++steps >= rw->fs.clusters)
            return FAT_RW_FORMAT;
        c = next;
    }
    return FAT_RW_OK;
}

fat_rw_result_t fat_rw_rename(fat_rw_t *rw, const char *from, const char *to)
{
    if (!rw || !rw->fs.mounted)
        return FAT_RW_FORMAT;
    uint8_t short_name[11];
    if (!make_short(to, short_name))
        return FAT_RW_BAD_NAME;

    slot_t slot;
    fat_rw_result_t r = scan_root(rw, from, &slot);
    if (r != FAT_RW_OK)
        return r;
    if (slot.entry.attr & 0x10)
        return FAT_RW_IS_DIR;

    slot_t clash;
    r = scan_root(rw, to, &clash);
    if (r == FAT_RW_OK)
        return FAT_RW_EXISTS;
    if (r != FAT_RW_NOT_FOUND)
        return r;

    r = read_sector(rw, slot.lba);
    if (r != FAT_RW_OK)
        return r;
    memcpy(rw->sec + slot.offset, short_name, 11);
    r = flush_sector(rw, slot.lba);
    if (r != FAT_RW_OK)
        return r;
    return invalidate(rw);
}

fat_rw_result_t fat_rw_check(fat_rw_t *rw, uint32_t *files, uint32_t *leaked)
{
    if (!rw || !rw->fs.mounted)
        return FAT_RW_FORMAT;
    if (files)
        *files = 0;

    /* Count allocated clusters straight from the FAT. */
    uint32_t allocated = 0;
    uint32_t per_sector = SECTOR / (rw->fs.bits / 8u);
    for (uint32_t rel = 0; rel < rw->fs.fat_sectors; ++rel)
    {
        fat_rw_result_t r = read_sector(rw, rw->fs.fat + rel);
        if (r != FAT_RW_OK)
            return r;
        for (uint32_t i = 0; i < per_sector; ++i)
        {
            uint32_t cluster = rel * per_sector + i;
            if (cluster < 2 || cluster - 2 >= rw->fs.clusters)
                continue;
            uint32_t v = rw->fs.bits == 16 ? le16(rw->sec + 2 * i)
                                           : le32(rw->sec + 4 * i) & 0x0FFFFFFFu;
            if (v != 0)
                ++allocated;
        }
    }

    /* Every directory entry must own a chain of the expected length. */
    uint32_t cbytes = cluster_bytes(rw);
    uint32_t owned = 0;
    fat_ro_dir_t dir;
    fat_ro_entry_t entry;
    fat_ro_root(&rw->fs, &dir);
    fat_ro_result_t fr;
    while ((fr = fat_ro_next(&rw->fs, &dir, &entry)) == FAT_RO_OK)
    {
        if (entry.attr & 0x18)
            continue;
        if (files)
            ++*files;
        uint32_t want = entry.size
            ? (entry.size + cbytes - 1u) / cbytes : 0;
        uint32_t c = entry.cluster;
        uint32_t steps = 0;
        while (valid_cluster(rw, c))
        {
            uint32_t next;
            fat_rw_result_t r = fat_read(rw, c, &next);
            if (r != FAT_RW_OK)
                return r;
            ++owned;
            if (is_eoc(rw, next))
                break;
            if (++steps > want + 1u)
                return FAT_RW_FORMAT; /* chain longer than the size says */
            c = next;
        }
        if (steps + 1u != want)
            return FAT_RW_FORMAT;     /* chain shorter than the size says */
    }
    if (fr != FAT_RO_END)
        return FAT_RW_FORMAT;
    if (leaked)
        *leaked = allocated > owned ? allocated - owned : 0;
    return allocated == owned ? FAT_RW_OK : FAT_RW_FORMAT;
}
