/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Pure-C libc-less UEFI L2 Wire-Speed & Latency Benchmark.
 *
 * Runs the identical 1000x L2 Ping-Pong RTT + 24.6 MB L2 TX + 24.6 MB L2 RX
 * workload against `udrv_bench_peer` over the unified `struct udrv_net` API:
 *   1. Native OVMF SNP mode (\EFI\UEFIDRV\MODE_SNP): udrv_net_open_snp()
 *   2. Unmodified Linux .udrv mode (default): udrv_net_open()
 */
#include <stddef.h>
#include <stdint.h>

#include "uefi_drivers.h"
#include "efi_util.h"

extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);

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

#define RTT_WARMUP      20u
#define RTT_ITERS       1000u
#define BULK_FRAMES     16384u
#define BULK_FRAME_SZ   1500u
#define RX_WINDOW       32u
#define RX_CREDIT_STEP  16u

struct __attribute__((packed)) bench_hdr {
    uint8_t  dst[6];
    uint8_t  src[6];
    uint16_t ethertype;
    uint8_t  cmd;
    uint8_t  pad[3];
    uint32_t seq;
    uint32_t param1;
    uint32_t param2;
};

static const uint8_t PEER_MAC[6] = { 0x02, 0xbe, 0x4c, 0x00, 0x00, 0x01 };

static uint64_t g_tsc_per_us = 1;
static uint64_t g_rtts[RTT_ITERS];
static uint8_t  g_tx_buf[2048];
static uint8_t  g_rx_buf[2048];
static struct udrv_pci_dev g_pci_devs[64];

static inline uint16_t bswap16(uint16_t v) { return (uint16_t)((v << 8) | (v >> 8)); }
static inline uint32_t bswap32(uint32_t v)
{
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
}

