#ifndef GIZMO_NET_CLIENT_H
#define GIZMO_NET_CLIENT_H
#include <stdint.h>
#include <stdbool.h>
bool net_client_wifi_up(void);
uint8_t net_client_service(uint8_t *xram,uint8_t command);
void net_client_poll(void);
#ifdef GIZMO_NET_PERSIST
void net_client_autostart(void);
#endif
#endif
