/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C libc-less UEFI Ethernet demo backed by upstream lwIP 2.2.1 (NO_SYS=1).
 * Supports both Linux .udrv drivers and native UEFI SNP (auto-fallback or MODE_SNP).
 */
#include "uefi_drivers.h"
#include "efi_util.h"
#include "udrv_lwip.h"
#include "sha256.h"

static struct udrv_lwip g_net;
static struct udrv_pci_dev g_pci_devs[64];

static int esp_flag_exists(EFI_BOOT_SERVICES *bs, EFI_HANDLE img, const CHAR16 *path)
{
    uint8_t *buf = NULL;
    size_t len = 0;
    if (read_esp_file(bs, img, path, &buf, &len) != 0) return 0;
    if (buf) bs->FreePool(buf);
    return 1;
}

static const char *run_loadonly(EFI_HANDLE img, EFI_BOOT_SERVICES *bs,
                                const uint8_t *udrv_buf, size_t udrv_len)
{
    struct udrv_module *mod = udrv_module_load(bs, udrv_buf, udrv_len,
                                               udrv_com1_logger, NULL, NULL, NULL);
    if (!mod) return "udrv_module_load failed";

    uint32_t drivers = udrv_module_driver_count(mod);
    int is_wifi = udrv_module_is_wifi(mod);
    struct udrv_pci_dev non_match;
    const char *err = NULL;

    if (drivers == 0u) {
        err = "expected driver_count >= 1";
    } else if (udrv_pci_find(bs, img, 0x8086u, 0x100eu, &non_match, 1) != 1u) {
        err = "expected QEMU 8086:100e PCI device";
    } else {
        int32_t rc = udrv_module_try_probe(mod, &non_match);
        if (rc != -19) {
            err = "expected -ENODEV (-19) for non-matching PCI device";
        } else {
            log_str("UDRV_ETH_LOAD_PASS bytes="); log_u64(udrv_len);
            log_str(" drivers="); log_u64(drivers);
            log_str(" is_wifi="); log_u64((uint64_t)is_wifi);
            log_str(" non_match_rc="); log_i64(rc); log_str("\n");
        }
    }
    udrv_module_shutdown(mod);
    return err;
}

static struct udrv_net *open_udrv_device(EFI_HANDLE img, EFI_BOOT_SERVICES *bs,
                                         const uint8_t *udrv_buf, size_t udrv_len,
                                         const char **err_out)
{
    size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID, g_pci_devs, 64);
    if (num_devs == 0) {
        *err_out = "no PCI devices found";
        return NULL;
    }
    struct udrv_pci_dev net_devs[64];
    size_t num_net = 0;
    for (size_t i = 0; i < num_devs; ++i) {
        if ((g_pci_devs[i].class_rev >> 24) == 0x02u) net_devs[num_net++] = g_pci_devs[i];
    }
    log_line("backend=linux_udrv");
    struct udrv_net *dev = udrv_net_open(bs, udrv_buf, udrv_len,
                                         num_net ? net_devs : g_pci_devs,
                                         num_net ? num_net : num_devs,
                                         udrv_com1_logger, NULL);
    if (!dev) *err_out = "udrv_net_open failed on all PCI devices";
    return dev;
}

