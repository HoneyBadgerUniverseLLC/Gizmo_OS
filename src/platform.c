#include <stdio.h>
#include <errno.h>
#include "platform.h"

#ifdef GIZMO_NATIVE
#include <rp6502.h>

/* f_stat_t.fattrib directory bit, documented by the RP6502 SDK in
 * src/osal/dir.h as "RDO 0x01 HID 0x02 SYS 0x04 DIR 0x10 ARC 0x20". */
#define GIZMO_FATTRIB_DIR 0x10
/* Upper bound on entries printed by one listing, to keep the output bounded. */
#define GIZMO_LS_MAX_ENTRIES 64

void platform_info(void)
{
    long clock = ria_attr_get(RIA_ATTR_PHI2_KHZ);
    long uptime = ria_attr_get(RIA_ATTR_CLK_RUN_S);
    puts("Platform: RP6502 / 65C02");
    puts("Memory: 64 KiB address space + 64 KiB XRAM");
    if (clock >= 0) printf("CPU clock: %ld kHz\n", clock);
    else puts("CPU clock: unavailable");
    if (uptime >= 0) printf("Program runtime: %ld seconds\n", uptime);
    else puts("Program runtime: unavailable");
}

void platform_pwd(void)
{
    static char path[256];
    if (f_getcwd(path, sizeof path) < 0)
        printf("pwd: error %d\n", errno);
    else puts(path);
}

void platform_ls(const char *path)
{
    static f_stat_t entry;
    unsigned count = 0;
    int fd = f_opendir(path);
    if (fd < 0) {
        printf("ls: error %d\n", errno);
        return;
    }
    while (count < GIZMO_LS_MAX_ENTRIES) {
        if (f_readdir(&entry, fd) < 0) {
            printf("ls: read error %d\n", errno);
            break;
        }
        if (!entry.fname[0]) break;
        if (entry.fattrib & GIZMO_FATTRIB_DIR)
            printf("[DIR] %s\n", entry.fname);
        else
            printf("%lu  %s\n", entry.fsize, entry.fname);
        ++count;
    }
    if (count == GIZMO_LS_MAX_ENTRIES) puts("Listing capped at 64 entries.");
    if (f_closedir(fd) < 0) printf("ls: close error %d\n", errno);
}
#else
void platform_info(void) { puts("Platform: host test (not RP6502)"); }
void platform_pwd(void) { puts("pwd: native target only"); }
void platform_ls(const char *path) { (void)path; puts("ls: native target only"); }
#endif
