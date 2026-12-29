/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Pure-C libc-less UEFI WPA2-PSK Wi-Fi demo backed by upstream lwIP 2.2.1 (NO_SYS=1).
 *
 * Loads \EFI\UEFIDRV\SIM80211.UDRV, scans for "UEFI-Drivers-Lab", connects
 * with WPA2-PSK AES-CCMP, runs lwIP DHCPv4 + 3x lwIP ICMPv4 (raw_pcb) +
 * 32 KiB SHA-256 lwIP TCP/HTTP GET (tcp_pcb) over encrypted 802.11 Data frames.
 */
#include <stddef.h>
#include <stdint.h>

#include "uefi_drivers.h"
#include "efi_util.h"
#include "udrv_lwip.h"
#include "sha256.h"

extern int memcmp(const void *a, const void *b, size_t n);

static struct udrv_lwip g_net;
static struct udrv_pci_dev g_pci_devs[64];

static const char *run_demo(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    static const char target_ssid[] = "UEFI-Drivers-Lab";
    static const char target_pass[] = "uefi-wpa2-secret-2026";
    const size_t target_ssid_len = sizeof(target_ssid) - 1u;
    const size_t target_pass_len = sizeof(target_pass) - 1u;

    log_line("UDRV_WIFI_START");

    if (udrv_count_snp(bs) != 0) {
        return "expected 0 OVMF SNP handles";
    }

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\SIM80211.UDRV",
                      &udrv_buf, &udrv_len) != 0) {
        return "failed to read SIM80211.UDRV";
    }
    log_str("loaded_sim80211_bytes=");
    log_u64(udrv_len);
    log_str("\n");

    size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID,
                                    g_pci_devs, 64);
    if (num_devs == 0) {
        bs->FreePool(udrv_buf);
        return "no PCI devices found";
    }

    struct udrv_net *dev = udrv_net_open(bs, udrv_buf, udrv_len,
                                         g_pci_devs, num_devs,
                                         udrv_com1_logger, NULL);
    bs->FreePool(udrv_buf);
    if (!dev) {
        return "udrv_net_open failed for sim80211";
    }

    if (!udrv_net_is_wifi(dev)) {
        udrv_net_close(dev);
        return "driver did not advertise Wi-Fi capability";
    }

    /* 1. Active Wi-Fi scan */
    struct dde_wifi_bss bss_list[16];
    int32_t nbss = udrv_net_wifi_scan(dev, bss_list, 16);
    if (nbss <= 0) {
        udrv_net_close(dev);
        return "wifi_scan returned no BSS";
    }

    int target_idx = -1;
    for (int32_t i = 0; i < nbss && i < 16; ++i) {
        if (bss_list[i].ssid_len == target_ssid_len &&
            bss_list[i].security == DDE_WIFI_SEC_WPA2 &&
            memcmp(bss_list[i].ssid, target_ssid, target_ssid_len) == 0) {
            target_idx = (int)i;
            break;
        }
    }
    if (target_idx < 0) {
        udrv_net_close(dev);
        return "target WPA2 SSID not found in scan";
    }

    uint8_t target_bssid[6];
    for (int i = 0; i < 6; ++i) {
        target_bssid[i] = bss_list[target_idx].bssid[i];
    }

    /* 2. Open Auth -> Assoc -> WPA2-PSK 4-Way Handshake + AES-CCMP */
    if (udrv_net_wifi_connect(dev, target_ssid, target_ssid_len,
                              target_pass, target_pass_len) != 0) {
        udrv_net_close(dev);
        return "wifi_connect failed";
    }
    if (!udrv_net_link_up(dev)) {
        udrv_net_close(dev);
        return "wifi link not up after connect";
    }

    if (udrv_lwip_init(&g_net, bs, dev) != 0) {
        udrv_net_close(dev);
        return "udrv_lwip_init failed";
    }

    /* 3. lwIP DHCPv4 over AES-CCMP */
    if (udrv_lwip_dhcp(&g_net, 18000ULL) != 0) {
        udrv_net_close(dev);
        return "lwIP DHCPv4 over Wi-Fi timeout";
    }
    uint32_t local_ip = udrv_lwip_local_ip(&g_net);
    uint32_t ap_ip = udrv_lwip_gateway_ip(&g_net);
    if (ap_ip == 0) {
        ap_ip = UDRV_IP4(10, 88, 0, 1);
    }
    uint32_t dns_ip = udrv_lwip_dns_ip(&g_net);
    if (dns_ip == 0) {
        dns_ip = ap_ip;
        udrv_lwip_set_dns(dns_ip);
    }

    /* 3b. lwIP DNS A-record lookup over AES-CCMP encrypted Wi-Fi */
    uint32_t target_ip = 0;
    if (udrv_lwip_dns_resolve(&g_net, "payload.uefi.test", &target_ip, 5000ULL) != 0) {
        udrv_net_close(dev);
        return "lwIP DNS resolve payload.uefi.test over Wi-Fi failed";
    }
    if (target_ip != ap_ip) {
        udrv_net_close(dev);
        return "lwIP DNS resolved payload.uefi.test to unexpected IP";
    }
    log_str("dns_resolved host=payload.uefi.test ip=");
    log_ip(target_ip);
    log_str("\n");

    /* 4. 3x lwIP ICMPv4 Echo over AES-CCMP */
    static const uint8_t ping_data[] = "uefi-drivers-lwip-wpa2";
    uint32_t icmp_ok = 0;
    for (uint16_t seq = 1; seq <= 3; ++seq) {
        if (udrv_lwip_icmp_ping(&g_net, target_ip, 0x8021u, seq,
                                ping_data, sizeof(ping_data) - 1u, 3000ULL) != 0) {
            udrv_net_close(dev);
            return "lwIP ICMP over encrypted Wi-Fi timeout";
        }
        icmp_ok++;
    }

    /* 5. 32 KiB lwIP TCP/HTTP GET over AES-CCMP & SHA-256 verification */
    size_t resp_cap = 38u * 1024u;
    void *resp_mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, resp_cap, &resp_mem)) || !resp_mem) {
        udrv_net_close(dev);
        return "AllocatePool for HTTP response failed";
    }
    uint8_t *resp_buf = (uint8_t *)resp_mem;
    size_t resp_len = 0;

    int hrc = udrv_lwip_http_get(&g_net, target_ip, 8080u,
                                 "payload.uefi.test", "/wifi-payload",
                                 resp_buf, resp_cap, &resp_len, 15000ULL);
    if (hrc != 0) {
        bs->FreePool(resp_mem);
        udrv_net_close(dev);
        return "lwIP HTTP GET over Wi-Fi failed";
    }

    size_t body_len = 0;
    const uint8_t *body = udrv_lwip_http_find_body(resp_buf, resp_len, &body_len);
    if (!body || body_len != 32768u) {
        bs->FreePool(resp_mem);
        udrv_net_close(dev);
        return "HTTP body length != 32768";
    }

    char sha_hex[65];
    udrv_sha256_hex(body, body_len, sha_hex);
    bs->FreePool(resp_mem);

    struct dde_wifi_status wst;
    wst.tx_frames = 0;
    wst.rx_frames = 0;
    (void)udrv_net_wifi_status(dev, &wst);

    udrv_net_close(dev);

    log_str("UDRV_WIFI_PASS ssid=");
    log_str(target_ssid);
    log_str(" bssid=");
    log_mac(target_bssid);
    log_str(" ip=");
    log_ip(local_ip);
    log_str(" icmp=");
    log_u64(icmp_ok);
    log_str("/3 tcp_bytes=");
    log_u64(body_len);
    log_str(" sha256=");
    log_str(sha_hex);
    log_str(" tx80211=");
    log_u64(wst.tx_frames);
    log_str(" rx80211=");
    log_u64(wst.rx_frames);
    log_str("\n");

    return NULL;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    (void)bs->SetWatchdogTimer(0, 0, 0, NULL);

    const char *err = run_demo(ImageHandle, bs);
    if (err) {
        log_str("UDRV_WIFI_FAIL reason=");
        log_line(err);
    }

    bs->Stall(100000); /* 100 ms */
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
