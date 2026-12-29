/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Clean lwIP 2.2.1 (NO_SYS=1) netif adapter and DHCP / DNS / ICMP / TCP-HTTP
 * helpers over udrv_net (zero libc).
 */
#include <stddef.h>
#include <stdint.h>

#include "udrv_lwip.h"

#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/etharp.h"
#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/raw.h"
#include "lwip/tcp.h"
#include "lwip/pbuf.h"
#include "lwip/timeouts.h"
#include "lwip/inet_chksum.h"
#include "lwip/ip_addr.h"
#include "lwip/prot/icmp.h"
#include "lwip/prot/ip4.h"
#include "netif/ethernet.h"

extern void  *memcpy(void *dst, const void *src, size_t n);
extern void  *memset(void *dst, int c, size_t n);
extern int    memcmp(const void *a, const void *b, size_t n);
extern size_t strlen(const char *s);

static int g_lwip_inited = 0;

static uint32_t ip4_to_host_u32(const ip4_addr_t *addr)
{
    if (!addr) {
        return 0;
    }
    return ((uint32_t)ip4_addr1(addr) << 24) |
           ((uint32_t)ip4_addr2(addr) << 16) |
           ((uint32_t)ip4_addr3(addr) << 8)  |
           ((uint32_t)ip4_addr4(addr));
}

static void host_u32_to_ip_addr(uint32_t ip_host, ip_addr_t *out)
{
    IP_ADDR4(out,
             (u8_t)((ip_host >> 24) & 0xFFu),
             (u8_t)((ip_host >> 16) & 0xFFu),
             (u8_t)((ip_host >> 8)  & 0xFFu),
             (u8_t)(ip_host & 0xFFu));
}

/* ---- lwIP netif callbacks ---- */

static err_t udrv_netif_linkoutput(struct netif *netif, struct pbuf *p)
{
    struct udrv_lwip *st = (struct udrv_lwip *)netif->state;
    if (!st || !p || p->tot_len == 0 || p->tot_len > sizeof(st->tx_buf)) {
        return ERR_BUF;
    }

    u16_t copied = pbuf_copy_partial(p, st->tx_buf, p->tot_len, 0);
    if (copied != p->tot_len) {
        return ERR_BUF;
    }

    size_t total = (size_t)copied;
    if (total < 60u) {
        memset(st->tx_buf + total, 0, 60u - total);
        total = 60u;
    }

    return udrv_net_send_raw(st->dev, st->tx_buf, total) ? ERR_OK : ERR_IF;
}

static err_t udrv_netif_init(struct netif *netif)
{
    struct udrv_lwip *st = (struct udrv_lwip *)netif->state;
    netif->name[0] = 'u';
    netif->name[1] = 'd';
    netif->output = etharp_output;
    netif->linkoutput = udrv_netif_linkoutput;
    netif->mtu = 1500;
    netif->hwaddr_len = ETH_HWADDR_LEN;
    udrv_net_mac(st->dev, netif->hwaddr);
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_LINK_UP;
    return ERR_OK;
}

int udrv_lwip_init(struct udrv_lwip *st, EFI_BOOT_SERVICES *bs, struct udrv_net *dev)
{
    if (!st || !bs || !dev) {
        return -1;
    }
    memset(st, 0, sizeof(*st));
    st->bs = bs;
    st->dev = dev;

    udrv_lwip_set_clock_dev(dev);

    if (!g_lwip_inited) {
        lwip_init();
        g_lwip_inited = 1;
    }

    ip4_addr_t zero_ip;
    ip4_addr_set_zero(&zero_ip);

    if (!netif_add(&st->netif, &zero_ip, &zero_ip, &zero_ip,
                   st, udrv_netif_init, ethernet_input)) {
        return -2;
    }
    netif_set_default(&st->netif);
    netif_set_up(&st->netif);
    netif_set_link_up(&st->netif);
    return 0;
}

int udrv_lwip_poll(struct udrv_lwip *st)
{
    int rx_frames = 0;

    for (int i = 0; i < 64; ++i) {
        size_t n = udrv_net_recv_raw(st->dev, st->rx_buf, sizeof(st->rx_buf));
        if (n == 0) {
            break;
        }
        rx_frames++;
        if (n > 0xFFFFu) {
            continue;
        }

        struct pbuf *p = pbuf_alloc(PBUF_RAW, (u16_t)n, PBUF_POOL);
        if (!p) {
            continue;
        }
        if (pbuf_take(p, st->rx_buf, (u16_t)n) != ERR_OK) {
            pbuf_free(p);
            continue;
        }
        if (st->netif.input(p, &st->netif) != ERR_OK) {
            pbuf_free(p);
        }
    }

    sys_check_timeouts();
    return rx_frames;
}

