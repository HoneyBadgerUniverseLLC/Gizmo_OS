#ifndef GIZMO_PROFILE_FLASH_H
#define GIZMO_PROFILE_FLASH_H
#include "net_profile.h"
typedef enum { PROFILE_NONE,PROFILE_SAVED,PROFILE_BLOCKED } profile_state_t;
profile_state_t profile_flash_load(net_profile_t *p);
bool profile_flash_save(const nc_credentials_t *c);
bool profile_flash_forget(void);
#endif
