#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "platform.h"

#include <fcntl.h>
#include <unistd.h>

#ifdef GIZMO_NATIVE
#include <rp6502.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#endif

/* f_stat_t.fattrib directory bit, documented by the RP6502 SDK in
 * src/osal/dir.h as "RDO 0x01 HID 0x02 SYS 0x04 DIR 0x10 ARC 0x20". */
#define GIZMO_FATTRIB_DIR 0x10
/* Upper bound on entries printed by one listing, to keep the output bounded. */
#define GIZMO_LS_MAX_ENTRIES 64
/* Upper bound on bytes printed by cat, to keep the output bounded. */
#define GIZMO_CAT_MAX_BYTES 4096

/* Print one byte so file and directory contents cannot inject terminal
 * escape sequences. Printable ASCII passes through; everything else is
 * shown as a \xNN escape. */
static void gizmo_putbyte(unsigned char b)
{
    if (b >= 0x20 && b <= 0x7e)
        putchar(b);
    else
        printf("\\x%02X", b);
}

/* A portable, bounded name for common errno values, so error messages are
 * readable without pulling in a full strerror table. */
static const char *gizmo_errno_name(int err)
{
    switch (err) {
#ifdef EACCES
    case EACCES: return "permission denied";
#endif
#ifdef EAGAIN
    case EAGAIN: return "try again";
#endif
#ifdef EBADF
    case EBADF: return "bad file descriptor";
#endif
#ifdef EEXIST
    case EEXIST: return "already exists";
#endif
#ifdef EINVAL
    case EINVAL: return "invalid argument";
#endif
#ifdef EIO
    case EIO: return "I/O error";
#endif
#ifdef EMFILE
    case EMFILE: return "too many open files";
#endif
#ifdef ENOENT
    case ENOENT: return "not found";
#endif
#ifdef ENOMEM
    case ENOMEM: return "out of memory";
#endif
#ifdef ENOSPC
    case ENOSPC: return "no space left";
#endif
#ifdef ENOSYS
    case ENOSYS: return "not supported";
#endif
    default: return "unknown error";
    }
}

/* chdir and file viewing use the portable POSIX surface, so both run on the
 * host and on the RP6502. */
void platform_cd(const char *path)
{
    if (chdir(path) < 0)
        printf("cd: %s: %s\n", path, gizmo_errno_name(errno));
}

void platform_cat(const char *path)
{
    static char buf[256];
    unsigned long shown = 0;
    int truncated = 0;
    int n;
    int fd = open(path, O_RDONLY);

    if (fd < 0) {
        printf("cat: %s: %s\n", path, gizmo_errno_name(errno));
        return;
    }
    while (!truncated && (n = read(fd, buf, sizeof buf)) > 0) {
        int i;
        for (i = 0; i < n; ++i) {
            if (shown >= GIZMO_CAT_MAX_BYTES) {
                truncated = 1;
                break;
            }
            gizmo_putbyte((unsigned char)buf[i]);
            ++shown;
        }
    }
    if (n < 0)
        printf("cat: %s: %s\n", path, gizmo_errno_name(errno));
    close(fd);
    putchar('\n');
    if (truncated)
        printf("cat: output truncated at %d bytes\n", GIZMO_CAT_MAX_BYTES);
}

/* Read-only wall-clock date and time, portable between the host and the
 * RP6502 (the platform libc maps time()/localtime() onto the RIA). */
void platform_date(void)
{
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    if (!tm) {
        puts("date: unavailable");
        return;
    }
    printf("%04u-%02u-%02u %02u:%02u:%02u\n",
           (unsigned)(tm->tm_year + 1900),
           (unsigned)(tm->tm_mon + 1),
           (unsigned)tm->tm_mday,
           (unsigned)tm->tm_hour,
           (unsigned)tm->tm_min,
           (unsigned)tm->tm_sec);
}

/* Copy src to dst without overwriting: the destination is created with
 * O_EXCL, which the RP6502 open maps to FatFs FA_CREATE_NEW. Short writes
 * are retried, and a partial destination is removed on failure. */