uint32_t udrv_lwip_local_ip(const struct udrv_lwip *st)
{
    return ip4_to_host_u32(netif_ip4_addr(&st->netif));
}

uint32_t udrv_lwip_netmask(const struct udrv_lwip *st)
{
    return ip4_to_host_u32(netif_ip4_netmask(&st->netif));
}

uint32_t udrv_lwip_gateway_ip(const struct udrv_lwip *st)
{
    return ip4_to_host_u32(netif_ip4_gw(&st->netif));
}

uint32_t udrv_lwip_dns_ip(const struct udrv_lwip *st)
{
    (void)st;
    const ip_addr_t *srv = dns_getserver(0);
    if (!srv || ip_addr_isany(srv)) {
        return 0;
    }
    return ip4_to_host_u32(ip_2_ip4(srv));
}

void udrv_lwip_set_dns(uint32_t dns_ip_host)
{
    ip_addr_t srv;
    host_u32_to_ip_addr(dns_ip_host, &srv);
    dns_setserver(0, &srv);
}

/* ---- DHCPv4 (lwIP dhcp_start + dhcp_supplied_address) ---- */

int udrv_lwip_dhcp(struct udrv_lwip *st, uint64_t timeout_ms)
{
    if (!st) {
        return -1;
    }
    if (dhcp_start(&st->netif) != ERR_OK) {
        return -2;
    }

    uint64_t deadline = udrv_net_now_ms(st->dev) + timeout_ms;
    while (udrv_net_now_ms(st->dev) < deadline) {
        int rx = udrv_lwip_poll(st);
        if (dhcp_supplied_address(&st->netif)) {
            return 0;
        }
        if (rx == 0) {
            st->bs->Stall(1000);
        }
    }
    return -3;
}

/* ---- DNS (lwIP dns_gethostbyname) ---- */

struct dns_wait_ctx {
    uint32_t  seq;
    int       done;
    int       ok;
    ip_addr_t addr;
};

static struct dns_wait_ctx g_dns_ctx;

static void dns_found_cb(const char *name, const ip_addr_t *ipaddr, void *arg)
{
    (void)name;
    uint32_t expected_seq = (uint32_t)(uintptr_t)arg;
    if (expected_seq != g_dns_ctx.seq) {
        return;
    }
    if (ipaddr && !ip_addr_isany(ipaddr)) {
        g_dns_ctx.addr = *ipaddr;
        g_dns_ctx.ok = 1;
    } else {
        g_dns_ctx.ok = 0;
    }
    g_dns_ctx.done = 1;
}

int udrv_lwip_dns_resolve(struct udrv_lwip *st, const char *hostname,
                          uint32_t *out_ip, uint64_t timeout_ms)
{
    if (!st || !hostname || !out_ip) {
        return -1;
    }

    g_dns_ctx.seq++;
    g_dns_ctx.done = 0;
    g_dns_ctx.ok = 0;
    ip_addr_set_zero(&g_dns_ctx.addr);

    ip_addr_t immediate_addr;
    ip_addr_set_zero(&immediate_addr);

    err_t rc = dns_gethostbyname(hostname, &immediate_addr, dns_found_cb,
                                 (void *)(uintptr_t)g_dns_ctx.seq);
    if (rc == ERR_OK) {
        *out_ip = ip4_to_host_u32(ip_2_ip4(&immediate_addr));
        return 0;
    }
    if (rc != ERR_INPROGRESS) {
        return -2;
    }

    uint64_t deadline = udrv_net_now_ms(st->dev) + timeout_ms;
    while (udrv_net_now_ms(st->dev) < deadline) {
        int rx = udrv_lwip_poll(st);
        if (g_dns_ctx.done) {
            if (g_dns_ctx.ok) {
                *out_ip = ip4_to_host_u32(ip_2_ip4(&g_dns_ctx.addr));
                return 0;
            }
            return -3;
        }
        if (rx == 0) {
            st->bs->Stall(1000);
        }
    }

    /* Invalidate callback token on timeout */
    g_dns_ctx.seq++;
    return -4;
}

/* ---- ICMPv4 Ping (lwIP raw_pcb) ---- */

