/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C libc-less UEFI L2 Wire-Speed & Latency Benchmark.
 */
#include "uefi_drivers.h"
#include "efi_util.h"

#define BENCH_ETHERTYPE 0x88B6u
enum {
    CMD_PING = 1, CMD_PONG, CMD_TX_DATA, CMD_TX_DONE, CMD_TX_ACK,
    CMD_RX_START, CMD_RX_DATA, CMD_RX_CREDIT, CMD_RX_END
};
enum {
    RTT_WARMUP = 20, RTT_ITERS = 1000,
    BULK_FRAMES = 16384, BULK_FRAME_SZ = 1500,
    RX_WINDOW = 32, RX_CREDIT_STEP = 16
};

struct __attribute__((packed)) bench_hdr {
    uint8_t  dst[6], src[6];
    uint16_t ethertype;
    uint8_t  cmd, pad[3];
    uint32_t seq, param1, param2;
};

static const uint8_t PEER_MAC[6] = { 0x02, 0xbe, 0x4c, 0x00, 0x00, 0x01 };
static uint64_t g_tsc_per_us = 1;
static uint64_t g_rtts[RTT_ITERS];
static uint8_t  g_tx_buf[2048], g_rx_buf[2048];
static struct udrv_pci_dev g_pci_devs[64];

static inline uint16_t bswap16(uint16_t v) { return (uint16_t)((v << 8) | (v >> 8)); }
static inline uint32_t bswap32(uint32_t v) { return __builtin_bswap32(v); }

