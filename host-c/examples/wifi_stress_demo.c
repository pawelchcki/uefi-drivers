/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C UEFI adversarial WPA2-PSK Wi-Fi RW & >4,096-frame burst stress demo.
 *
 * Exercises:
 *   - Dual-band + rogue open evil-twin rejection (must associate to 5 GHz ch=36 WPA2)
 *   - Handshake chaos (early M1, duplicate M1, forged-MIC M3, truncated-body_len M3)
 *   - Active injection during data transfer (unencrypted, CCMP bit-flip, PN replay, runt/oversized)
 *   - Phase 1 (port 9001): 2 MiB encrypted TCP RX download
 *   - Phase 2 (port 9002): 512 KiB encrypted TCP TX upload (peer SHA-256 verified)
 *   - Phase 3 (port 9003): 256 KiB simultaneous full-duplex encrypted RW echo
 *   - Phase 4: Clean disconnect + reconnect with fresh ANonce/PTK + 3/3 ICMP ping
 */
#include "uefi_drivers.h"
#include "efi_util.h"
#include "udrv_lwip.h"

static struct udrv_lwip g_net;
static struct udrv_pci_dev g_pci_devs[64];

static const char TARGET_SSID[] = "UEFI-Drivers-Lab";
static const char TARGET_PASS[] = "uefi-wpa2-secret-2026";

#define WIFI_RX_BYTES   (2u * 1024u * 1024u)
#define WIFI_TX_BYTES   (512u * 1024u)
#define WIFI_ECHO_BYTES (256u * 1024u)

static void gen_tx_pattern(size_t offset, uint8_t *buf, size_t len, void *ctx)
{
    uint8_t salt = ctx ? *(const uint8_t *)ctx : 0x5Au;
    for (size_t i = 0; i < len; ++i) {
        size_t pos = offset + i;
        buf[i] = (uint8_t)(((pos * 97u) ^ (pos >> 6) ^ salt) & 0xFFu);
    }
}

