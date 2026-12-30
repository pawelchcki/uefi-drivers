/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Freestanding lwIP 2.2.1 (NO_SYS=1) netif adapter and DHCP/DNS/ICMP/HTTP helpers.
 */
#include "udrv_lwip.h"
#include "sha256.h"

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

static int g_lwip_inited = 0;

static uint32_t ip4_to_u32(const ip4_addr_t *a)
{
    if (!a) return 0;
    return ((uint32_t)ip4_addr1(a) << 24) | ((uint32_t)ip4_addr2(a) << 16) |
           ((uint32_t)ip4_addr3(a) << 8)  | (uint32_t)ip4_addr4(a);
}

static void u32_to_ip_addr(uint32_t ip, ip_addr_t *out)
{
    IP_ADDR4(out, (u8_t)(ip >> 24), (u8_t)(ip >> 16), (u8_t)(ip >> 8), (u8_t)ip);
}

static void lwip_poll_step(struct udrv_lwip *st)
{
    if (udrv_lwip_poll(st) == 0) {
        st->bs->Stall(1000);
    }
}

/* ---- lwIP netif callbacks ---- */

static err_t udrv_netif_linkoutput(struct netif *netif, struct pbuf *p)
{
    struct udrv_lwip *st = (struct udrv_lwip *)netif->state;
    if (!st || !p || p->tot_len == 0 || p->tot_len > sizeof(st->tx_buf)) return ERR_BUF;
    if (pbuf_copy_partial(p, st->tx_buf, p->tot_len, 0) != p->tot_len) return ERR_BUF;

    size_t total = p->tot_len;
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
    if (!st || !bs || !dev) return -1;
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
        if (n == 0) break;
        rx_frames++;
        if (n > 0xFFFFu) continue;

        struct pbuf *p = pbuf_alloc(PBUF_RAW, (u16_t)n, PBUF_POOL);
        if (!p) continue;
        if (pbuf_take(p, st->rx_buf, (u16_t)n) != ERR_OK ||
            st->netif.input(p, &st->netif) != ERR_OK) {
            pbuf_free(p);
        }
    }
    sys_check_timeouts();
    return rx_frames;
}

uint32_t udrv_lwip_local_ip(const struct udrv_lwip *st)   { return ip4_to_u32(netif_ip4_addr(&st->netif)); }
uint32_t udrv_lwip_netmask(const struct udrv_lwip *st)    { return ip4_to_u32(netif_ip4_netmask(&st->netif)); }
uint32_t udrv_lwip_gateway_ip(const struct udrv_lwip *st) { return ip4_to_u32(netif_ip4_gw(&st->netif)); }

uint32_t udrv_lwip_dns_ip(const struct udrv_lwip *st)
{
    (void)st;
    const ip_addr_t *srv = dns_getserver(0);
    return (srv && !ip_addr_isany(srv)) ? ip4_to_u32(ip_2_ip4(srv)) : 0;
}

void udrv_lwip_set_dns(uint32_t dns_ip_host)
{
    ip_addr_t srv;
    u32_to_ip_addr(dns_ip_host, &srv);
    dns_setserver(0, &srv);
}

/* ---- DHCPv4 ---- */

int udrv_lwip_dhcp(struct udrv_lwip *st, uint64_t timeout_ms)
{
    if (!st) return -1;
    if (dhcp_start(&st->netif) != ERR_OK) return -2;

    uint64_t deadline = udrv_net_now_ms(st->dev) + timeout_ms;
    while (udrv_net_now_ms(st->dev) < deadline) {
        if (dhcp_supplied_address(&st->netif)) return 0;
        lwip_poll_step(st);
    }
    return -3;
}

/* ---- DNS ---- */

static struct {
    uint32_t  seq;
    int       done, ok;
    ip_addr_t addr;
} g_dns;

static void dns_found_cb(const char *name, const ip_addr_t *ipaddr, void *arg)
{
    (void)name;
    if ((uint32_t)(uintptr_t)arg != g_dns.seq) return;
    g_dns.ok = (ipaddr && !ip_addr_isany(ipaddr)) ? 1 : 0;
    if (g_dns.ok) g_dns.addr = *ipaddr;
    g_dns.done = 1;
}

