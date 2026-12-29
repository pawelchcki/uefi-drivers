/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Native host L2 wire-speed benchmark peer speaking QEMU's `-netdev socket`
 * 4-byte length-prefixed Ethernet framing (zero SLIRP overhead).
 *
 * Modes:
 *   udrv_bench_peer --port-file <file>   Listen on 127.0.0.1:0, write port, serve 1 VM
 *   udrv_bench_peer --self-test          Measure native Linux host-to-host socket ceiling
 */
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define BENCH_ETHERTYPE 0x88B6u
#define CMD_PING        1u
#define CMD_PONG        2u
#define CMD_TX_DATA     3u
#define CMD_TX_DONE     4u
#define CMD_TX_ACK      5u
#define CMD_RX_START    6u
#define CMD_RX_DATA     7u
#define CMD_RX_CREDIT   8u
#define CMD_RX_END      9u

struct __attribute__((packed)) bench_hdr {
    uint8_t  dst[6];
    uint8_t  src[6];
    uint16_t ethertype; /* network byte order */
    uint8_t  cmd;
    uint8_t  pad[3];
    uint32_t seq;       /* network byte order */
    uint32_t param1;    /* network byte order */
    uint32_t param2;    /* network byte order */
};

static const uint8_t PEER_MAC[6] = { 0x02, 0xbe, 0x4c, 0x00, 0x00, 0x01 };

static uint64_t now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000L);
}

static int read_exact(int fd, void *buf, size_t n)
{
    uint8_t *p = (uint8_t *)buf;
    while (n > 0) {
        ssize_t r = recv(fd, p, n, 0);
        if (r <= 0) {
            if (r < 0 && errno == EINTR) continue;
            return -1;
        }
        p += (size_t)r;
        n -= (size_t)r;
    }
    return 0;
}

static int write_exact(int fd, const void *buf, size_t n)
{
    const uint8_t *p = (const uint8_t *)buf;
    while (n > 0) {
        ssize_t w = send(fd, p, n, MSG_NOSIGNAL);
        if (w <= 0) {
            if (w < 0 && errno == EINTR) continue;
            return -1;
        }
        p += (size_t)w;
        n -= (size_t)w;
    }
    return 0;
}

static int send_frame(int fd, const void *frame, uint32_t len)
{
    uint8_t out[4 + 2048];
    if (len > 2048) return -1;
    uint32_t wire_len = len < 60u ? 60u : len;
    uint32_t be_len = htonl(wire_len);
    memcpy(out, &be_len, 4);
    memcpy(out + 4, frame, len);
    if (wire_len > len) {
        memset(out + 4 + len, 0, wire_len - len);
    }
    return write_exact(fd, out, 4u + wire_len);
}

static int recv_frame(int fd, uint8_t *buf, size_t cap, uint32_t *out_len)
{
    uint32_t be_len = 0;
    if (read_exact(fd, &be_len, 4) != 0) return -1;
    uint32_t len = ntohl(be_len);
    if (len == 0 || len > cap) return -1;
    if (read_exact(fd, buf, len) != 0) return -1;
    *out_len = len;
    return 0;
}

static void tune_socket(int fd)
{
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    int sz = 4 * 1024 * 1024;
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sz, sizeof(sz));
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &sz, sizeof(sz));
}