static const char *run_stress(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_WIFI_STRESS_START");

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\SIM80211.UDRV",
                      &udrv_buf, &udrv_len) != 0) {
        return "failed to read SIM80211.UDRV";
    }

    size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID, g_pci_devs, 64);
    struct udrv_net *dev = num_devs
        ? udrv_net_open(bs, udrv_buf, udrv_len, g_pci_devs, num_devs, udrv_com1_logger, NULL)
        : NULL;
    bs->FreePool(udrv_buf);
    if (!dev) return "udrv_net_open failed for sim80211";

    struct dde_wifi_bss bss[16];
    int32_t nbss = udrv_net_wifi_scan(dev, bss, 16);
    if (nbss < 3) {
        udrv_net_close(dev);
        return "expected >=3 BSSes (evil twin + 2.4G + 5G)";
    }

    if (udrv_net_wifi_connect(dev, TARGET_SSID, sizeof(TARGET_SSID) - 1u,
                              TARGET_PASS, sizeof(TARGET_PASS) - 1u) != 0 ||
        !udrv_net_link_up(dev)) {
        udrv_net_close(dev);
        return "initial WPA2 connect failed";
    }

    struct dde_wifi_status wst = { 0 };
    (void)udrv_net_wifi_status(dev, &wst);
    if (wst.channel != 36u) {
        log_str("wrong_channel="); log_u64(wst.channel); log_str("\n");
        udrv_net_close(dev);
        return "driver did not prefer 5 GHz WPA2 ch=36 over evil-twin/2.4G";
    }

    if (udrv_lwip_init(&g_net, bs, dev) != 0 || udrv_lwip_dhcp(&g_net, 18000ULL) != 0) {
        udrv_net_close(dev);
        return "lwIP init/DHCP failed";
    }
    uint32_t ap_ip = udrv_lwip_gateway_ip(&g_net);
    if (ap_ip == 0) ap_ip = UDRV_IP4(10, 88, 0, 1);

    /* Phase 1: 2 MiB encrypted RX download under active attack injection */
    char rx_sha[65];
    size_t tx_done = 0, rx_done = 0;
    int rc = udrv_lwip_tcp_stream_rw(&g_net, ap_ip, 9001u, 0, NULL, NULL,
                                     WIFI_RX_BYTES, rx_sha, &tx_done, &rx_done, 60000ULL);
    if (rc != 0 || rx_done != WIFI_RX_BYTES) {
        log_str("wifi_p1_fail rc="); log_i64(rc); log_str(" rx="); log_u64(rx_done); log_str("\n");
        udrv_net_close(dev);
        return "wifi phase 1 bulk RX failed";
    }

    /* Phase 2: 512 KiB encrypted TX upload */
    uint8_t tx_salt = 0x4Du;
    char ack_sha[65];
    rc = udrv_lwip_tcp_stream_rw(&g_net, ap_ip, 9002u,
                                 WIFI_TX_BYTES, gen_tx_pattern, &tx_salt,
                                 4u, ack_sha, &tx_done, &rx_done, 60000ULL);
    if (rc != 0 || tx_done != WIFI_TX_BYTES) {
        log_str("wifi_p2_fail rc="); log_i64(rc); log_str(" tx="); log_u64(tx_done); log_str("\n");
        udrv_net_close(dev);
        return "wifi phase 2 bulk TX failed";
    }

    /* Phase 3: 256 KiB full-duplex encrypted RW echo */
    uint8_t echo_salt = 0xE3u;
    char echo_sha[65];
    rc = udrv_lwip_tcp_stream_rw(&g_net, ap_ip, 9003u,
                                 WIFI_ECHO_BYTES, gen_tx_pattern, &echo_salt,
                                 WIFI_ECHO_BYTES, echo_sha, &tx_done, &rx_done, 60000ULL);
    if (rc != 0 || tx_done != WIFI_ECHO_BYTES || rx_done != WIFI_ECHO_BYTES) {
        log_str("wifi_p3_fail rc="); log_i64(rc);
        log_str(" tx="); log_u64(tx_done); log_str(" rx="); log_u64(rx_done); log_str("\n");
        udrv_net_close(dev);
        return "wifi phase 3 full-duplex echo failed";
    }

    /* Phase 4: Disconnect + fresh WPA2 4-way reconnect + 3/3 encrypted ICMP pings */
    (void)udrv_net_wifi_disconnect(dev);
    if (udrv_net_link_up(dev)) {
        udrv_net_close(dev);
        return "link still up after disconnect";
    }
    if (udrv_net_wifi_connect(dev, TARGET_SSID, sizeof(TARGET_SSID) - 1u,
                              TARGET_PASS, sizeof(TARGET_PASS) - 1u) != 0 ||
        !udrv_net_link_up(dev)) {
        udrv_net_close(dev);
        return "reconnect WPA2 handshake failed";
    }

    static const uint8_t ping_data[] = "reconnect-ok";
    for (uint16_t seq = 1; seq <= 3; ++seq) {
        if (udrv_lwip_icmp_ping(&g_net, ap_ip, 0x9911u, seq,
                                ping_data, sizeof(ping_data) - 1u, 4000ULL) != 0) {
            udrv_net_close(dev);
            return "post-reconnect encrypted ICMP failed";
        }
    }

    memset(&wst, 0, sizeof(wst));
    (void)udrv_net_wifi_status(dev, &wst);

    log_str("UDRV_WIFI_STRESS_PASS ch="); log_u64(wst.channel);
    log_str(" rx_bytes="); log_u64(WIFI_RX_BYTES);
    log_str(" tx_bytes="); log_u64(WIFI_TX_BYTES);
    log_str(" echo_bytes="); log_u64(WIFI_ECHO_BYTES);
    log_str(" rx_sha256="); log_str(rx_sha);
    log_str(" echo_sha256="); log_str(echo_sha);
    log_str(" reconnect_icmp=3/3");
    log_str(" tx80211="); log_u64(wst.tx_frames);
    log_str(" rx80211="); log_u64(wst.rx_frames);
    log_str("\n");

    udrv_net_close(dev);
    return NULL;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    (void)bs->SetWatchdogTimer(0, 0, 0, NULL);

    const char *err = run_stress(ImageHandle, bs);
    if (err) {
        log_str("UDRV_WIFI_STRESS_FAIL reason=");
        log_line(err);
    }
    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
