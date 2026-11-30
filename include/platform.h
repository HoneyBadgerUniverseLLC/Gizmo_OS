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
#endif