int udrv_lwip_dns_resolve(struct udrv_lwip *st, const char *hostname,
                          uint32_t *out_ip, uint64_t timeout_ms)
{
    if (!st || !hostname || !out_ip) return -1;

    g_dns.seq++;
    g_dns.done = 0;
    g_dns.ok = 0;
    ip_addr_set_zero(&g_dns.addr);

    ip_addr_t imm;
    ip_addr_set_zero(&imm);
    err_t rc = dns_gethostbyname(hostname, &imm, dns_found_cb, (void *)(uintptr_t)g_dns.seq);
    if (rc == ERR_OK) {
        *out_ip = ip4_to_u32(ip_2_ip4(&imm));
        return 0;
    }
    if (rc != ERR_INPROGRESS) return -2;

    uint64_t deadline = udrv_net_now_ms(st->dev) + timeout_ms;
    while (udrv_net_now_ms(st->dev) < deadline) {
        lwip_poll_step(st);
        if (g_dns.done) {
            if (!g_dns.ok) return -3;
            *out_ip = ip4_to_u32(ip_2_ip4(&g_dns.addr));
            return 0;
        }
    }
    g_dns.seq++;
    return -4;
}

/* ---- ICMPv4 Ping ---- */

struct ping_ctx {
    uint16_t       ident, seq;
    const uint8_t *payload;
    size_t         payload_len;
    int            got_reply;
};

static u8_t ping_recv_cb(void *arg, struct raw_pcb *pcb, struct pbuf *p, const ip_addr_t *addr)
{
    (void)pcb;
    (void)addr;
    struct ping_ctx *ctx = (struct ping_ctx *)arg;
    if (!ctx || !p || p->tot_len < IP_HLEN + sizeof(struct icmp_echo_hdr)) return 0;

    u8_t ver_ihl = 0;
    pbuf_copy_partial(p, &ver_ihl, 1, 0);
    u16_t ip_hlen = (u16_t)((ver_ihl & 0x0Fu) * 4u);
    u16_t data_off = (u16_t)(ip_hlen + sizeof(struct icmp_echo_hdr));
    if (ip_hlen < IP_HLEN || p->tot_len < data_off) return 0;

    struct icmp_echo_hdr iecho;
    pbuf_copy_partial(p, &iecho, sizeof(iecho), ip_hlen);
    if (iecho.type != ICMP_ER || iecho.code != 0 ||
        iecho.id != lwip_htons(ctx->ident) || iecho.seqno != lwip_htons(ctx->seq)) {
        return 0;
    }

    if (ctx->payload_len > 0 && ctx->payload_len <= 128u) {
        uint8_t rx_payload[128];
        if (p->tot_len < (u16_t)(data_off + ctx->payload_len)) return 0;
        pbuf_copy_partial(p, rx_payload, (u16_t)ctx->payload_len, data_off);
        if (memcmp(rx_payload, ctx->payload, ctx->payload_len) != 0) return 0;
    }

    ctx->got_reply = 1;
    pbuf_free(p);
    return 1;
}

static void ping_send_once(struct raw_pcb *pcb, const ip_addr_t *dst,
                           uint16_t ident, uint16_t seq,
                           const uint8_t *payload, size_t payload_len)
{
    size_t sz = sizeof(struct icmp_echo_hdr) + payload_len;
    struct pbuf *p = pbuf_alloc(PBUF_IP, (u16_t)sz, PBUF_RAM);
    if (!p || p->len < sz) {
        if (p) pbuf_free(p);
        return;
    }
    struct icmp_echo_hdr *iecho = (struct icmp_echo_hdr *)p->payload;
    ICMPH_TYPE_SET(iecho, ICMP_ECHO);
    ICMPH_CODE_SET(iecho, 0);
    iecho->chksum = 0;
    iecho->id = lwip_htons(ident);
    iecho->seqno = lwip_htons(seq);
    if (payload_len > 0) {
        memcpy((uint8_t *)p->payload + sizeof(*iecho), payload, payload_len);
    }
    iecho->chksum = inet_chksum(iecho, (u16_t)sz);
    (void)raw_sendto(pcb, p, dst);
    pbuf_free(p);
}

int udrv_lwip_icmp_ping(struct udrv_lwip *st, uint32_t dst_ip_host,
                        uint16_t ident, uint16_t seq,
                        const uint8_t *payload, size_t payload_len,
                        uint64_t timeout_ms)
{
    if (!st || payload_len > 128u) return -1;
    struct raw_pcb *pcb = raw_new(IP_PROTO_ICMP);
    if (!pcb) return -2;

    struct ping_ctx ctx = { ident, seq, payload, payload_len, 0 };
    raw_recv(pcb, ping_recv_cb, &ctx);
    raw_bind(pcb, IP_ADDR_ANY);

    ip_addr_t dst;
    u32_to_ip_addr(dst_ip_host, &dst);

    uint64_t start = udrv_net_now_ms(st->dev);
    uint64_t deadline = start + timeout_ms;
    uint64_t next_tx = start;

    while (udrv_net_now_ms(st->dev) < deadline) {
        uint64_t now = udrv_net_now_ms(st->dev);
        if (now >= next_tx) {
            ping_send_once(pcb, &dst, ident, seq, payload, payload_len);
            next_tx = now + 800ULL;
        }
        lwip_poll_step(st);
        if (ctx.got_reply) {
            raw_remove(pcb);
            return 0;
        }
    }
    raw_remove(pcb);
    return -3;
}

