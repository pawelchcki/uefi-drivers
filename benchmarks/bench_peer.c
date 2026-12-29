/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Native host L2 wire-speed benchmark peer speaking QEMU's `-netdev socket` protocol.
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
enum {
    CMD_PING = 1, CMD_PONG, CMD_TX_DATA, CMD_TX_DONE, CMD_TX_ACK,
    CMD_RX_START, CMD_RX_DATA, CMD_RX_CREDIT, CMD_RX_END
};

struct __attribute__((packed)) bench_hdr {
    uint8_t  dst[6], src[6];
    uint16_t ethertype;
    uint8_t  cmd, pad[3];
    uint32_t seq, param1, param2;
};

static const uint8_t PEER_MAC[6] = { 0x02, 0xbe, 0x4c, 0x00, 0x00, 0x01 };

static uint64_t now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000L);
}

static int io_exact(int fd, void *buf, size_t n, int is_write)
{
    uint8_t *p = (uint8_t *)buf;
    while (n > 0) {
        ssize_t r = is_write ? send(fd, p, n, MSG_NOSIGNAL) : recv(fd, p, n, 0);
        if (r <= 0) {
            if (r < 0 && errno == EINTR) continue;
            return -1;
        }
        p += (size_t)r;
        n -= (size_t)r;
    }
    return 0;
}

static void init_hdr(struct bench_hdr *h, const uint8_t dst[6], const uint8_t src[6],
                     uint8_t cmd, uint32_t seq, uint32_t p1, uint32_t p2)
{
    memcpy(h->dst, dst, 6);
    memcpy(h->src, src, 6);
    h->ethertype = htons(BENCH_ETHERTYPE);
    h->cmd = cmd;
    memset(h->pad, 0, sizeof(h->pad));
    h->seq = htonl(seq);
    h->param1 = htonl(p1);
    h->param2 = htonl(p2);
}

static int send_frame(int fd, const void *frame, uint32_t len)
{
    uint8_t out[4 + 2048];
    if (len > 2048) return -1;
    uint32_t wire = len < 60u ? 60u : len;
    uint32_t be_len = htonl(wire);
    memcpy(out, &be_len, 4);
    memcpy(out + 4, frame, len);
    if (wire > len) memset(out + 4 + len, 0, wire - len);
    return io_exact(fd, out, 4u + wire, 1);
}

static int recv_frame(int fd, uint8_t *buf, size_t cap, uint32_t *out_len)
{
    uint32_t be_len = 0;
    if (io_exact(fd, &be_len, 4, 0) != 0) return -1;
    uint32_t len = ntohl(be_len);
    if (len == 0 || len > cap || io_exact(fd, buf, len, 0) != 0) return -1;
    *out_len = len;
    return 0;
}

static void tune_socket(int fd)
{
    int one = 1, sz = 4 * 1024 * 1024;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sz, sizeof(sz));
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &sz, sizeof(sz));
}

static int open_listener(uint16_t *out_port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    socklen_t alen = sizeof(addr);
    if (bind(fd, (struct sockaddr *)&addr, alen) != 0 || listen(fd, 1) != 0 ||
        getsockname(fd, (struct sockaddr *)&addr, &alen) != 0) {
        close(fd);
        return -1;
    }
    *out_port = ntohs(addr.sin_port);
    return fd;
}

struct rx_stream {
    uint8_t  client_mac[6];
    uint32_t total, frame_sz, sent, credit;
};

static int pump_rx_stream(int fd, struct rx_stream *s)
{
    uint8_t tx[2048];
    memset(tx, 0xA5, s->frame_sz);
    struct bench_hdr *dh = (struct bench_hdr *)tx;
    init_hdr(dh, s->client_mac, PEER_MAC, CMD_RX_DATA, 0, s->total, s->frame_sz);

    while (s->sent < s->total && s->credit > 0) {
        dh->seq = htonl(s->sent++);
        s->credit--;
        if (send_frame(fd, tx, s->frame_sz) != 0) return -1;
    }
    if (s->sent >= s->total) {
        struct bench_hdr endh;
        init_hdr(&endh, s->client_mac, PEER_MAC, CMD_RX_END, 0, s->sent, 0);
        return send_frame(fd, &endh, sizeof(endh));
    }
    return 0;
}

static void serve_conn(int fd)
{
    tune_socket(fd);
    uint8_t rx[2048];
    uint64_t tx_first = 0, tx_last = 0;
    uint32_t tx_cnt = 0;
    struct rx_stream rs = { 0 };

    for (;;) {
        uint32_t len = 0;
        if (recv_frame(fd, rx, sizeof(rx), &len) != 0) break;
        if (len < sizeof(struct bench_hdr)) continue;
        struct bench_hdr *h = (struct bench_hdr *)rx;
        if (ntohs(h->ethertype) != BENCH_ETHERTYPE) continue;

        if (h->cmd == CMD_PING) {
            memcpy(h->dst, h->src, 6);
            memcpy(h->src, PEER_MAC, 6);
            h->cmd = CMD_PONG;
            if (send_frame(fd, rx, len) != 0) break;
        } else if (h->cmd == CMD_TX_DATA) {
            uint64_t t = now_us();
            if (tx_cnt++ == 0) tx_first = t;
            tx_last = t;
        } else if (h->cmd == CMD_TX_DONE) {
            uint64_t dt = (tx_cnt > 1 && tx_last > tx_first) ? (tx_last - tx_first) : 1ULL;
            struct bench_hdr ack;
            init_hdr(&ack, h->src, PEER_MAC, CMD_TX_ACK, ntohl(h->seq),
                     tx_cnt, (uint32_t)(dt > 0xFFFFFFFFULL ? 0xFFFFFFFFULL : dt));
            if (send_frame(fd, &ack, sizeof(ack)) != 0) break;
            tx_cnt = 0;
        } else if (h->cmd == CMD_RX_START || h->cmd == CMD_RX_CREDIT) {
            if (h->cmd == CMD_RX_START) {
                memcpy(rs.client_mac, h->src, 6);
                rs.total = ntohl(h->param1);
                rs.frame_sz = ntohl(h->param2);
                if (rs.frame_sz < 60u) rs.frame_sz = 60u;
                if (rs.frame_sz > 1514u) rs.frame_sz = 1514u;
                rs.sent = 0;
                rs.credit = ntohl(h->seq) ? ntohl(h->seq) : 32u;
            } else {
                rs.credit += ntohl(h->param1);
            }
            if (pump_rx_stream(fd, &rs) != 0) break;
        }
    }
}