struct ping_ctx {
    uint16_t       ident;
    uint16_t       seq;
    const uint8_t *payload;
    size_t         payload_len;
    int            got_reply;
};

static u8_t ping_recv_cb(void *arg, struct raw_pcb *pcb, struct pbuf *p,
                         const ip_addr_t *addr)
{
    (void)pcb;
    (void)addr;
    struct ping_ctx *ctx = (struct ping_ctx *)arg;
    if (!ctx || !p || p->tot_len < IP_HLEN + sizeof(struct icmp_echo_hdr)) {
        return 0;
    }

    u8_t ver_ihl = 0;
    pbuf_copy_partial(p, &ver_ihl, 1, 0);
    u16_t ip_hlen = (u16_t)((ver_ihl & 0x0Fu) * 4u);
    if (ip_hlen < IP_HLEN || p->tot_len < (u16_t)(ip_hlen + sizeof(struct icmp_echo_hdr))) {
        return 0;
    }

    struct icmp_echo_hdr iecho;
    pbuf_copy_partial(p, &iecho, sizeof(iecho), ip_hlen);

    if (iecho.type != ICMP_ER || iecho.code != 0 ||
        iecho.id != lwip_htons(ctx->ident) ||
        iecho.seqno != lwip_htons(ctx->seq)) {
        return 0;
    }

    if (ctx->payload_len > 0 && ctx->payload_len <= 128u) {
        u16_t data_off = (u16_t)(ip_hlen + sizeof(struct icmp_echo_hdr));
        if (p->tot_len < (u16_t)(data_off + ctx->payload_len)) {
            return 0;
        }
        uint8_t rx_payload[128];
        pbuf_copy_partial(p, rx_payload, (u16_t)ctx->payload_len, data_off);
        if (memcmp(rx_payload, ctx->payload, ctx->payload_len) != 0) {
            return 0;
        }
    }

    ctx->got_reply = 1;
    pbuf_free(p);
    return 1;
}

static int ping_send_once(struct raw_pcb *pcb, const ip_addr_t *dst_addr,
                          uint16_t ident, uint16_t seq,
                          const uint8_t *payload, size_t payload_len)
{
    size_t ping_size = sizeof(struct icmp_echo_hdr) + payload_len;
    struct pbuf *p = pbuf_alloc(PBUF_IP, (u16_t)ping_size, PBUF_RAM);
    if (!p) {
        return -1;
    }
    if (p->len < ping_size) {
        pbuf_free(p);
        return -2;
    }

    struct icmp_echo_hdr *iecho = (struct icmp_echo_hdr *)p->payload;
    ICMPH_TYPE_SET(iecho, ICMP_ECHO);
    ICMPH_CODE_SET(iecho, 0);
    iecho->chksum = 0;
    iecho->id = lwip_htons(ident);
    iecho->seqno = lwip_htons(seq);
    if (payload_len > 0) {
        memcpy((uint8_t *)p->payload + sizeof(struct icmp_echo_hdr), payload, payload_len);
    }
    iecho->chksum = inet_chksum(iecho, (u16_t)ping_size);

    err_t rc = raw_sendto(pcb, p, dst_addr);
    pbuf_free(p);
    return (rc == ERR_OK) ? 0 : -3;
}

int udrv_lwip_icmp_ping(struct udrv_lwip *st, uint32_t dst_ip_host,
                        uint16_t ident, uint16_t seq,
                        const uint8_t *payload, size_t payload_len,
                        uint64_t timeout_ms)
{
    if (!st || payload_len > 128u) {
        return -1;
    }

    struct raw_pcb *pcb = raw_new(IP_PROTO_ICMP);
    if (!pcb) {
        return -2;
    }

    struct ping_ctx ctx;
    ctx.ident = ident;
    ctx.seq = seq;
    ctx.payload = payload;
    ctx.payload_len = payload_len;
    ctx.got_reply = 0;

    raw_recv(pcb, ping_recv_cb, &ctx);
    raw_bind(pcb, IP_ADDR_ANY);

    ip_addr_t dst_addr;
    host_u32_to_ip_addr(dst_ip_host, &dst_addr);

    uint64_t start = udrv_net_now_ms(st->dev);
    uint64_t deadline = start + timeout_ms;
    uint64_t next_tx = start;

    while (udrv_net_now_ms(st->dev) < deadline) {
        uint64_t now = udrv_net_now_ms(st->dev);
        if (now >= next_tx) {
            (void)ping_send_once(pcb, &dst_addr, ident, seq, payload, payload_len);
            next_tx = now + 800ULL;
        }

        int rx = udrv_lwip_poll(st);
        if (ctx.got_reply) {
            raw_remove(pcb);
            return 0;
        }
        if (rx == 0) {
            st->bs->Stall(1000);
        }
    }

    raw_remove(pcb);
    return -3;
}