static void serve_conn(int fd)
{
    tune_socket(fd);
    uint8_t rx[2048];
    uint8_t tx[2048];

    uint64_t tx_first_us = 0;
    uint64_t tx_last_us = 0;
    uint32_t tx_count = 0;
    uint64_t tx_bytes = 0;

    uint32_t rx_total = 0;
    uint32_t rx_frame_sz = 1500;
    uint32_t rx_sent = 0;
    uint32_t rx_credit = 0;
    uint8_t  client_mac[6] = {0};

    for (;;) {
        uint32_t len = 0;
        if (recv_frame(fd, rx, sizeof(rx), &len) != 0) break;
        if (len < sizeof(struct bench_hdr)) continue;
        struct bench_hdr *h = (struct bench_hdr *)rx;
        if (ntohs(h->ethertype) != BENCH_ETHERTYPE) continue;

        if (h->cmd == CMD_PING) {
            memcpy(tx, rx, len);
            struct bench_hdr *r = (struct bench_hdr *)tx;
            memcpy(r->dst, h->src, 6);
            memcpy(r->src, PEER_MAC, 6);
            r->cmd = CMD_PONG;
            if (send_frame(fd, tx, len) != 0) break;
        } else if (h->cmd == CMD_TX_DATA) {
            uint64_t t = now_us();
            if (tx_count == 0) tx_first_us = t;
            tx_last_us = t;
            tx_count++;
            tx_bytes += len;
        } else if (h->cmd == CMD_TX_DONE) {
            uint64_t elapsed = (tx_count > 1 && tx_last_us > tx_first_us)
                                   ? (tx_last_us - tx_first_us)
                                   : 1ULL;
            struct bench_hdr ack;
            memset(&ack, 0, sizeof(ack));
            memcpy(ack.dst, h->src, 6);
            memcpy(ack.src, PEER_MAC, 6);
            ack.ethertype = htons(BENCH_ETHERTYPE);
            ack.cmd = CMD_TX_ACK;
            ack.seq = h->seq;
            ack.param1 = htonl(tx_count);
            ack.param2 = htonl((uint32_t)(elapsed > 0xFFFFFFFFULL ? 0xFFFFFFFFULL : elapsed));
            if (send_frame(fd, &ack, sizeof(ack)) != 0) break;
            if (tx_count > 0) {
                tx_count = 0;
                tx_bytes = 0;
                tx_first_us = 0;
                tx_last_us = 0;
            }
        } else if (h->cmd == CMD_RX_START || h->cmd == CMD_RX_CREDIT) {
            if (h->cmd == CMD_RX_START) {
                memcpy(client_mac, h->src, 6);
                rx_total = ntohl(h->param1);
                rx_frame_sz = ntohl(h->param2);
                if (rx_frame_sz < 60u) rx_frame_sz = 60u;
                if (rx_frame_sz > 1514u) rx_frame_sz = 1514u;
                rx_sent = 0;
                rx_credit = ntohl(h->seq);
                if (rx_credit == 0) rx_credit = 64u;
            } else {
                rx_credit += ntohl(h->param1);
            }

            memset(tx, 0xA5, rx_frame_sz);
            struct bench_hdr *dh = (struct bench_hdr *)tx;
            memcpy(dh->dst, client_mac, 6);
            memcpy(dh->src, PEER_MAC, 6);
            dh->ethertype = htons(BENCH_ETHERTYPE);
            dh->cmd = CMD_RX_DATA;
            dh->param1 = htonl(rx_total);
            dh->param2 = htonl(rx_frame_sz);

            while (rx_sent < rx_total && rx_credit > 0) {
                dh->seq = htonl(rx_sent);
                if (send_frame(fd, tx, rx_frame_sz) != 0) return;
                rx_sent++;
                rx_credit--;
            }
            if (rx_sent >= rx_total) {
                struct bench_hdr endh;
                memset(&endh, 0, sizeof(endh));
                memcpy(endh.dst, client_mac, 6);
                memcpy(endh.src, PEER_MAC, 6);
                endh.ethertype = htons(BENCH_ETHERTYPE);
                endh.cmd = CMD_RX_END;
                endh.param1 = htonl(rx_sent);
                if (send_frame(fd, &endh, sizeof(endh)) != 0) return;
            }
        }
    }
}

/* ---- Native Linux host-to-host socket self-test (QEMU wire ceiling) ---- */