static void *server_thread(void *arg)
{
    int cfd = accept(*(int *)arg, NULL, NULL);
    if (cfd >= 0) { serve_conn(cfd); close(cfd); }
    return NULL;
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static int run_self_test(void)
{
    uint16_t port = 0;
    int lfd = open_listener(&port);
    if (lfd < 0) return 1;

    pthread_t th;
    pthread_create(&th, NULL, server_thread, &lfd);

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(port),
    };
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) return 1;
    tune_socket(fd);

    static const uint8_t CLI[6] = { 0x52, 0x54, 0x00, 0xbe, 0x4c, 0x01 };
    uint8_t buf[2048], rx[2048];
    uint32_t rlen = 0;
    enum { WARM = 20, ITERS = 1000, BULK = 16384, FSZ = 1500 };

    uint64_t rtts[ITERS];
    memset(buf, 0, 64);
    for (int i = 0; i < WARM + ITERS; ++i) {
        init_hdr((struct bench_hdr *)buf, PEER_MAC, CLI, CMD_PING, (uint32_t)i, 0, 0);
        uint64_t t0 = now_us();
        if (send_frame(fd, buf, 64) != 0 || recv_frame(fd, rx, sizeof(rx), &rlen) != 0) return 1;
        if (i >= WARM) rtts[i - WARM] = now_us() - t0;
    }
    qsort(rtts, ITERS, sizeof(uint64_t), cmp_u64);

    memset(buf, 0x5A, FSZ);
    init_hdr((struct bench_hdr *)buf, PEER_MAC, CLI, CMD_TX_DATA, 0, 0, 0);
    uint64_t t0 = now_us();
    for (uint32_t i = 0; i < BULK; ++i) {
        ((struct bench_hdr *)buf)->seq = htonl(i);
        if (send_frame(fd, buf, FSZ) != 0) return 1;
    }
    init_hdr((struct bench_hdr *)buf, PEER_MAC, CLI, CMD_TX_DONE, BULK, 0, 0);
    if (send_frame(fd, buf, 64) != 0 || recv_frame(fd, rx, sizeof(rx), &rlen) != 0) return 1;
    uint64_t tx_us = now_us() - t0;
    uint32_t tx_cnt = ntohl(((struct bench_hdr *)rx)->param1);

    memset(buf, 0, 64);
    init_hdr((struct bench_hdr *)buf, PEER_MAC, CLI, CMD_RX_START, 32u, BULK, FSZ);
    t0 = now_us();
    if (send_frame(fd, buf, 64) != 0) return 1;
    uint32_t got = 0;
    while (got < BULK) {
        if (recv_frame(fd, rx, sizeof(rx), &rlen) != 0) return 1;
        uint8_t cmd = ((struct bench_hdr *)rx)->cmd;
        if (cmd == CMD_RX_DATA) {
            if ((++got & 15u) == 0 && got < BULK) {
                init_hdr((struct bench_hdr *)buf, PEER_MAC, CLI, CMD_RX_CREDIT, 0, 16u, 0);
                if (send_frame(fd, buf, 64) != 0) return 1;
            }
        } else if (cmd == CMD_RX_END) break;
    }
    uint64_t rx_us = now_us() - t0;

    close(fd);
    pthread_join(th, NULL);
    close(lfd);

    printf("UDRV_BENCH_PASS mode=host_socket_ceiling init_ms=0 "
           "rtt_min_us=%llu rtt_p50_us=%llu rtt_p99_us=%llu "
           "tx_frames=%u tx_us=%llu tx_mbs=%.1f "
           "rx_frames=%u rx_us=%llu rx_mbs=%.1f\n",
           (unsigned long long)rtts[0], (unsigned long long)rtts[ITERS / 2],
           (unsigned long long)rtts[(ITERS * 99) / 100],
           tx_cnt, (unsigned long long)tx_us, ((double)tx_cnt * FSZ) / (double)tx_us,
           got, (unsigned long long)rx_us, ((double)got * FSZ) / (double)rx_us);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--self-test") == 0) return run_self_test();
    const char *port_file = (argc >= 3 && strcmp(argv[1], "--port-file") == 0) ? argv[2] : NULL;

    uint16_t port = 0;
    int lfd = open_listener(&port);
    if (lfd < 0) return 1;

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
    if (cfd >= 0) { serve_conn(cfd); close(cfd); }
    close(lfd);
    return 0;
}
