/* GizmoOS direct-connection link: Wi-Fi association plus the diagnostic
 * protocol server on TCP.
 *
 * Experimental and disabled unless the firmware is built with
 * -DGIZMO_NET_DIAG=ON and a local, git-ignored credentials header is
 * present. Networking is off at boot until association succeeds; a failed
 * Wi-Fi connection never blocks the 65C02 bus, keyboard or storage.
 *
 * The link serves the bounded diagnostic protocol in common/net_diag.h and
 * nothing else: no shell, no file transfer, no remote flash or reset.
 */
#ifndef GIZMO_NET_LINK_H
#define GIZMO_NET_LINK_H

#include "net_diag.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Start association and the listener using the key from the local
 * credentials header. Returns false only for a programming error; a Wi-Fi
 * failure is retried with backoff and reported through the status text. */
bool net_link_init(net_diag_command_fn command, void *command_ctx);

/* Non-blocking service call for the RIA main loop. */
void net_link_task(void);

/* Human-readable link state for the console and the `status` diagnostic. */
const char *net_link_status(void);

/* Dotted IPv4 address once associated, otherwise "0.0.0.0". */
const char *net_link_address(void);

#endif /* GIZMO_NET_LINK_H */