/* ---- TCP/HTTP GET ---- */

struct http_ctx {
    struct tcp_pcb *pcb;
    const char     *host_hdr, *path;
    uint8_t        *out_buf;
    size_t          out_cap, out_len, expected_total;
    int             has_expected_len, done, failed;
};

static size_t find_hdr_end(const uint8_t *buf, size_t len)
{
    for (size_t i = 0; i + 4u <= len; ++i) {
        if (memcmp(buf + i, "\r\n\r\n", 4) == 0) return i + 4u;
    }
    return 0;
}

static int prefix_ieq(const uint8_t *s, const char *key, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        char c = (char)s[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
        if (c != key[i]) return 0;
    }
    return 1;
}

static int http_parse_content_length(const uint8_t *buf, size_t len,
                                     size_t *out_hdr_end, size_t *out_clen)
{
    static const char key[] = "content-length:";
    const size_t key_len = sizeof(key) - 1u;
    size_t hdr_end = find_hdr_end(buf, len);
    if (hdr_end == 0) return 0;

    for (size_t pos = 0; pos < hdr_end; ) {
        size_t end = pos;
        while (end + 1u < hdr_end && !(buf[end] == '\r' && buf[end + 1] == '\n')) end++;
        if (end - pos >= key_len && prefix_ieq(buf + pos, key, key_len)) {
            size_t p = pos + key_len, val = 0;
            while (p < end && (buf[p] == ' ' || buf[p] == '\t')) p++;
            size_t digits = 0;
            while (p < end && buf[p] >= '0' && buf[p] <= '9') {
                val = val * 10u + (size_t)(buf[p++] - '0');
                digits++;
            }
            if (digits) {
                *out_hdr_end = hdr_end;
                *out_clen = val;
                return 1;
            }
        }
        pos = end + 2u;
    }
    return 0;
}

static void http_detach_pcb(struct http_ctx *ctx, struct tcp_pcb *tpcb, int do_abort)
{
    tcp_arg(tpcb, NULL);
    tcp_recv(tpcb, NULL);
    tcp_err(tpcb, NULL);
    ctx->pcb = NULL;
    if (do_abort) {
        tcp_abort(tpcb);
    } else {
        (void)tcp_close(tpcb);
    }
}

static size_t append_str(char *dst, size_t cap, size_t pos, const char *s)
{
    while (*s && pos < cap) dst[pos++] = *s++;
    return pos;
}

static err_t http_connected_cb(void *arg, struct tcp_pcb *tpcb, err_t err)
{
    struct http_ctx *ctx = (struct http_ctx *)arg;
    if (!ctx) return ERR_OK;
    if (err != ERR_OK) {
        ctx->failed = 1;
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
        return wrc;
    }
    (void)tcp_output(tpcb);
    return ERR_OK;
}

static err_t http_recv_cb(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    struct http_ctx *ctx = (struct http_ctx *)arg;
    if (!ctx || err != ERR_OK) {
        if (p) pbuf_free(p);
        if (ctx) ctx->failed = 1;
        return err;
    }
    if (!p) {
        ctx->done = 1;
        http_detach_pcb(ctx, tpcb, 0);
        return ERR_OK;
    }

    u16_t tot = p->tot_len;
    size_t avail = ctx->out_cap - ctx->out_len;
    u16_t copy_n = tot > avail ? (u16_t)avail : tot;
    if (copy_n > 0) {
        pbuf_copy_partial(p, ctx->out_buf + ctx->out_len, copy_n, 0);
        ctx->out_len += copy_n;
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
        ctx->done = 1;
        http_detach_pcb(ctx, tpcb, 0);
    }
    return ERR_OK;
}

static void http_err_cb(void *arg, err_t err)
{
    (void)err;
    struct http_ctx *ctx = (struct http_ctx *)arg;
    if (!ctx) return;
    ctx->pcb = NULL;
    if (!ctx->done) ctx->failed = 1;
}

