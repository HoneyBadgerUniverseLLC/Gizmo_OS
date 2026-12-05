/* Local, explicitly opted-in Wi-Fi profile journal. No encryption claim.
 * Exactly one 256-byte record per reserved flash sector. */
#ifndef GIZMO_NET_PROFILE_H
#define GIZMO_NET_PROFILE_H
#include "net_client_protocol.h"
#define PROFILE_BYTES 256u
typedef struct { uint32_t seq; bool saved; nc_credentials_t credentials; } net_profile_t;
bool profile_encode(uint8_t page[PROFILE_BYTES],const net_profile_t *p);
bool profile_decode(const uint8_t page[PROFILE_BYTES],net_profile_t *p);
bool profile_newer(uint32_t a,uint32_t b);
#endif
