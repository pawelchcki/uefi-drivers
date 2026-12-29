/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C libc-less UEFI WPA2-PSK Wi-Fi demo backed by upstream lwIP 2.2.1 (NO_SYS=1).
 */
#include "uefi_drivers.h"
#include "efi_util.h"
#include "udrv_lwip.h"
#include "sha256.h"

static struct udrv_lwip g_net;
static struct udrv_pci_dev g_pci_devs[64];

static const char TARGET_SSID[] = "UEFI-Drivers-Lab";
static const char TARGET_PASS[] = "uefi-wpa2-secret-2026";

static const char *connect_wpa2_ap(struct udrv_net *dev, uint8_t out_bssid[6])
{
    if (!udrv_net_is_wifi(dev)) return "driver did not advertise Wi-Fi capability";

    struct dde_wifi_bss bss[16];
    int32_t nbss = udrv_net_wifi_scan(dev, bss, 16);
    if (nbss <= 0) return "wifi_scan returned no BSS";

    const size_t ssid_len = sizeof(TARGET_SSID) - 1u;
    int found = 0;
    for (int32_t i = 0; i < nbss && i < 16; ++i) {
        if (bss[i].ssid_len == ssid_len && bss[i].security == DDE_WIFI_SEC_WPA2 &&
            memcmp(bss[i].ssid, TARGET_SSID, ssid_len) == 0) {
            memcpy(out_bssid, bss[i].bssid, 6);
            found = 1;
            break;
        }
    }
    if (!found) return "target WPA2 SSID not found in scan";

    if (udrv_net_wifi_connect(dev, TARGET_SSID, ssid_len,
                              TARGET_PASS, sizeof(TARGET_PASS) - 1u) != 0) {
        return "wifi_connect failed";
    }
    return udrv_net_link_up(dev) ? NULL : "wifi link not up after connect";
}

static const char *verify_wifi_network(EFI_BOOT_SERVICES *bs, struct udrv_net *dev,
                                       const uint8_t target_bssid[6])
{
    if (udrv_lwip_init(&g_net, bs, dev) != 0) return "udrv_lwip_init failed";
    if (udrv_lwip_dhcp(&g_net, 18000ULL) != 0) return "lwIP DHCPv4 over Wi-Fi timeout";

    uint32_t local_ip = udrv_lwip_local_ip(&g_net);
    uint32_t ap_ip = udrv_lwip_gateway_ip(&g_net);
    if (ap_ip == 0) ap_ip = UDRV_IP4(10, 88, 0, 1);
    if (udrv_lwip_dns_ip(&g_net) == 0) udrv_lwip_set_dns(ap_ip);

    uint32_t target_ip = 0;
    if (udrv_lwip_dns_resolve(&g_net, "payload.uefi.test", &target_ip, 5000ULL) != 0 ||
        target_ip != ap_ip) {
        return "lwIP DNS resolve payload.uefi.test over Wi-Fi failed";
    }
    log_str("dns_resolved host=payload.uefi.test ip="); log_ip(target_ip); log_str("\n");

    static const uint8_t ping_data[] = "uefi-drivers-lwip-wpa2";
    for (uint16_t seq = 1; seq <= 3; ++seq) {
        if (udrv_lwip_icmp_ping(&g_net, target_ip, 0x8021u, seq,
                                ping_data, sizeof(ping_data) - 1u, 3000ULL) != 0) {
            return "lwIP ICMP over encrypted Wi-Fi timeout";
        }
    }

    size_t resp_cap = 38u * 1024u, resp_len = 0, body_len = 0;
    void *resp_mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, resp_cap, &resp_mem)) || !resp_mem) {
        return "AllocatePool for HTTP response failed";
    }
    int hrc = udrv_lwip_http_get(&g_net, target_ip, 8080u, "payload.uefi.test", "/wifi-payload",
                                 (uint8_t *)resp_mem, resp_cap, &resp_len, 15000ULL);
    const uint8_t *body = (hrc == 0)
        ? udrv_lwip_http_find_body((const uint8_t *)resp_mem, resp_len, &body_len)
        : NULL;
    if (!body || body_len != 32768u) {
        bs->FreePool(resp_mem);
        return hrc != 0 ? "lwIP HTTP GET over Wi-Fi failed" : "HTTP body length != 32768";
    }

    char sha_hex[65];
    udrv_sha256_hex(body, body_len, sha_hex);
    bs->FreePool(resp_mem);

    struct dde_wifi_status wst = { 0 };
    (void)udrv_net_wifi_status(dev, &wst);

    log_str("UDRV_WIFI_PASS ssid="); log_str(TARGET_SSID);
    log_str(" bssid="); log_mac(target_bssid);
    log_str(" ip="); log_ip(local_ip);
    log_str(" icmp=3/3 tcp_bytes="); log_u64(body_len);
    log_str(" sha256="); log_str(sha_hex);
    log_str(" tx80211="); log_u64(wst.tx_frames);
    log_str(" rx80211="); log_u64(wst.rx_frames); log_str("\n");
    return NULL;
}

static const char *run_demo(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_WIFI_START");
    if (udrv_count_snp(bs) != 0) return "expected 0 OVMF SNP handles";

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\SIM80211.UDRV",
                      &udrv_buf, &udrv_len) != 0) {
        return "failed to read SIM80211.UDRV";
    }
    log_str("loaded_sim80211_bytes="); log_u64(udrv_len); log_str("\n");

    size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID, g_pci_devs, 64);
    struct udrv_net *dev = num_devs
        ? udrv_net_open(bs, udrv_buf, udrv_len, g_pci_devs, num_devs, udrv_com1_logger, NULL)
        : NULL;
    bs->FreePool(udrv_buf);
    if (!dev) return num_devs ? "udrv_net_open failed for sim80211" : "no PCI devices found";

    uint8_t target_bssid[6];
    const char *err = connect_wpa2_ap(dev, target_bssid);
    if (!err) err = verify_wifi_network(bs, dev, target_bssid);
    udrv_net_close(dev);
    return err;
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
    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
