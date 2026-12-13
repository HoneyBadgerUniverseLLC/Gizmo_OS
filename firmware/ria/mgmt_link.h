#ifndef GIZMO_MGMT_LINK_H
#define GIZMO_MGMT_LINK_H
#include "net_diag.h"
void mgmt_link_init(net_diag_command_fn, void *);
void mgmt_link_poll(bool wifi_up);
#endif