static inline uint64_t rdtsc_now(void)
{
    uint32_t lo = 0, hi = 0;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static inline uint64_t tsc_to_us(uint64_t ticks) { return ticks / g_tsc_per_us; }

static void init_hdr(struct bench_hdr *h, const uint8_t mac[6], uint8_t cmd,
                     uint32_t seq, uint32_t p1, uint32_t p2)
{
    memcpy(h->dst, PEER_MAC, 6);
    memcpy(h->src, mac, 6);
    h->ethertype = bswap16(BENCH_ETHERTYPE);
    h->cmd = cmd;
    h->seq = bswap32(seq);
    h->param1 = bswap32(p1);
    h->param2 = bswap32(p2);
}

static int send_reliable(struct udrv_net *dev, const uint8_t *buf, size_t len)
{
    for (int tries = 0; tries < 200000; ++tries) {
        if (udrv_net_send_raw(dev, buf, len)) return 1;
        udrv_net_poll(dev);
    }
    return 0;
}

static int recv_bench_hdr(struct udrv_net *dev, struct bench_hdr **out)
{
    size_t n = udrv_net_recv_raw(dev, g_rx_buf, sizeof(g_rx_buf));
    if (n < sizeof(struct bench_hdr)) return 0;
    struct bench_hdr *h = (struct bench_hdr *)g_rx_buf;
    if (bswap16(h->ethertype) != BENCH_ETHERTYPE) return 0;
    *out = h;
    return 1;
}

static const char *bench_rtt(struct udrv_net *dev, const uint8_t mac[6])
{
    memset(g_tx_buf, 0, 64);
    for (uint32_t i = 0; i < RTT_WARMUP + RTT_ITERS; ++i) {
        init_hdr((struct bench_hdr *)g_tx_buf, mac, CMD_PING, i, 0, 0);
        uint64_t t0 = rdtsc_now();
        if (!send_reliable(dev, g_tx_buf, 64)) return "ping send failed";

        uint64_t deadline = t0 + 2000000ULL * g_tsc_per_us;
        int got = 0;
        while (rdtsc_now() < deadline) {
            struct bench_hdr *rh = NULL;
            if (recv_bench_hdr(dev, &rh) && rh->cmd == CMD_PONG && bswap32(rh->seq) == i) {
                if (i >= RTT_WARMUP) g_rtts[i - RTT_WARMUP] = tsc_to_us(rdtsc_now() - t0);
                got = 1;
                break;
            }
        }
        if (!got) return "ping timeout";
    }
    for (size_t i = 1; i < RTT_ITERS; ++i) {
        uint64_t key = g_rtts[i];
        size_t j = i;
        while (j > 0 && g_rtts[j - 1] > key) { g_rtts[j] = g_rtts[j - 1]; --j; }
        g_rtts[j] = key;
    }
    return NULL;
}

static const char *bench_bulk_tx(struct udrv_net *dev, const uint8_t mac[6],
                                 uint32_t *out_cnt, uint64_t *out_us)
{
    memset(g_tx_buf, 0x5A, BULK_FRAME_SZ);
    struct bench_hdr *th = (struct bench_hdr *)g_tx_buf;
    init_hdr(th, mac, CMD_TX_DATA, 0, 0, 0);

    uint64_t t0 = rdtsc_now();
    for (uint32_t i = 0; i < BULK_FRAMES; ++i) {
        th->seq = bswap32(i);
        if (!send_reliable(dev, g_tx_buf, BULK_FRAME_SZ)) return "bulk tx failed";
        if (!udrv_net_is_native_snp(dev) && (i & 31u) == 31u) udrv_net_poll(dev);
    }
    uint64_t t_end = rdtsc_now();
    init_hdr(th, mac, CMD_TX_DONE, BULK_FRAMES, 0, 0);
    if (!send_reliable(dev, g_tx_buf, 64)) return "tx_done send failed";

    uint64_t deadline = rdtsc_now() + 5000000ULL * g_tsc_per_us;
    uint64_t next_resend = rdtsc_now() + 50000ULL * g_tsc_per_us;
    while (rdtsc_now() < deadline) {
        struct bench_hdr *rh = NULL;
        if (recv_bench_hdr(dev, &rh) && rh->cmd == CMD_TX_ACK) {
            uint64_t local_us = tsc_to_us(t_end - t0);
            uint64_t peer_us = bswap32(rh->param2);
            *out_cnt = bswap32(rh->param1);
            *out_us = peer_us > local_us ? peer_us : (local_us ? local_us : 1);
            return NULL;
        }
        if (rdtsc_now() >= next_resend) {
            (void)send_reliable(dev, g_tx_buf, 64);
            next_resend = rdtsc_now() + 50000ULL * g_tsc_per_us;
        }
    }
    return "tx_ack timeout";
}

static const char *bench_bulk_rx(struct udrv_net *dev, const uint8_t mac[6],
                                 uint32_t *out_cnt, uint64_t *out_us)
{
    memset(g_tx_buf, 0, 64);
    struct bench_hdr *th = (struct bench_hdr *)g_tx_buf;
    init_hdr(th, mac, CMD_RX_START, RX_WINDOW, BULK_FRAMES, BULK_FRAME_SZ);

    uint64_t t0 = rdtsc_now(), last_rx = t0;
    if (!send_reliable(dev, g_tx_buf, 64)) return "rx_start send failed";

    uint32_t got = 0, since_credit = 0;
    uint64_t deadline = t0 + 15000000ULL * g_tsc_per_us;
    while (got < BULK_FRAMES && rdtsc_now() < deadline) {
        struct bench_hdr *rh = NULL;
        if (recv_bench_hdr(dev, &rh)) {
            if (rh->cmd == CMD_RX_DATA) {
                last_rx = rdtsc_now();
                got++;
                if (++since_credit >= RX_CREDIT_STEP && got < BULK_FRAMES) {
                    init_hdr(th, mac, CMD_RX_CREDIT, 0, since_credit, 0);
                    (void)send_reliable(dev, g_tx_buf, 64);
                    since_credit = 0;
                }
            } else if (rh->cmd == CMD_RX_END) {
                break;
            }
        } else if (rdtsc_now() - last_rx > 100000ULL * g_tsc_per_us) {
            init_hdr(th, mac, CMD_RX_CREDIT, 0, RX_CREDIT_STEP, 0);
            (void)send_reliable(dev, g_tx_buf, 64);
            since_credit = 0;
            last_rx = rdtsc_now();
        }
    }
    if (got == 0) return "bulk rx received 0 frames";
    uint64_t us = tsc_to_us(rdtsc_now() - t0);
    *out_cnt = got;
    *out_us = us ? us : 1;
    return NULL;
}

static void log_fixed1(uint64_t tenths)
{
    log_u64(tenths / 10ULL);
    com1_write_byte('.');
    log_u64(tenths % 10ULL);
}

static const char *run_workload(struct udrv_net *dev, const char *mode_name, uint64_t init_ms)
{
    uint8_t mac[6];
    udrv_net_mac(dev, mac);

    uint32_t tx_cnt = 0, rx_cnt = 0;
    uint64_t tx_us = 1, rx_us = 1;
    const char *err = bench_rtt(dev, mac);
    if (!err) err = bench_bulk_tx(dev, mac, &tx_cnt, &tx_us);
    if (!err) err = bench_bulk_rx(dev, mac, &rx_cnt, &rx_us);
    if (err) return err;

    log_str("UDRV_BENCH_PASS mode="); log_str(mode_name);
    log_str(" init_ms="); log_u64(init_ms);
    log_str(" rtt_min_us="); log_u64(g_rtts[0]);
    log_str(" rtt_p50_us="); log_u64(g_rtts[RTT_ITERS / 2]);
    log_str(" rtt_p99_us="); log_u64(g_rtts[(RTT_ITERS * 99) / 100]);
    log_str(" tx_frames="); log_u64(tx_cnt);
    log_str(" tx_us="); log_u64(tx_us);
    log_str(" tx_mbs="); log_fixed1(((uint64_t)tx_cnt * BULK_FRAME_SZ * 10ULL) / tx_us);
    log_str(" rx_frames="); log_u64(rx_cnt);
    log_str(" rx_us="); log_u64(rx_us);
    log_str(" rx_mbs="); log_fixed1(((uint64_t)rx_cnt * BULK_FRAME_SZ * 10ULL) / rx_us);
    log_str("\n");
    return NULL;
}

static const char *run_bench(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_BENCH_START");
    uint64_t c0 = rdtsc_now();
    bs->Stall(20000);
    g_tsc_per_us = (rdtsc_now() - c0) / 20000ULL;
    if (!g_tsc_per_us) g_tsc_per_us = 1;

    uint8_t *buf = NULL;
    size_t len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\MODE_SNP", &buf, &len) == 0) {
        if (buf) bs->FreePool(buf);
        uint64_t t0 = rdtsc_now();
        struct udrv_net *dev = udrv_net_open_snp(bs, img, 0);
        if (!dev) return "udrv_net_open_snp failed";
        const char *err = run_workload(dev, "ovmf_native_snp", tsc_to_us(rdtsc_now() - t0) / 1000ULL);
        udrv_net_close(dev);
        return err;
    }

    if (udrv_count_snp(bs) != 0 && udrv_disconnect_snp_on_pci_net(bs, img) != 0) {
        return "expected 0 OVMF SNP handles";
    }
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\DRIVER.UDRV", &buf, &len) != 0) {
        return "failed to read DRIVER.UDRV";
    }

    uint64_t t0 = rdtsc_now();
    size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID, g_pci_devs, 64);
    struct udrv_pci_dev net_devs[64];
    size_t num_net = 0;
    for (size_t i = 0; i < num_devs; ++i) {
        if ((g_pci_devs[i].class_rev >> 24) == 0x02u) net_devs[num_net++] = g_pci_devs[i];
    }
    struct udrv_net *dev = udrv_net_open(bs, buf, len, num_net ? net_devs : g_pci_devs,
                                         num_net ? num_net : num_devs, NULL, NULL);
    bs->FreePool(buf);
    if (!dev) return "udrv_net_open failed";

    uint64_t link_deadline = udrv_net_now_ms(dev) + 5000ULL;
    while (!udrv_net_link_up(dev) && udrv_net_now_ms(dev) < link_deadline) {
        udrv_net_poll(dev);
        bs->Stall(1000);
    }
    const char *err = udrv_net_link_up(dev)
        ? run_workload(dev, "linux_udrv", tsc_to_us(rdtsc_now() - t0) / 1000ULL)
        : "NIC link not up";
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
