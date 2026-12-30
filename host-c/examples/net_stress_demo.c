/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C UEFI Ethernet bidirectional RW + hostile-storm stress demo.
 *
 * Exercises:
 *   - Phase 1 (port 9001): 2 MiB sustained TCP RX download under hostile L2/L3 storm
 *   - Phase 2 (port 9002): 2 MiB sustained TCP TX upload (verified by peer SHA-256)
 *   - Phase 3 (port 9003): 512 KiB simultaneous full-duplex bidirectional RW echo
 */
#include "uefi_drivers.h"
#include "efi_util.h"
#include "udrv_lwip.h"

static struct udrv_lwip g_net;
static struct udrv_pci_dev g_pci_devs[64];

#define STRESS_RX_BYTES   (2u * 1024u * 1024u)
#define STRESS_TX_BYTES   (2u * 1024u * 1024u)
#define STRESS_ECHO_BYTES (512u * 1024u)

static void gen_tx_pattern(size_t offset, uint8_t *buf, size_t len, void *ctx)
{
    uint8_t salt = ctx ? *(const uint8_t *)ctx : 0x5Au;
    for (size_t i = 0; i < len; ++i) {
        size_t pos = offset + i;
        buf[i] = (uint8_t)(((pos * 131u) ^ (pos >> 7) ^ salt) & 0xFFu);
    }
}

static const char *run_stress(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_NET_STRESS_START");

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\DRIVER.UDRV",
                      &udrv_buf, &udrv_len) != 0) {
        return "failed to read DRIVER.UDRV";
    }

    size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID, g_pci_devs, 64);
    struct udrv_net *dev = num_devs
        ? udrv_net_open(bs, udrv_buf, udrv_len, g_pci_devs, num_devs, udrv_com1_logger, NULL)
        : NULL;
    bs->FreePool(udrv_buf);
    if (!dev) return "udrv_net_open failed";

    if (udrv_lwip_init(&g_net, bs, dev) != 0) {
        udrv_net_close(dev);
        return "udrv_lwip_init failed";
    }
    if (udrv_lwip_dhcp(&g_net, 15000ULL) != 0) {
        udrv_net_close(dev);
        return "DHCP timeout";
    }
    uint32_t gw = udrv_lwip_gateway_ip(&g_net);
    if (gw == 0) gw = UDRV_IP4(10, 77, 0, 1);

    /* Phase 1: 2 MiB RX bulk download under hostile L2/L3 storm */
    char rx_sha[65];
    size_t tx_done = 0, rx_done = 0;
    int rc = udrv_lwip_tcp_stream_rw(&g_net, gw, 9001u, 0, NULL, NULL,
                                     STRESS_RX_BYTES, rx_sha, &tx_done, &rx_done, 45000ULL);
    if (rc != 0 || rx_done != STRESS_RX_BYTES) {
        log_str("phase1_fail rc="); log_i64(rc); log_str(" rx="); log_u64(rx_done); log_str("\n");
        udrv_net_close(dev);
        return "phase 1 bulk RX failed";
    }

    /* Phase 2: 2 MiB TX bulk upload (peer hashes & verifies every byte) */
    uint8_t tx_salt = 0x3Cu;
    char tx_ack_sha[65];
    rc = udrv_lwip_tcp_stream_rw(&g_net, gw, 9002u,
                                 STRESS_TX_BYTES, gen_tx_pattern, &tx_salt,
                                 4u, tx_ack_sha, &tx_done, &rx_done, 45000ULL);
    if (rc != 0 || tx_done != STRESS_TX_BYTES) {
        log_str("phase2_fail rc="); log_i64(rc); log_str(" tx="); log_u64(tx_done); log_str("\n");
        udrv_net_close(dev);
        return "phase 2 bulk TX failed";
    }

    /* Phase 3: 512 KiB simultaneous full-duplex RW echo */
    uint8_t echo_salt = 0xA7u;
    char echo_sha[65];
    rc = udrv_lwip_tcp_stream_rw(&g_net, gw, 9003u,
                                 STRESS_ECHO_BYTES, gen_tx_pattern, &echo_salt,
                                 STRESS_ECHO_BYTES, echo_sha, &tx_done, &rx_done, 45000ULL);
    if (rc != 0 || tx_done != STRESS_ECHO_BYTES || rx_done != STRESS_ECHO_BYTES) {
        log_str("phase3_fail rc="); log_i64(rc);
        log_str(" tx="); log_u64(tx_done); log_str(" rx="); log_u64(rx_done); log_str("\n");
        udrv_net_close(dev);
        return "phase 3 full-duplex echo failed";
    }

    uint64_t rx_frames = 0, tx_frames = 0;
    udrv_net_stats(dev, &rx_frames, &tx_frames);

    log_str("UDRV_NET_STRESS_PASS rx_bytes="); log_u64(STRESS_RX_BYTES);
    log_str(" tx_bytes="); log_u64(STRESS_TX_BYTES);
    log_str(" echo_bytes="); log_u64(STRESS_ECHO_BYTES);
    log_str(" rx_sha256="); log_str(rx_sha);
    log_str(" echo_sha256="); log_str(echo_sha);
    log_str(" rx_frames="); log_u64(rx_frames);
    log_str(" tx_frames="); log_u64(tx_frames);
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
        log_str("UDRV_NET_STRESS_FAIL reason=");
        log_line(err);
    }
    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