static void *server_thread(void *arg)
{
    int lfd = *(int *)arg;
    int cfd = accept(lfd, NULL, NULL);
    if (cfd >= 0) {
        serve_conn(cfd);
        close(cfd);
    }
    return NULL;
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static int run_self_test(void)
{
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) != 0) return 1;
    if (listen(lfd, 1) != 0) return 1;
    socklen_t alen = sizeof(addr);
    getsockname(lfd, (struct sockaddr *)&addr, &alen);

    pthread_t th;
    pthread_create(&th, NULL, server_thread, &lfd);

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) return 1;
    tune_socket(fd);

    static const uint8_t CLI_MAC[6] = { 0x52, 0x54, 0x00, 0xbe, 0x4c, 0x01 };
    uint8_t buf[2048];
    uint8_t rx[2048];
    uint32_t rlen = 0;

    /* 1. 1000x L2 RTT (after 20 warmup) */
    enum { RTT_WARMUP = 20, RTT_ITERS = 1000 };
    uint64_t rtts[RTT_ITERS];
    for (int i = 0; i < RTT_WARMUP + RTT_ITERS; ++i) {
        memset(buf, 0, 64);
        struct bench_hdr *h = (struct bench_hdr *)buf;
        memcpy(h->dst, PEER_MAC, 6);
        memcpy(h->src, CLI_MAC, 6);
        h->ethertype = htons(BENCH_ETHERTYPE);
        h->cmd = CMD_PING;
        h->seq = htonl((uint32_t)i);
        uint64_t t0 = now_us();
        if (send_frame(fd, buf, 64) != 0 || recv_frame(fd, rx, sizeof(rx), &rlen) != 0) return 1;
        uint64_t dt = now_us() - t0;
        if (i >= RTT_WARMUP) rtts[i - RTT_WARMUP] = dt;
    }
    qsort(rtts, RTT_ITERS, sizeof(uint64_t), cmp_u64);
    uint64_t rtt_min = rtts[0], rtt_p50 = rtts[RTT_ITERS / 2], rtt_p99 = rtts[(RTT_ITERS * 99) / 100];

    /* 2. 16384 x 1500B TX (~24.6 MB) */
    const uint32_t BULK_N = 16384u;
    const uint32_t FRAME_SZ = 1500u;
    memset(buf, 0x5A, FRAME_SZ);
    struct bench_hdr *thdr = (struct bench_hdr *)buf;
    memcpy(thdr->dst, PEER_MAC, 6);
    memcpy(thdr->src, CLI_MAC, 6);
    thdr->ethertype = htons(BENCH_ETHERTYPE);
    thdr->cmd = CMD_TX_DATA;
    uint64_t t0 = now_us();
    for (uint32_t i = 0; i < BULK_N; ++i) {
        thdr->seq = htonl(i);
        if (send_frame(fd, buf, FRAME_SZ) != 0) return 1;
    }
    thdr->cmd = CMD_TX_DONE;
    thdr->seq = htonl(BULK_N);
    if (send_frame(fd, buf, 64) != 0 || recv_frame(fd, rx, sizeof(rx), &rlen) != 0) return 1;
    uint64_t tx_us = now_us() - t0;
    uint32_t tx_rx_cnt = ntohl(((struct bench_hdr *)rx)->param1);

    /* 3. 16384 x 1500B RX (credit window = 64) */
    memset(buf, 0, 64);
    thdr = (struct bench_hdr *)buf;
    memcpy(thdr->dst, PEER_MAC, 6);
    memcpy(thdr->src, CLI_MAC, 6);
    thdr->ethertype = htons(BENCH_ETHERTYPE);
    thdr->cmd = CMD_RX_START;
    thdr->seq = htonl(64u);
    thdr->param1 = htonl(BULK_N);
    thdr->param2 = htonl(FRAME_SZ);
    t0 = now_us();
    if (send_frame(fd, buf, 64) != 0) return 1;
    uint32_t got = 0;
    while (got < BULK_N) {
        if (recv_frame(fd, rx, sizeof(rx), &rlen) != 0) return 1;
        struct bench_hdr *rh = (struct bench_hdr *)rx;
        if (rh->cmd == CMD_RX_DATA) {
            got++;
            if ((got & 31u) == 0 && got < BULK_N) {
                thdr->cmd = CMD_RX_CREDIT;
                thdr->param1 = htonl(32u);
                if (send_frame(fd, buf, 64) != 0) return 1;
            }
        } else if (rh->cmd == CMD_RX_END) {
            break;
        }
    }
    uint64_t rx_us = now_us() - t0;

    close(fd);
    pthread_join(th, NULL);
    close(lfd);

    double tx_mbps = ((double)tx_rx_cnt * FRAME_SZ) / (double)tx_us; /* bytes/us == MB/s */
    double rx_mbps = ((double)got * FRAME_SZ) / (double)rx_us;
    printf("UDRV_BENCH_PASS mode=host_socket_ceiling init_ms=0 "
           "rtt_min_us=%llu rtt_p50_us=%llu rtt_p99_us=%llu "
           "tx_frames=%u tx_us=%llu tx_mbs=%.1f "
           "rx_frames=%u rx_us=%llu rx_mbs=%.1f\n",
           (unsigned long long)rtt_min, (unsigned long long)rtt_p50, (unsigned long long)rtt_p99,
           tx_rx_cnt, (unsigned long long)tx_us, tx_mbps,
           got, (unsigned long long)rx_us, rx_mbps);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--self-test") == 0) {
        return run_self_test();
    }
    const char *port_file = NULL;
    for (int i = 1; i + 1 < argc; ++i) {
        if (strcmp(argv[i], "--port-file") == 0) port_file = argv[++i];
    }

    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) return 1;
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) != 0) return 1;
    if (listen(lfd, 1) != 0) return 1;
    socklen_t alen = sizeof(addr);
    getsockname(lfd, (struct sockaddr *)&addr, &alen);
    uint16_t port = ntohs(addr.sin_port);

    if (port_file) {
        FILE *f = fopen(port_file, "w");
        if (!f) return 1;
        fprintf(f, "%u\n", (unsigned)port);
        fclose(f);
    } else {
        printf("%u\n", (unsigned)port);
        fflush(stdout);
    }

    int cfd = accept(lfd, NULL, NULL);
    if (cfd >= 0) {
        serve_conn(cfd);
        close(cfd);
    }
    close(lfd);
    return 0;
}