static inline uint64_t rdtsc_now(void)
{
    uint32_t lo = 0, hi = 0;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static void calibrate_clock(EFI_BOOT_SERVICES *bs)
{
    uint64_t t0 = rdtsc_now();
    bs->Stall(20000); /* 20 ms for high-accuracy calibration */
    uint64_t dt = rdtsc_now() - t0;
    uint64_t per_us = dt / 20000ULL;
    g_tsc_per_us = per_us ? per_us : 1ULL;
}

static inline uint64_t tsc_to_us(uint64_t ticks)
{
    return ticks / g_tsc_per_us;
}

static int send_reliable(struct udrv_net *dev, const uint8_t *buf, size_t len)
{
    for (int tries = 0; tries < 200000; ++tries) {
        if (udrv_net_send_raw(dev, buf, len)) {
            return 1;
        }
        udrv_net_poll(dev);
    }
    return 0;
}

static void sort_u64(uint64_t *a, size_t n)
{
    for (size_t i = 1; i < n; ++i) {
        uint64_t key = a[i];
        size_t j = i;
        while (j > 0 && a[j - 1] > key) {
            a[j] = a[j - 1];
            --j;
        }
        a[j] = key;
    }
}

static void log_fixed1(uint64_t tenths)
{
    log_u64(tenths / 10ULL);
    log_str(".");
    log_u64(tenths % 10ULL);
}

static const char *run_workload(struct udrv_net *dev, const char *mode_name, uint64_t init_ms)
{
    uint8_t mac[6];
    udrv_net_mac(dev, mac);

    /* 1. 1000x L2 Ping-Pong RTT (64-byte frames, 20 warmup) */
    for (uint32_t i = 0; i < RTT_WARMUP + RTT_ITERS; ++i) {
        memset(g_tx_buf, 0, 64);
        struct bench_hdr *h = (struct bench_hdr *)g_tx_buf;
        memcpy(h->dst, PEER_MAC, 6);
        memcpy(h->src, mac, 6);
        h->ethertype = bswap16(BENCH_ETHERTYPE);
        h->cmd = CMD_PING;
        h->seq = bswap32(i);

        uint64_t t0 = rdtsc_now();
        if (!send_reliable(dev, g_tx_buf, 64)) {
            return "ping send failed";
        }
        uint64_t deadline = t0 + 2000000ULL * g_tsc_per_us;
        int got = 0;
        while (rdtsc_now() < deadline) {
            size_t n = udrv_net_recv_raw(dev, g_rx_buf, sizeof(g_rx_buf));
            if (n >= sizeof(struct bench_hdr)) {
                struct bench_hdr *rh = (struct bench_hdr *)g_rx_buf;
                if (bswap16(rh->ethertype) == BENCH_ETHERTYPE &&
                    rh->cmd == CMD_PONG && bswap32(rh->seq) == i) {
                    uint64_t dt_us = tsc_to_us(rdtsc_now() - t0);
                    if (i >= RTT_WARMUP) {
                        g_rtts[i - RTT_WARMUP] = dt_us;
                    }
                    got = 1;
                    break;
                }
            }
        }
        if (!got) {
            return "ping timeout";
        }
    }

    sort_u64(g_rtts, RTT_ITERS);
    uint64_t rtt_min = g_rtts[0];
    uint64_t rtt_p50 = g_rtts[RTT_ITERS / 2];
    uint64_t rtt_p99 = g_rtts[(RTT_ITERS * 99) / 100];

    /* 2. Bulk L2 TX: 16384 x 1500B (~24.6 MB) */
    memset(g_tx_buf, 0x5A, BULK_FRAME_SZ);
    struct bench_hdr *th = (struct bench_hdr *)g_tx_buf;
    memcpy(th->dst, PEER_MAC, 6);
    memcpy(th->src, mac, 6);
    th->ethertype = bswap16(BENCH_ETHERTYPE);
    th->cmd = CMD_TX_DATA;

    uint64_t t_tx0 = rdtsc_now();
    for (uint32_t i = 0; i < BULK_FRAMES; ++i) {
        th->seq = bswap32(i);
        if (!send_reliable(dev, g_tx_buf, BULK_FRAME_SZ)) {
            return "bulk tx failed";
        }
        if (!udrv_net_is_native_snp(dev) && (i & 31u) == 31u) {
            udrv_net_poll(dev);
        }
    }
    uint64_t t_tx_end = rdtsc_now();
    th->cmd = CMD_TX_DONE;
    th->seq = bswap32(BULK_FRAMES);
    if (!send_reliable(dev, g_tx_buf, 64)) {
        return "tx_done send failed";
    }

    uint32_t peer_tx_cnt = 0;
    uint32_t peer_tx_us = 0;
    uint64_t tx_deadline = rdtsc_now() + 5000000ULL * g_tsc_per_us;
    uint64_t next_resend = rdtsc_now() + 50000ULL * g_tsc_per_us;
    int got_ack = 0;
    while (rdtsc_now() < tx_deadline) {
        size_t n = udrv_net_recv_raw(dev, g_rx_buf, sizeof(g_rx_buf));
        if (n >= sizeof(struct bench_hdr)) {
            struct bench_hdr *rh = (struct bench_hdr *)g_rx_buf;
            if (bswap16(rh->ethertype) == BENCH_ETHERTYPE && rh->cmd == CMD_TX_ACK) {
                peer_tx_cnt = bswap32(rh->param1);
                peer_tx_us = bswap32(rh->param2);
                got_ack = 1;
                break;
            }
        }
        if (rdtsc_now() >= next_resend) {
            (void)send_reliable(dev, g_tx_buf, 64);
            next_resend = rdtsc_now() + 50000ULL * g_tsc_per_us;
        }
    }
    if (!got_ack) {
        return "tx_ack timeout";
    }
    uint64_t tx_us = tsc_to_us(t_tx_end - t_tx0);
    if (peer_tx_us > tx_us) tx_us = peer_tx_us;
    if (tx_us == 0) tx_us = 1;

    /* 3. Bulk L2 RX: 16384 x 1500B (~24.6 MB) */
    memset(g_tx_buf, 0, 64);
    th = (struct bench_hdr *)g_tx_buf;
    memcpy(th->dst, PEER_MAC, 6);
    memcpy(th->src, mac, 6);
    th->ethertype = bswap16(BENCH_ETHERTYPE);
    th->cmd = CMD_RX_START;
    th->seq = bswap32(RX_WINDOW);
    th->param1 = bswap32(BULK_FRAMES);
    th->param2 = bswap32(BULK_FRAME_SZ);

    uint64_t t_rx0 = rdtsc_now();
    if (!send_reliable(dev, g_tx_buf, 64)) {
        return "rx_start send failed";
    }

    uint32_t rx_got = 0;
    uint32_t rx_since_credit = 0;
    uint64_t rx_deadline = t_rx0 + 15000000ULL * g_tsc_per_us;
    uint64_t last_rx_tsc = t_rx0;
    while (rx_got < BULK_FRAMES && rdtsc_now() < rx_deadline) {
        size_t n = udrv_net_recv_raw(dev, g_rx_buf, sizeof(g_rx_buf));
        if (n >= sizeof(struct bench_hdr)) {
            struct bench_hdr *rh = (struct bench_hdr *)g_rx_buf;
            if (bswap16(rh->ethertype) != BENCH_ETHERTYPE) {
                continue;
            }
            if (rh->cmd == CMD_RX_DATA) {
                last_rx_tsc = rdtsc_now();
                rx_got++;
                rx_since_credit++;
                if (rx_since_credit >= RX_CREDIT_STEP && rx_got < BULK_FRAMES) {
                    th->cmd = CMD_RX_CREDIT;
                    th->param1 = bswap32(rx_since_credit);
                    (void)send_reliable(dev, g_tx_buf, 64);
                    rx_since_credit = 0;
                }
            } else if (rh->cmd == CMD_RX_END) {
                break;
            }
        } else if (rdtsc_now() - last_rx_tsc > 100000ULL * g_tsc_per_us) {
            th->cmd = CMD_RX_CREDIT;
            th->param1 = bswap32(RX_CREDIT_STEP);
            (void)send_reliable(dev, g_tx_buf, 64);
            rx_since_credit = 0;
            last_rx_tsc = rdtsc_now();
        }
    }
    uint64_t rx_us = tsc_to_us(rdtsc_now() - t_rx0);
    if (rx_us == 0) rx_us = 1;
    if (rx_got == 0) {
        return "bulk rx received 0 frames";
    }

    uint64_t tx_mbs10 = ((uint64_t)peer_tx_cnt * BULK_FRAME_SZ * 10ULL) / tx_us;
    uint64_t rx_mbs10 = ((uint64_t)rx_got * BULK_FRAME_SZ * 10ULL) / rx_us;

    log_str("UDRV_BENCH_PASS mode=");
    log_str(mode_name);
    log_str(" init_ms=");
    log_u64(init_ms);
    log_str(" rtt_min_us=");
    log_u64(rtt_min);
    log_str(" rtt_p50_us=");
    log_u64(rtt_p50);
    log_str(" rtt_p99_us=");
    log_u64(rtt_p99);
    log_str(" tx_frames=");
    log_u64(peer_tx_cnt);
    log_str(" tx_us=");
    log_u64(tx_us);
    log_str(" tx_mbs=");
    log_fixed1(tx_mbs10);
    log_str(" rx_frames=");
    log_u64(rx_got);
    log_str(" rx_us=");
    log_u64(rx_us);
    log_str(" rx_mbs=");
    log_fixed1(rx_mbs10);
    log_str("\n");
    return NULL;
}

static const char *run_bench(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_BENCH_START");
    calibrate_clock(bs);

    uint8_t *snp_flag = NULL;
    size_t snp_flag_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\MODE_SNP",
                      &snp_flag, &snp_flag_len) == 0) {
        if (snp_flag) bs->FreePool(snp_flag);

        uint64_t t0 = rdtsc_now();
        struct udrv_net *dev = udrv_net_open_snp(bs, img, 0);
        if (!dev) {
            return "udrv_net_open_snp failed";
        }
        uint64_t init_ms = tsc_to_us(rdtsc_now() - t0) / 1000ULL;
        const char *err = run_workload(dev, "ovmf_native_snp", init_ms);
        udrv_net_close(dev);
        return err;
    }

    if (udrv_count_snp(bs) != 0) {
        (void)udrv_disconnect_snp_on_pci_net(bs, img);
    }
    if (udrv_count_snp(bs) != 0) {
        return "expected 0 OVMF SNP handles";
    }

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\DRIVER.UDRV",
                      &udrv_buf, &udrv_len) != 0) {
        return "failed to read DRIVER.UDRV";
    }

    uint64_t t_init0 = rdtsc_now();
    size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID,
                                    g_pci_devs, 64);
    struct udrv_pci_dev net_devs[64];
    size_t num_net = 0;
    for (size_t i = 0; i < num_devs; ++i) {
        if ((g_pci_devs[i].class_rev >> 24) == 0x02u) {
            net_devs[num_net++] = g_pci_devs[i];
        }
    }
    struct udrv_net *dev = udrv_net_open(bs, udrv_buf, udrv_len,
                                         num_net ? net_devs : g_pci_devs,
                                         num_net ? num_net : num_devs,
                                         NULL, NULL);
    bs->FreePool(udrv_buf);
    if (!dev) {
        return "udrv_net_open failed";
    }

    uint64_t link_deadline = udrv_net_now_ms(dev) + 5000ULL;
    while (!udrv_net_link_up(dev) && udrv_net_now_ms(dev) < link_deadline) {
        udrv_net_poll(dev);
        bs->Stall(1000);
    }
    if (!udrv_net_link_up(dev)) {
        udrv_net_close(dev);
        return "NIC link not up";
    }
    uint64_t init_ms = tsc_to_us(rdtsc_now() - t_init0) / 1000ULL;

    const char *err = run_workload(dev, "linux_udrv", init_ms);
    udrv_net_close(dev);
    return err;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    (void)bs->SetWatchdogTimer(0, 0, 0, NULL);

    const char *err = run_bench(ImageHandle, bs);
    if (err) {
        log_str("UDRV_BENCH_FAIL reason=");
        log_line(err);
    }

    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
