#ifndef GIZMO_NET_CLIENT_PROTOCOL_H
#define GIZMO_NET_CLIENT_PROTOCOL_H
#include <stdbool.h>
#include <stdint.h>
#define NC_STATUS 0x30u
#define NC_JOIN 0x31u
#define NC_LEAVE 0x32u
#define NC_CONNECT 0x33u
#define NC_SEND 0x34u
#define NC_RECV 0x35u
#define NC_CLOSE 0x36u
#define NC_CONNECTED 0x37u
#define NC_CLOCK 0x38u
#define NC_TLS_CONNECT 0x39u
#define NC_CLOCK_REQUIRED 22u
#define NC_TLS_FAILED 23u
#define NC_PENDING 17u
#define NC_OFFLINE 18u
#define NC_FAILED 19u
#define NC_AGAIN 20u
#define NC_EOF 21u
#define NC_CHUNK 128u
typedef struct { char ssid[33],password[64]; } nc_credentials_t;
typedef struct { char host[64]; uint16_t port; } nc_endpoint_t;
bool nc_take_credentials(uint8_t request[256],nc_credentials_t *out);
void nc_wipe(void *p,unsigned n);
bool nc_parse_endpoint(const uint8_t request[256],nc_endpoint_t *out);
#endif
