/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Freestanding NO_SYS=1 lwIP 2.2.1 configuration for UEFI C examples (zero libc).
 */
#ifndef UDRV_LWIPOPTS_H
#define UDRV_LWIPOPTS_H

/* Bare-metal / single-threaded polling mode (no OS, no sockets, no netconn) */
#define NO_SYS                          1
#define LWIP_NETCONN                    0
#define LWIP_SOCKET                     0
#define SYS_LIGHTWEIGHT_PROT            0

/* Protocol enablement */
#define LWIP_IPV4                       1
#define LWIP_IPV6                       0
#define LWIP_ARP                        1
#define LWIP_ETHERNET                   1
#define LWIP_ICMP                       1
#define LWIP_RAW                        1
#define LWIP_UDP                        1
#define LWIP_TCP                        1
#define LWIP_DHCP                       1
#define LWIP_DNS                        1
#define LWIP_IGMP                       0
#define LWIP_AUTOIP                     0
#define LWIP_ACD                        0
#define LWIP_DHCP_DOES_ACD_CHECK        0
#define LWIP_DHCP_MAX_DNS_SERVERS       2
#define LWIP_HAVE_LOOPIF                0

/* Memory configuration (internal static heap & pools, zero libc malloc) */
#define MEM_LIBC_MALLOC                 0
#define MEMP_MEM_MALLOC                 0
#define MEM_ALIGNMENT                   8
#define MEM_SIZE                        (128 * 1024)
#define PBUF_POOL_SIZE                  128

/* TCP tuning */
#define TCP_MSS                         1460
#define TCP_WND                         (32 * 1024)
#define TCP_SND_BUF                     (16 * TCP_MSS)
#define TCP_SND_QUEUELEN                (4 * (TCP_SND_BUF / TCP_MSS))
#define MEMP_NUM_TCP_SEG                64
#define MEMP_NUM_TCP_PCB                8
#define MEMP_NUM_UDP_PCB                8
#define MEMP_NUM_RAW_PCB                4

/* Checksums, stats, debug */
#define LWIP_CHECKSUM_ON_COPY           0
#define LWIP_STATS                      0
#define LWIP_DEBUG                      0

#endif /* UDRV_LWIPOPTS_H */