/* ---- TCP/HTTP GET (lwIP tcp_pcb) ---- */

struct http_ctx {
    struct tcp_pcb *pcb;
    const char     *host_hdr;
    const char     *path;
    uint8_t        *out_buf;
    size_t          out_cap;
    size_t          out_len;
    int             has_expected_len;
    size_t          expected_total;
    int             done;
    int             failed;
    err_t           err;
};

static char ascii_lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static int http_parse_content_length(const uint8_t *buf, size_t len,
                                     size_t *out_hdr_end, size_t *out_clen)
{
    static const char key[] = "content-length:";
    const size_t key_len = sizeof(key) - 1u;

    size_t hdr_end = 0;
    for (size_t i = 0; i + 4u <= len; ++i) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' &&
            buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            hdr_end = i + 4u;
            break;
        }
    }
    if (hdr_end == 0) {
        return 0;
    }

    size_t pos = 0;
    while (pos < hdr_end) {
        size_t line_end = pos;
        while (line_end + 1u < hdr_end &&
               !(buf[line_end] == '\r' && buf[line_end + 1] == '\n')) {
            line_end++;
        }
        if (line_end - pos >= key_len) {
            int match = 1;
            for (size_t j = 0; j < key_len; ++j) {
                if (ascii_lower((char)buf[pos + j]) != key[j]) {
                    match = 0;
                    break;
                }
            }
            if (match) {
                size_t p = pos + key_len;
                while (p < line_end && (buf[p] == ' ' || buf[p] == '\t')) {
                    p++;
                }
                size_t val = 0;
                int digits = 0;
                while (p < line_end && buf[p] >= '0' && buf[p] <= '9') {
                    val = val * 10u + (size_t)(buf[p] - '0');
                    digits = 1;
                    p++;
                }
                if (digits) {
                    *out_hdr_end = hdr_end;
                    *out_clen = val;
                    return 1;
                }
            }
        }
        pos = line_end + 2u;
    }
    return 0;
}

static size_t append_str(char *dst, size_t cap, size_t pos, const char *s)
{
    while (*s != '\0' && pos < cap) {
        dst[pos++] = *s++;
    }
    return pos;
}

static err_t http_connected_cb(void *arg, struct tcp_pcb *tpcb, err_t err)
{
    struct http_ctx *ctx = (struct http_ctx *)arg;
    if (!ctx) {
        return ERR_OK;
    }
    if (err != ERR_OK) {
        ctx->failed = 1;
        ctx->err = err;
        return err;
    }

    char req[512];
    size_t n = 0;
    n = append_str(req, sizeof(req), n, "GET ");
    n = append_str(req, sizeof(req), n, ctx->path);
    n = append_str(req, sizeof(req), n, " HTTP/1.0\r\nHost: ");
    n = append_str(req, sizeof(req), n, ctx->host_hdr);
    n = append_str(req, sizeof(req), n, "\r\nConnection: close\r\n\r\n");

    err_t wrc = tcp_write(tpcb, req, (u16_t)n, TCP_WRITE_FLAG_COPY);
    if (wrc != ERR_OK) {
        ctx->failed = 1;
        ctx->err = wrc;
        return wrc;
    }
    (void)tcp_output(tpcb);
    return ERR_OK;
}