void platform_copy(const char *src, const char *dst)
{
    static char buf[256];
    int in, out;
    int n;
    int failed = 0;

    in = open(src, O_RDONLY);
    if (in < 0) {
        printf("copy: %s: %s\n", src, gizmo_errno_name(errno));
        return;
    }
    out = open(dst, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (out < 0) {
        printf("copy: %s: %s\n", dst, gizmo_errno_name(errno));
        close(in);
        return;
    }
    while (!failed && (n = read(in, buf, sizeof buf)) > 0) {
        int off = 0;
        while (off < n) {
            int w = write(out, buf + off, n - off);
            if (w <= 0) {
                failed = 1;
                break;
            }
            off += w;
        }
    }
    if (n < 0)
        failed = 1;
    if (close(out) < 0 && !failed)
        failed = 1;
    close(in);
    if (failed) {
        printf("copy: %s -> %s: %s\n", src, dst, gizmo_errno_name(errno));
        unlink(dst);
    } else {
        printf("copy: %s -> %s: copied\n", src, dst);
    }
}

/* Rename without overwriting by default. The underlying RIA rename follows
 * rename(2) and is not atomic when it has to remove an existing name, so
 * Gizmo refuses that case up front. The existence check is a best-effort
 * guard, not a lock. */
void platform_rename(const char *src, const char *dst)
{
    if (platform_path_exists(dst)) {
        printf("rename: %s: already exists\n", dst);
        return;
    }
    if (rename(src, dst) < 0)
        printf("rename: %s -> %s: %s\n", src, dst, gizmo_errno_name(errno));
    else
        printf("rename: %s -> %s: renamed\n", src, dst);
}

/* Delete a file or empty directory. The caller has already asked for
 * confirmation. */
void platform_rm(const char *path)
{
    if (unlink(path) < 0)
        printf("rm: %s: %s\n", path, gizmo_errno_name(errno));
    else
        printf("rm: %s deleted\n", path);
}

#ifdef GIZMO_NATIVE

static void gizmo_puts_visible(const char *s)
{
    while (*s)
        gizmo_putbyte((unsigned char)*s++);
}

void platform_info(void)
{
    long clock = ria_attr_get(RIA_ATTR_PHI2_KHZ);
    long uptime = ria_attr_get(RIA_ATTR_CLK_RUN_S);
    long code_page = ria_attr_get(RIA_ATTR_CODE_PAGE);
    long width = ria_attr_get(RIA_ATTR_RLN_WIDTH);
    long height = ria_attr_get(RIA_ATTR_RLN_HEIGHT);
    long caps = ria_attr_get(RIA_ATTR_RLN_CAPS);

    puts("Platform: RP6502 / 65C02");
    if (clock >= 0) printf("CPU clock: %ld kHz (observed)\n", clock);
    else puts("CPU clock: unavailable");
    if (uptime >= 0) printf("Program runtime: %ld seconds (observed)\n", uptime);
    else puts("Program runtime: unavailable");
    if (code_page >= 0) printf("Code page: %ld (observed)\n", code_page);
    else puts("Code page: unavailable");
    if (width >= 0 && height >= 0)
        printf("Terminal: %ld x %ld (observed)\n", width, height);
    else puts("Terminal: unavailable");
    if (caps >= 0) printf("Caps lock: %s (observed)\n", caps ? "on" : "off");
    puts("Memory: 64 KiB address space + 64 KiB XRAM (specified)");
}

void platform_uptime(void)
{
    long ms = ria_attr_get(RIA_ATTR_CLK_RUN_MS);
    long s = ria_attr_get(RIA_ATTR_CLK_RUN_S);
    if (s < 0) {
        puts("uptime: unavailable");
        return;
    }
    if (ms >= 0)
        printf("uptime: %ld seconds (%ld ms)\n", s, ms);
    else
        printf("uptime: %ld seconds\n", s);
}

void platform_clear(void)
{
    /* VT100 clear-screen and home, interpreted by the RP6502 console. */
    fputs("\x1B[2J\x1B[H", stdout);
    fflush(stdout);
}

void platform_pwd(void)
{
    static char path[256];
    if (f_getcwd(path, sizeof path) < 0)
        printf("pwd: %s\n", gizmo_errno_name(errno));
    else puts(path);
}

void platform_ls(const char *path)
{
    f_stat_t entry;
    unsigned count = 0;
    int fd = f_opendir(path);
    if (fd < 0) {
        printf("ls: %s: %s\n", path, gizmo_errno_name(errno));
        return;
    }
    while (count < GIZMO_LS_MAX_ENTRIES) {
        if (f_readdir(&entry, fd) < 0) {
            printf("ls: %s: %s\n", path, gizmo_errno_name(errno));
            break;
        }
        if (!entry.fname[0]) break;
        if (entry.fattrib & GIZMO_FATTRIB_DIR) {
            fputs("[DIR] ", stdout);
            gizmo_puts_visible(entry.fname);
            putchar('\n');
        } else {
            printf("%lu  ", entry.fsize);
            gizmo_puts_visible(entry.fname);
            putchar('\n');
        }
        ++count;
    }
    if (count == GIZMO_LS_MAX_ENTRIES)
        puts("ls: listing capped at 64 entries.");
    if (f_closedir(fd) < 0)
        printf("ls: %s: %s\n", path, gizmo_errno_name(errno));
}

void platform_stat(const char *path)
{
    f_stat_t st;
    if (f_stat(path, &st) < 0) {
        printf("stat: %s: %s\n", path, gizmo_errno_name(errno));
        return;
    }
    printf("%lu bytes  %s\n", st.fsize,
           (st.fattrib & GIZMO_FATTRIB_DIR) ? "directory" : "file");
    printf("modified %04u-%04u  created %04u-%04u\n",
           st.fdate, st.ftime, st.crdate, st.crtime);
}

void platform_df(const char *path)
{
    unsigned long free_sectors = 0;
    unsigned long total_sectors = 0;
    if (f_getfree(path, &free_sectors, &total_sectors) < 0) {
        printf("df: %s: %s\n", path, gizmo_errno_name(errno));
        return;
    }
    printf("%lu KiB free of %lu KiB (%lu of %lu 512-byte sectors)\n",
           free_sectors / 2, total_sectors / 2, free_sectors, total_sectors);
}

void platform_mkdir(const char *path)
{
    if (f_mkdir(path) < 0)
        printf("mkdir: %s: %s\n", path, gizmo_errno_name(errno));
    else
        printf("mkdir: %s created\n", path);
}

int platform_path_exists(const char *path)
{
    f_stat_t st;
    return f_stat(path, &st) == 0;
}

int platform_listdir(const char *path, gizmo_dirent_t *entries, int max)
{
    f_stat_t entry;
    int fd = f_opendir(path);
    int count = 0;
    if (fd < 0)
        return -1;
    while (count < max) {
        size_t n = 0;
        if (f_readdir(&entry, fd) < 0)
            break;
        if (!entry.fname[0])
            break;
        while (n + 1 < sizeof entries[count].name && entry.fname[n]) {
            entries[count].name[n] = entry.fname[n];
            ++n;
        }
        entries[count].name[n] = '\0';
        entries[count].size = entry.fsize;
        entries[count].isdir = (entry.fattrib & GIZMO_FATTRIB_DIR) != 0;
        ++count;
    }
    f_closedir(fd);
    return count;
}

/* ------------------------------------------------------------------ */
/* Audio and video demonstrations (RP6502 XREG programming model)      */
/* ------------------------------------------------------------------ */

/* The PSG channel block is eight channels of eight bytes, documented in
 * the RP6502 SDK src/core/aud/psg.c.  Gizmo reserves a block in XRAM and
 * writes the channel registers through the RIA XRAM port; the firmware
 * routes writes inside the mapped block to the PSG engine. */
#define GIZMO_PSG_XRAM 0xC000
#define GIZMO_OPL_XRAM 0xC040

struct gizmo_psg_channel {
    uint16_t freq;        /* Hz x 3 */
    uint8_t duty;         /* duty cycle, 0-255 */
    uint8_t vol_attack;   /* high nibble volume, low nibble attack rate */
    uint8_t vol_decay;    /* high nibble sustain, low nibble decay rate */
    uint8_t wave_release; /* high nibble waveform, low nibble release rate */
    uint8_t pan_gate;     /* bits 7-1 pan, bit 0 gate */
    uint8_t unused;
};

/* Waveforms, from psg.c: 0 sine, 1 square, 2 sawtooth, 3 triangle,
 * 4 noise. */
#define GIZMO_PSG_WAVE_SQUARE 1

static void xram_byte(unsigned addr, unsigned char val)
{
    while (RIA.busy & RIA_BUSY_BIT) {}
    RIA.addr0 = addr;
    RIA.rw0 = val;
}

static void xram_word(unsigned addr, unsigned val)
{
    while (RIA.busy & RIA_BUSY_BIT) {}
    RIA.addr0 = addr;
    RIA.step0 = 1;
    RIA.rw0 = val & 0xFF;
    RIA.rw0 = (val >> 8) & 0xFF;
}

void platform_beep(const char *arg)
{
    if (arg && strcmp(arg, "off") == 0) {
        xreg(0, 1, 0, 0xFFFF);
        puts("beep: off");
        return;
    }
    xreg(0, 1, 0, GIZMO_PSG_XRAM);
    xram_word(GIZMO_PSG_XRAM + offsetof(struct gizmo_psg_channel, freq),
              440 * 3);
    xram_byte(GIZMO_PSG_XRAM + offsetof(struct gizmo_psg_channel, duty), 128);
    xram_byte(GIZMO_PSG_XRAM + offsetof(struct gizmo_psg_channel, vol_attack),
              (0 << 4) | 15);
    xram_byte(GIZMO_PSG_XRAM + offsetof(struct gizmo_psg_channel, vol_decay), 0);
    xram_byte(GIZMO_PSG_XRAM + offsetof(struct gizmo_psg_channel, wave_release),
              (GIZMO_PSG_WAVE_SQUARE << 4) | 0);
    xram_byte(GIZMO_PSG_XRAM + offsetof(struct gizmo_psg_channel, pan_gate),
              0x01);
    puts("beep: 440 Hz square (PSG channel 0)");
}

static const char *const video_canvas_names[] = {
    "console", "320x240", "320x180", "640x480",
    "640x360", "320x200", "640x400",
};
#define GIZMO_VIDEO_CANVASES \
    (sizeof video_canvas_names / sizeof video_canvas_names[0])

void platform_video(unsigned code)
{
    if (code >= GIZMO_VIDEO_CANVASES) {
        printf("video: unknown canvas %u\n", code);
        return;
    }
    xreg(1, 0, 0, code);
    printf("video: canvas %s selected\n", video_canvas_names[code]);
}

int platform_run(const char *path)
{
    /* ria_execl queues the program load; it only returns on failure (the
     * RIA starts the new program when this one stops). On success the
     * caller exits the shell. */
    if (ria_execl(path, NULL) < 0) {
        printf("run: %s: %s\n", path, gizmo_errno_name(errno));
        return -1;
    }
    return 0;
}

#else /* GIZMO_NATIVE */

void platform_info(void) { puts("Platform: host test (not RP6502)"); }

void platform_pwd(void) { puts("pwd: native target only"); }

void platform_ls(const char *path) { (void)path; puts("ls: native target only"); }

void platform_uptime(void) { puts("uptime: native target only"); }

void platform_clear(void) { puts("clear: native target only"); }

void platform_beep(const char *arg)
{
    (void)arg;
    puts("beep: native target only");
}

void platform_video(unsigned code)
{
    (void)code;
    puts("video: native target only");
}

int platform_run(const char *path)
{
    (void)path;
    puts("run: native target only");
    return -1;
}

void platform_stat(const char *path)
{
    struct stat st;
    if (stat(path, &st) < 0) {
        printf("stat: %s: %s\n", path, gizmo_errno_name(errno));
        return;
    }
    printf("%lld bytes  %s\n", (long long)st.st_size,
           S_ISDIR(st.st_mode) ? "directory" : "file");
}

void platform_df(const char *path)
{
    struct statvfs vfs;
    unsigned long long total;
    unsigned long long free_bytes;
    if (statvfs(path, &vfs) < 0) {
        printf("df: %s: %s\n", path, gizmo_errno_name(errno));
        return;
    }
    total = (unsigned long long)vfs.f_frsize * vfs.f_blocks;
    free_bytes = (unsigned long long)vfs.f_frsize * vfs.f_bavail;
    printf("%llu KiB free of %llu KiB\n", free_bytes / 1024, total / 1024);
}

void platform_mkdir(const char *path)
{
    if (mkdir(path, 0755) < 0)
        printf("mkdir: %s: %s\n", path, gizmo_errno_name(errno));
    else
        printf("mkdir: %s created\n", path);
}

int platform_path_exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

int platform_listdir(const char *path, gizmo_dirent_t *entries, int max)
{
    DIR *dir = opendir(path);
    struct dirent *de;
    int count = 0;
    if (!dir)
        return -1;
    while (count < max && (de = readdir(dir)) != NULL) {
        size_t n = 0;
        const char *s = de->d_name;
        while (n + 1 < sizeof entries[count].name && s[n]) {
            entries[count].name[n] = s[n];
            ++n;
        }
        entries[count].name[n] = '\0';
        entries[count].size = 0;
        /* d_type is not part of POSIX and may be unavailable or unknown.
         * Query the directory entry instead of relying on an extension. */
        char fullpath[4096];
        struct stat st;
        int len = snprintf(fullpath, sizeof fullpath, "%s/%s", path, de->d_name);
        entries[count].isdir = len >= 0 && (size_t)len < sizeof fullpath &&
                               stat(fullpath, &st) == 0 && S_ISDIR(st.st_mode);
        ++count;
    }
    closedir(dir);
    return count;
}

#endif /* GIZMO_NATIVE */
