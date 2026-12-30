/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Clean lwIP 2.2.1 (NO_SYS=1) adapter and client helpers over udrv_net.
 */
#ifndef UDRV_LWIP_H
#define UDRV_LWIP_H

#include <stddef.h>
#include <stdint.h>

#include "uefi_drivers.h"
#include "lwip/netif.h"

#define UDRV_IP4(a, b, c, d) \
    (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

struct udrv_lwip {
    EFI_BOOT_SERVICES *bs;
    struct udrv_net   *dev;
    struct netif       netif;
    uint8_t            rx_buf[2048];
    uint8_t            tx_buf[2048];
};

/* Set the active device used by lwIP's sys_now(). */
void udrv_lwip_set_clock_dev(const struct udrv_net *dev);

/* Initialize lwIP and bring up a struct netif backed by dev. */
int udrv_lwip_init(struct udrv_lwip *st, EFI_BOOT_SERVICES *bs, struct udrv_net *dev);

/* Drain RX frames from udrv_net into netif->input and advance lwIP timers.
 * Returns the number of Ethernet frames processed. */
int udrv_lwip_poll(struct udrv_lwip *st);

/* Query active IPv4 configuration in host byte order (UDRV_IP4 format). */
uint32_t udrv_lwip_local_ip(const struct udrv_lwip *st);
uint32_t udrv_lwip_netmask(const struct udrv_lwip *st);
uint32_t udrv_lwip_gateway_ip(const struct udrv_lwip *st);
uint32_t udrv_lwip_dns_ip(const struct udrv_lwip *st);
void     udrv_lwip_set_dns(uint32_t dns_ip_host);

/* Run lwIP's DHCPv4 client (dhcp_start + dhcp_supplied_address). Returns 0 on success. */
int udrv_lwip_dhcp(struct udrv_lwip *st, uint64_t timeout_ms);

/* Resolve a hostname via lwIP's dns_gethostbyname(). Returns 0 and sets *out_ip (host order). */
int udrv_lwip_dns_resolve(struct udrv_lwip *st, const char *hostname,
                          uint32_t *out_ip, uint64_t timeout_ms);

/* Send an ICMPv4 Echo Request via lwIP's raw_pcb and wait for matching Echo Reply. */
int udrv_lwip_icmp_ping(struct udrv_lwip *st, uint32_t dst_ip_host,
                        uint16_t ident, uint16_t seq,
                        const uint8_t *payload, size_t payload_len,
                        uint64_t timeout_ms);

/* Perform an HTTP/1.0 GET over lwIP's tcp_pcb. Writes full response into out_buf. */
int udrv_lwip_http_get(struct udrv_lwip *st,
                       uint32_t dst_ip_host, uint16_t dst_port,
                       const char *host_hdr, const char *path,
                       uint8_t *out_buf, size_t out_cap, size_t *out_len,
                       uint64_t timeout_ms);

/* Locate HTTP body right after "\r\n\r\n". Returns pointer or NULL if not found. */
const uint8_t *udrv_lwip_http_find_body(const uint8_t *resp, size_t resp_len,
                                        size_t *body_len);

/* Deterministic streaming TX data generator callback. */
typedef void (*udrv_lwip_tx_gen_fn)(size_t offset, uint8_t *buf, size_t len, void *ctx);

/* Full-duplex streaming TCP RW transfer (supports multi-MiB without big RAM buffers).
 * Concurrently writes `tx_len` bytes from `tx_gen` and reads `rx_expected` bytes
 * into a streaming SHA-256 hash (`out_rx_sha256_hex`). Returns 0 on exact match. */
int udrv_lwip_tcp_stream_rw(struct udrv_lwip *st,
                            uint32_t dst_ip_host, uint16_t dst_port,
                            size_t tx_len, udrv_lwip_tx_gen_fn tx_gen, void *tx_ctx,
                            size_t rx_expected,
                            char out_rx_sha256_hex[65],
                            size_t *out_tx_done, size_t *out_rx_done,
                            uint64_t timeout_ms);

#endif /* UDRV_LWIP_H */