static err_t http_recv_cb(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    struct http_ctx *ctx = (struct http_ctx *)arg;
    if (!ctx) {
        if (p) {
            pbuf_free(p);
        }
        return ERR_OK;
    }

    if (err != ERR_OK) {
        if (p) {
            pbuf_free(p);
        }
        ctx->failed = 1;
        ctx->err = err;
        return err;
    }

    if (p == NULL) {
        /* Remote peer closed connection (FIN received) */
        ctx->done = 1;
        tcp_arg(tpcb, NULL);
        tcp_recv(tpcb, NULL);
        tcp_err(tpcb, NULL);
        ctx->pcb = NULL;
        (void)tcp_close(tpcb);
        return ERR_OK;
    }

    u16_t tot = p->tot_len;
    if (ctx->out_len < ctx->out_cap) {
        size_t avail = ctx->out_cap - ctx->out_len;
        u16_t copy_n = (tot > avail) ? (u16_t)avail : tot;
        if (copy_n > 0) {
            pbuf_copy_partial(p, ctx->out_buf + ctx->out_len, copy_n, 0);
            ctx->out_len += copy_n;
        }
    }

    tcp_recved(tpcb, tot);
    pbuf_free(p);

    if (!ctx->has_expected_len && ctx->out_len >= 16u) {
        size_t hdr_end = 0, clen = 0;
        if (http_parse_content_length(ctx->out_buf, ctx->out_len, &hdr_end, &clen)) {
            ctx->has_expected_len = 1;
            ctx->expected_total = hdr_end + clen;
        }
    }

    if (ctx->has_expected_len && ctx->out_len >= ctx->expected_total) {
        /* Full Content-Length body received: close connection gracefully */
        ctx->done = 1;
        tcp_arg(tpcb, NULL);
        tcp_recv(tpcb, NULL);
        tcp_err(tpcb, NULL);
        ctx->pcb = NULL;
        (void)tcp_close(tpcb);
    }

    return ERR_OK;
}

static void http_err_cb(void *arg, err_t err)
{
    struct http_ctx *ctx = (struct http_ctx *)arg;
    if (!ctx) {
        return;
    }
    /* lwIP has already freed the PCB before invoking tcp_err callback */
    ctx->pcb = NULL;
    ctx->err = err;
    if (!ctx->done) {
        ctx->failed = 1;
    }
}

int udrv_lwip_http_get(struct udrv_lwip *st,
                       uint32_t dst_ip_host, uint16_t dst_port,
                       const char *host_hdr, const char *path,
                       uint8_t *out_buf, size_t out_cap, size_t *out_len,
                       uint64_t timeout_ms)
{
    if (!st || !host_hdr || !path || !out_buf || !out_len) {
        return -1;
    }
    *out_len = 0;

    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
    if (!pcb) {
        return -2;
    }

    struct http_ctx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.pcb = pcb;
    ctx.host_hdr = host_hdr;
    ctx.path = path;
    ctx.out_buf = out_buf;
    ctx.out_cap = out_cap;

    tcp_arg(pcb, &ctx);
    tcp_err(pcb, http_err_cb);
    tcp_recv(pcb, http_recv_cb);

    ip_addr_t dst_addr;
    host_u32_to_ip_addr(dst_ip_host, &dst_addr);

    err_t crc = tcp_connect(pcb, &dst_addr, dst_port, http_connected_cb);
    if (crc != ERR_OK) {
        tcp_arg(pcb, NULL);
        tcp_err(pcb, NULL);
        tcp_recv(pcb, NULL);
        tcp_abort(pcb);
        return -3;
    }

    uint64_t deadline = udrv_net_now_ms(st->dev) + timeout_ms;
    while (udrv_net_now_ms(st->dev) < deadline) {
        int rx = udrv_lwip_poll(st);
        if (ctx.done) {
            /* Flush final FIN/ACK briefly */
            uint64_t flush_end = udrv_net_now_ms(st->dev) + 30ULL;
            while (udrv_net_now_ms(st->dev) < flush_end) {
                if (udrv_lwip_poll(st) == 0) {
                    st->bs->Stall(1000);
                }
            }
            *out_len = ctx.out_len;
            return 0;
        }
        if (ctx.failed) {
            break;
        }
        if (rx == 0) {
            st->bs->Stall(1000);
        }
    }

    if (ctx.pcb) {
        tcp_arg(ctx.pcb, NULL);
        tcp_err(ctx.pcb, NULL);
        tcp_recv(ctx.pcb, NULL);
        tcp_abort(ctx.pcb);
        ctx.pcb = NULL;
    }
    *out_len = ctx.out_len;
    return ctx.failed ? -4 : -5;
}

const uint8_t *udrv_lwip_http_find_body(const uint8_t *resp, size_t resp_len,
                                        size_t *body_len)
{
    if (!resp || resp_len < 4u) {
        return NULL;
    }
    for (size_t i = 0; i + 4u <= resp_len; ++i) {
        if (resp[i] == '\r' && resp[i + 1] == '\n' &&
            resp[i + 2] == '\r' && resp[i + 3] == '\n') {
            if (body_len) {
                *body_len = resp_len - (i + 4u);
            }
            return resp + i + 4u;
        }
    }
    return NULL;
}