int udrv_lwip_http_get(struct udrv_lwip *st,
                       uint32_t dst_ip_host, uint16_t dst_port,
                       const char *host_hdr, const char *path,
                       uint8_t *out_buf, size_t out_cap, size_t *out_len,
                       uint64_t timeout_ms)
{
    if (!st || !host_hdr || !path || !out_buf || !out_len) return -1;
    *out_len = 0;

    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
    if (!pcb) return -2;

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

    ip_addr_t dst;
    u32_to_ip_addr(dst_ip_host, &dst);
    if (tcp_connect(pcb, &dst, dst_port, http_connected_cb) != ERR_OK) {
        http_detach_pcb(&ctx, pcb, 1);
        return -3;
    }

    uint64_t deadline = udrv_net_now_ms(st->dev) + timeout_ms;
    while (udrv_net_now_ms(st->dev) < deadline && !ctx.done && !ctx.failed) {
        lwip_poll_step(st);
    }

    if (ctx.done) {
        uint64_t flush_end = udrv_net_now_ms(st->dev) + 30ULL;
        while (udrv_net_now_ms(st->dev) < flush_end) lwip_poll_step(st);
        *out_len = ctx.out_len;
        return 0;
    }
    if (ctx.pcb) http_detach_pcb(&ctx, ctx.pcb, 1);
    *out_len = ctx.out_len;
    return ctx.failed ? -4 : -5;
}

const uint8_t *udrv_lwip_http_find_body(const uint8_t *resp, size_t resp_len, size_t *body_len)
{
    size_t hdr_end = resp ? find_hdr_end(resp, resp_len) : 0;
    if (hdr_end == 0) return NULL;
    if (body_len) *body_len = resp_len - hdr_end;
    return resp + hdr_end;
}

/* ---- Streaming Full-Duplex TCP RW ---- */

struct stream_ctx {
    struct tcp_pcb     *pcb;
    size_t              tx_total;
    size_t              tx_queued;
    size_t              tx_acked;
    udrv_lwip_tx_gen_fn tx_gen;
    void               *tx_ctx;
    size_t              rx_expected;
    size_t              rx_done;
    struct udrv_sha256  rx_sha;
    int                 connected;
    int                 rx_eof;
    int                 failed;
};

static void stream_pump_tx(struct stream_ctx *ctx)
{
    if (!ctx->pcb || !ctx->connected || ctx->failed) return;
    uint8_t chunk[1460];
    while (ctx->tx_queued < ctx->tx_total) {
        u16_t avail = tcp_sndbuf(ctx->pcb);
        if (avail == 0 || tcp_sndqueuelen(ctx->pcb) >= TCP_SND_QUEUELEN - 2u) break;
        size_t rem = ctx->tx_total - ctx->tx_queued;
        size_t n = rem < sizeof(chunk) ? rem : sizeof(chunk);
        if (n > (size_t)avail) n = (size_t)avail;
        if (ctx->tx_gen) {
            ctx->tx_gen(ctx->tx_queued, chunk, n, ctx->tx_ctx);
        } else {
            memset(chunk, 0, n);
        }
        err_t wrc = tcp_write(ctx->pcb, chunk, (u16_t)n, TCP_WRITE_FLAG_COPY);
        if (wrc == ERR_MEM) break;
        if (wrc != ERR_OK) {
            ctx->failed = 1;
            return;
        }
        ctx->tx_queued += n;
    }
    (void)tcp_output(ctx->pcb);
}

static err_t stream_connected_cb(void *arg, struct tcp_pcb *tpcb, err_t err)
{
    (void)tpcb;
    struct stream_ctx *ctx = (struct stream_ctx *)arg;
    if (!ctx) return ERR_OK;
    if (err != ERR_OK) {
        ctx->failed = 1;
        return err;
    }
    ctx->connected = 1;
    stream_pump_tx(ctx);
    return ERR_OK;
}

static err_t stream_sent_cb(void *arg, struct tcp_pcb *tpcb, u16_t len)
{
    (void)tpcb;
    struct stream_ctx *ctx = (struct stream_ctx *)arg;
    if (!ctx) return ERR_OK;
    ctx->tx_acked += (size_t)len;
    stream_pump_tx(ctx);
    return ERR_OK;
}

