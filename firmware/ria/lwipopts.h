/* lwIP configuration for the GizmoOS diagnostic link.
 *
 * Bare-metal, poll mode (NO_SYS=1, pico_cyw43_arch_lwip_poll). Features the
 * link does not need are disabled so RAM stays available to the 65C02 bus
 * and USB host. The protocol itself allocates nothing: two static session
 * objects and fixed buffers.
 */
#ifndef GIZMO_LWIPOPTS_H
#define GIZMO_LWIPOPTS_H

#define NO_SYS 1
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#define LWIP_NETIF_API 0

#define MEM_LIBC_MALLOC 0
#define MEMP_MEM_MALLOC 0
#define MEM_ALIGNMENT 4
#define MEM_SIZE 4096
#define MEMP_NUM_PBUF 16
#define MEMP_NUM_TCP_PCB 4
#define MEMP_NUM_TCP_PCB_LISTEN 2
#define MEMP_NUM_TCP_SEG 24
#define PBUF_POOL_SIZE 16
#define PBUF_POOL_BUFSIZE 1600

#define LWIP_ARP 1
#define LWIP_ETHERNET 1
#define LWIP_IPV4 1
#define LWIP_IPV6 0
#define LWIP_ICMP 1
#define LWIP_RAW 0
#define LWIP_UDP 1 /* DHCP needs UDP */
#define LWIP_TCP 1
#define LWIP_DHCP 1
#ifdef GIZMO_NET_CLIENT
#define LWIP_DNS 1
#else
#define LWIP_DNS 0
#endif
#define LWIP_AUTOIP 0
#define LWIP_ALTCP 0
#define LWIP_ALTCP_TLS 0
#define LWIP_TCP_KEEPALIVE 1

#define TCP_MSS 1460
#ifdef GIZMO_NET_CLIENT
#define TCP_WND 2048
#else
#define TCP_WND (4 * TCP_MSS)
#endif
#define TCP_SND_BUF (4 * TCP_MSS)
#define TCP_SND_QUEUELEN ((4 * TCP_SND_BUF) / TCP_MSS)
#define TCP_OVERSIZE TCP_MSS
#define LWIP_NETIF_TX_SINGLE_PBUF 1

#define LWIP_NETIF_STATUS_CALLBACK 1
#define LWIP_NETIF_LINK_CALLBACK 1
#define LWIP_NETIF_HOSTNAME 1
#define DHCP_DOES_ARP_CHECK 0

#define LWIP_STATS 0
#define LWIP_DEBUG 0

#endif /* GIZMO_LWIPOPTS_H */