static const char *verify_network(EFI_BOOT_SERVICES *bs, struct udrv_net *dev)
{
    uint64_t link_deadline = udrv_net_now_ms(dev) + 5000ULL;
    while (!udrv_net_link_up(dev) && udrv_net_now_ms(dev) < link_deadline) {
        udrv_net_poll(dev);
        bs->Stall(5000);
    }
    if (!udrv_net_link_up(dev)) return "link not up";
    if (udrv_lwip_init(&g_net, bs, dev) != 0) return "udrv_lwip_init failed";
    if (udrv_lwip_dhcp(&g_net, 18000ULL) != 0) return "lwIP DHCPv4 timeout";

    uint32_t local_ip = udrv_lwip_local_ip(&g_net);
    uint32_t gw = udrv_lwip_gateway_ip(&g_net);
    if (gw == 0) gw = UDRV_IP4(10, 0, 2, 2);
    uint32_t dns = udrv_lwip_dns_ip(&g_net);
    if (dns == 0) { dns = UDRV_IP4(10, 0, 2, 3); udrv_lwip_set_dns(dns); }

    log_str("dhcp_bound ip="); log_ip(local_ip);
    log_str(" gw="); log_ip(gw);
    log_str(" dns="); log_ip(dns); log_str("\n");

    uint32_t resolved_ip = 0;
    if (udrv_lwip_dns_resolve(&g_net, "localhost", &resolved_ip, 5000ULL) != 0 ||
        resolved_ip != UDRV_IP4(127, 0, 0, 1)) {
        return "lwIP DNS resolve localhost failed";
    }
    log_str("dns_resolved host=localhost ip="); log_ip(resolved_ip); log_str("\n");

    static const uint8_t ping_data[] = "uefi-drivers-lwip";
    for (uint16_t seq = 1; seq <= 3; ++seq) {
        if (udrv_lwip_icmp_ping(&g_net, gw, 0xE100u, seq,
                                ping_data, sizeof(ping_data) - 1u, 3000ULL) != 0) {
            return "lwIP ICMP echo timeout";
        }
    }

    size_t resp_cap = 70u * 1024u, resp_len = 0, body_len = 0;
    void *resp_mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, resp_cap, &resp_mem)) || !resp_mem) {
        return "AllocatePool for HTTP response failed";
    }
    int hrc = udrv_lwip_http_get(&g_net, UDRV_IP4(10, 0, 2, 100), 8080u,
                                 "10.0.2.100", "/payload",
                                 (uint8_t *)resp_mem, resp_cap, &resp_len, 15000ULL);
    const uint8_t *body = (hrc == 0)
        ? udrv_lwip_http_find_body((const uint8_t *)resp_mem, resp_len, &body_len)
        : NULL;
    if (!body || body_len != 65536u) {
        bs->FreePool(resp_mem);
        return hrc != 0 ? "lwIP HTTP GET failed" : "HTTP body length != 65536";
    }

    char sha_hex[65];
    udrv_sha256_hex(body, body_len, sha_hex);
    bs->FreePool(resp_mem);

    uint8_t mac[6];
    uint64_t rx_cnt = 0, tx_cnt = 0;
    udrv_net_mac(dev, mac);
    udrv_net_stats(dev, &rx_cnt, &tx_cnt);

    log_str("UDRV_E1000_PASS mac="); log_mac(mac);
    log_str(" ip="); log_ip(local_ip);
    log_str(" icmp=3/3 tcp_bytes="); log_u64(body_len);
    log_str(" sha256="); log_str(sha_hex);
    log_str(" rx="); log_u64(rx_cnt);
    log_str(" tx="); log_u64(tx_cnt); log_str("\n");
    return NULL;
}

static const char *run_demo(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_E1000_START");

    int force_snp = esp_flag_exists(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\MODE_SNP");
    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    int have_udrv = !force_snp &&
        (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\DRIVER.UDRV", &udrv_buf, &udrv_len) == 0 ||
         read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\E1000.UDRV", &udrv_buf, &udrv_len) == 0);

    struct udrv_net *dev = NULL;
    const char *err = NULL;
    if (force_snp || (!have_udrv && udrv_count_snp(bs) > 0)) {
        log_line("backend=native_snp");
        dev = udrv_net_open_snp(bs, img, 0);
        if (!dev) return "udrv_net_open_snp failed";
    } else {
        if (!have_udrv) return "no DRIVER.UDRV/E1000.UDRV and no native UEFI SNP handle";
        size_t snp = udrv_count_snp(bs);
        if (snp != 0) {
            log_str("disconnecting_firmware_snp_handles count="); log_u64(snp); log_str("\n");
            snp = udrv_disconnect_snp_on_pci_net(bs, img);
            log_str("snp_handles_after_disconnect="); log_u64(snp); log_str("\n");
        }
        if (snp != 0) {
            bs->FreePool(udrv_buf);
            return "expected 0 OVMF SNP handles";
        }
        log_str("loaded_driver_bytes="); log_u64(udrv_len); log_str("\n");

        if (esp_flag_exists(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\LOADONLY")) {
            err = run_loadonly(img, bs, udrv_buf, udrv_len);
            bs->FreePool(udrv_buf);
            return err;
        }
        dev = open_udrv_device(img, bs, udrv_buf, udrv_len, &err);
        bs->FreePool(udrv_buf);
        if (!dev) return err;
    }

    err = verify_network(bs, dev);
    udrv_net_close(dev);
    return err;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    (void)bs->SetWatchdogTimer(0, 0, 0, NULL);

    const char *err = run_demo(ImageHandle, bs);
    if (err) {
        log_str("UDRV_E1000_FAIL reason=");
        log_line(err);
    }
    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
