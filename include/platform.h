#ifndef GIZMO_PLATFORM_H
#define GIZMO_PLATFORM_H
void platform_info(void);
void platform_pwd(void);
void platform_ls(const char *path);
void platform_cd(const char *path);
void platform_stat(const char *path);
void platform_cat(const char *path);
void platform_df(const char *path);
void platform_uptime(void);
void platform_clear(void);
void platform_date(void);
void platform_mkdir(const char *path);
void platform_copy(const char *src, const char *dst);
void platform_rename(const char *src, const char *dst);
void platform_rm(const char *path);
int platform_path_exists(const char *path);

/* A bounded directory entry for the interactive browser. */
typedef struct {
    char name[40];
    unsigned long size;
    unsigned char isdir;
} gizmo_dirent_t;

/* Fill entries with up to max entries from path; returns the count, or -1
 * on error. Names longer than the buffer are truncated. */
int platform_listdir(const char *path, gizmo_dirent_t *entries, int max);

/* Native demonstrations: a PSG tone and a VGA canvas switch. */
void platform_beep(const char *arg);
void platform_video(unsigned code);
/* Replace the running program with another RP6502 ROM. Returns 0 when the
 * exec is queued (the shell should then exit), -1 on failure. */
int platform_run(const char *path);
#endif