static err_t stream_recv_cb(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    struct stream_ctx *ctx = (struct stream_ctx *)arg;
    if (!ctx || err != ERR_OK) {
        if (p) pbuf_free(p);
        if (ctx) ctx->failed = 1;
        return err;
    }
    if (!p) {
        ctx->rx_eof = 1;
        return ERR_OK;
    }
    uint8_t tmp[1536];
    u16_t tot = p->tot_len;
    u16_t off = 0;
    while (off < tot) {
        u16_t take = ((size_t)(tot - off) > sizeof(tmp)) ? (u16_t)sizeof(tmp) : (u16_t)(tot - off);
        pbuf_copy_partial(p, tmp, take, off);
        if (ctx->rx_done < ctx->rx_expected) {
            size_t rem = ctx->rx_expected - ctx->rx_done;
            size_t use = (size_t)take < rem ? (size_t)take : rem;
            udrv_sha256_update(&ctx->rx_sha, tmp, use);
            ctx->rx_done += use;
        }
        off = (u16_t)(off + take);
    }
    tcp_recved(tpcb, tot);
    pbuf_free(p);
    return ERR_OK;
}

static void stream_err_cb(void *arg, err_t err)
{
    (void)err;
    struct stream_ctx *ctx = (struct stream_ctx *)arg;
    if (!ctx) return;
    ctx->pcb = NULL;
    if (ctx->tx_acked < ctx->tx_total || ctx->rx_done < ctx->rx_expected) {
        ctx->failed = 1;
    }
}

int udrv_lwip_tcp_stream_rw(struct udrv_lwip *st,
                            uint32_t dst_ip_host, uint16_t dst_port,
                            size_t tx_len, udrv_lwip_tx_gen_fn tx_gen, void *tx_ctx,
                            size_t rx_expected,
                            char out_rx_sha256_hex[65],
                            size_t *out_tx_done, size_t *out_rx_done,
                            uint64_t timeout_ms)
{
    if (!st) return -1;
    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
    if (!pcb) return -2;

    struct stream_ctx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.pcb = pcb;
    ctx.tx_total = tx_len;
    ctx.tx_gen = tx_gen;
    ctx.tx_ctx = tx_ctx;
    ctx.rx_expected = rx_expected;
    udrv_sha256_init(&ctx.rx_sha);

    tcp_arg(pcb, &ctx);
    tcp_err(pcb, stream_err_cb);
    tcp_recv(pcb, stream_recv_cb);
    tcp_sent(pcb, stream_sent_cb);

    ip_addr_t dst;
    u32_to_ip_addr(dst_ip_host, &dst);
    if (tcp_connect(pcb, &dst, dst_port, stream_connected_cb) != ERR_OK) {
        tcp_arg(pcb, NULL);
        tcp_abort(pcb);
        return -3;
    }

    uint64_t deadline = udrv_net_now_ms(st->dev) + timeout_ms;
    while (udrv_net_now_ms(st->dev) < deadline && !ctx.failed) {
        if (ctx.connected && ctx.tx_queued < ctx.tx_total) {
            stream_pump_tx(&ctx);
        }
        if (ctx.tx_acked >= ctx.tx_total && ctx.rx_done >= ctx.rx_expected) {
            break;
        }
        if (ctx.rx_eof && ctx.rx_done < ctx.rx_expected) {
            ctx.failed = 1;
            break;
        }
        if (udrv_lwip_poll(st) == 0) {
            st->bs->Stall(100);
        }
    }

    int ok = (!ctx.failed && ctx.tx_acked >= ctx.tx_total && ctx.rx_done >= ctx.rx_expected);
    if (ctx.pcb) {
        struct tcp_pcb *p = ctx.pcb;
        tcp_arg(p, NULL);
        tcp_recv(p, NULL);
        tcp_sent(p, NULL);
        tcp_err(p, NULL);
        ctx.pcb = NULL;
        if (ok) {
            (void)tcp_close(p);
            uint64_t flush_end = udrv_net_now_ms(st->dev) + 40ULL;
            while (udrv_net_now_ms(st->dev) < flush_end) {
                if (udrv_lwip_poll(st) == 0) st->bs->Stall(100);
            }
        } else {
            tcp_abort(p);
        }
    }

    if (out_tx_done) *out_tx_done = ctx.tx_acked;
    if (out_rx_done) *out_rx_done = ctx.rx_done;
    if (out_rx_sha256_hex) {
        static const char hex[] = "0123456789abcdef";
        uint8_t digest[32];
        udrv_sha256_final(&ctx.rx_sha, digest);
        for (size_t i = 0; i < 32u; ++i) {
            out_rx_sha256_hex[i * 2u]      = hex[digest[i] >> 4];
            out_rx_sha256_hex[i * 2u + 1u] = hex[digest[i] & 0x0Fu];
        }
        out_rx_sha256_hex[64] = '\0';
    }
    return ok ? 0 : (ctx.failed ? -4 : -5);
}
