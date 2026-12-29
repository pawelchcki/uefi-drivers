/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Generic pure-C libc-less UEFI Ethernet demo backed by upstream lwIP 2.2.1 (NO_SYS=1).
 *
 * Loads \EFI\UEFIDRV\DRIVER.UDRV (falling back to \EFI\UEFIDRV\E1000.UDRV),
 * probes all PCI devices until one succeeds, runs lwIP DHCPv4, lwIP DNS
 * resolution of "localhost", 3x lwIP ICMPv4 Echo (raw_pcb) to the gateway,
 * and a 64 KiB SHA-256 verified TCP/HTTP GET (tcp_pcb) to 10.0.2.100:8080.
 */
#include <stddef.h>
#include <stdint.h>

#include "uefi_drivers.h"
#include "efi_util.h"
#include "udrv_lwip.h"
#include "sha256.h"

static struct udrv_lwip g_net;
static struct udrv_pci_dev g_pci_devs[64];

static const char *run_demo(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_E1000_START");

    /* Check for explicit native UEFI SNP mode (\EFI\UEFIDRV\MODE_SNP) or
     * automatic fallback when no .udrv module is present on the ESP. */
    uint8_t *snp_flag = NULL;
    size_t snp_flag_len = 0;
    int force_snp = (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\MODE_SNP",
                                   &snp_flag, &snp_flag_len) == 0);
    if (snp_flag) {
        bs->FreePool(snp_flag);
    }

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    int have_udrv = 0;
    if (!force_snp) {
        if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\DRIVER.UDRV",
                          &udrv_buf, &udrv_len) == 0 ||
            read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\E1000.UDRV",
                          &udrv_buf, &udrv_len) == 0) {
            have_udrv = 1;
        }
    }

    struct udrv_net *dev = NULL;
    if (force_snp || (!have_udrv && udrv_count_snp(bs) > 0)) {
        log_line("backend=native_snp");
        dev = udrv_net_open_snp(bs, img, 0);
        if (!dev) {
            return "udrv_net_open_snp failed";
        }
    } else {
        if (!have_udrv) {
            return "no DRIVER.UDRV/E1000.UDRV and no native UEFI SNP handle";
        }
        size_t snp_count = udrv_count_snp(bs);
        if (snp_count != 0) {
            log_str("disconnecting_firmware_snp_handles count=");
            log_u64(snp_count);
            log_str("\n");
            snp_count = udrv_disconnect_snp_on_pci_net(bs, img);
            log_str("snp_handles_after_disconnect=");
            log_u64(snp_count);
            log_str("\n");
        }
        if (snp_count != 0) {
            bs->FreePool(udrv_buf);
            return "expected 0 OVMF SNP handles";
        }

        log_str("loaded_driver_bytes=");
        log_u64(udrv_len);
        log_str("\n");

        /* Load-only + -ENODEV verification mode (for non-QEMU real-hardware drivers). */
        uint8_t *loadonly_buf = NULL;
        size_t loadonly_len = 0;
        if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\LOADONLY",
                          &loadonly_buf, &loadonly_len) == 0) {
            if (loadonly_buf) {
                bs->FreePool(loadonly_buf);
            }
            struct udrv_module *mod = udrv_module_load(bs, udrv_buf, udrv_len,
                                                       udrv_com1_logger, NULL,
                                                       NULL, NULL);
            bs->FreePool(udrv_buf);
            if (!mod) {
                return "udrv_module_load failed";
            }
            uint32_t drivers = udrv_module_driver_count(mod);
            int is_wifi = udrv_module_is_wifi(mod);
            if (drivers == 0u) {
                udrv_module_shutdown(mod);
                return "expected driver_count >= 1";
            }
            struct udrv_pci_dev non_match;
            if (udrv_pci_find(bs, img, 0x8086u, 0x100eu, &non_match, 1) != 1u) {
                udrv_module_shutdown(mod);
                return "expected QEMU 8086:100e PCI device";
            }
            int32_t probe_rc = udrv_module_try_probe(mod, &non_match);
            if (probe_rc != -19) {
                udrv_module_shutdown(mod);
                return "expected -ENODEV (-19) for non-matching PCI device";
            }
            udrv_module_shutdown(mod);
            log_str("UDRV_ETH_LOAD_PASS bytes=");
            log_u64(udrv_len);
            log_str(" drivers=");
            log_u64(drivers);
            log_str(" is_wifi=");
            log_u64((uint64_t)is_wifi);
            log_str(" non_match_rc=");
            log_i64(probe_rc);
            log_str("\n");
            return NULL;
        }

        size_t num_devs = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID,
                                        g_pci_devs, 64);
        if (num_devs == 0) {
            bs->FreePool(udrv_buf);
            return "no PCI devices found";
        }

        /* Prefer PCI network controllers (class 0x02) first, falling back to all PCI devices. */
        struct udrv_pci_dev net_devs[64];
        size_t num_net = 0;
        for (size_t i = 0; i < num_devs; ++i) {
            if ((g_pci_devs[i].class_rev >> 24) == 0x02u) {
                net_devs[num_net++] = g_pci_devs[i];
            }
        }
        const struct udrv_pci_dev *probe_list = (num_net > 0) ? net_devs : g_pci_devs;
        size_t probe_count = (num_net > 0) ? num_net : num_devs;

        log_line("backend=linux_udrv");
        dev = udrv_net_open(bs, udrv_buf, udrv_len,
                            probe_list, probe_count,
                            udrv_com1_logger, NULL);
        bs->FreePool(udrv_buf);
        if (!dev) {
            return "udrv_net_open failed on all PCI devices";
        }
    }

    uint8_t mac[6];
    udrv_net_mac(dev, mac);

    /* Wait up to 5 seconds for link up */
    uint64_t link_deadline = udrv_net_now_ms(dev) + 5000ULL;
    while (!udrv_net_link_up(dev) && udrv_net_now_ms(dev) < link_deadline) {
        udrv_net_poll(dev);
        bs->Stall(5000);
    }
    if (!udrv_net_link_up(dev)) {
        udrv_net_close(dev);
        return "link not up";
    }

    if (udrv_lwip_init(&g_net, bs, dev) != 0) {
        udrv_net_close(dev);
        return "udrv_lwip_init failed";
    }

    /* 1. DHCPv4 via lwIP dhcp_start */
    if (udrv_lwip_dhcp(&g_net, 18000ULL) != 0) {
        udrv_net_close(dev);
        return "lwIP DHCPv4 timeout";
    }

    uint32_t local_ip = udrv_lwip_local_ip(&g_net);
    uint32_t gw = udrv_lwip_gateway_ip(&g_net);
    if (gw == 0) {
        gw = UDRV_IP4(10, 0, 2, 2);
    }
    uint32_t dns = udrv_lwip_dns_ip(&g_net);
    if (dns == 0) {
        dns = UDRV_IP4(10, 0, 2, 3);
        udrv_lwip_set_dns(dns);
    }

    log_str("dhcp_bound ip=");
    log_ip(local_ip);
    log_str(" gw=");
    log_ip(gw);
    log_str(" dns=");
    log_ip(dns);
    log_str("\n");

    /* 1b. DNS A-record lookup of "localhost" via lwIP dns_gethostbyname */
    uint32_t resolved_ip = 0;
    if (udrv_lwip_dns_resolve(&g_net, "localhost", &resolved_ip, 5000ULL) != 0) {
        udrv_net_close(dev);
        return "lwIP DNS resolve localhost failed";
    }
    if (resolved_ip != UDRV_IP4(127, 0, 0, 1)) {
        udrv_net_close(dev);
        return "lwIP DNS resolved localhost to unexpected IP";
    }
    log_str("dns_resolved host=localhost ip=");
    log_ip(resolved_ip);
    log_str("\n");

    /* 2. 3x ICMPv4 Echo to gateway via lwIP raw_pcb */
    static const uint8_t ping_data[] = "uefi-drivers-lwip";
    uint32_t icmp_ok = 0;
    for (uint16_t seq = 1; seq <= 3; ++seq) {
        if (udrv_lwip_icmp_ping(&g_net, gw, 0xE100u, seq,
                                ping_data, sizeof(ping_data) - 1u, 3000ULL) != 0) {
            udrv_net_close(dev);
            return "lwIP ICMP echo timeout";
        }
        icmp_ok++;
    }

    /* 3. 64 KiB TCP/HTTP GET via lwIP tcp_pcb & SHA-256 verification */
    size_t resp_cap = 70u * 1024u;
    void *resp_mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, resp_cap, &resp_mem)) || !resp_mem) {
        udrv_net_close(dev);
        return "AllocatePool for HTTP response failed";
    }
    uint8_t *resp_buf = (uint8_t *)resp_mem;
    size_t resp_len = 0;

    int hrc = udrv_lwip_http_get(&g_net, UDRV_IP4(10, 0, 2, 100), 8080u,
                                 "10.0.2.100", "/payload",
                                 resp_buf, resp_cap, &resp_len, 15000ULL);
    if (hrc != 0) {
        log_str("http_get_err hrc=");
        log_i64(hrc);
        log_str(" resp_len=");
        log_u64(resp_len);
        log_str("\n");
        bs->FreePool(resp_mem);
        udrv_net_close(dev);
        return "lwIP HTTP GET failed";
    }

    size_t body_len = 0;
    const uint8_t *body = udrv_lwip_http_find_body(resp_buf, resp_len, &body_len);
    if (!body || body_len != 65536u) {
        bs->FreePool(resp_mem);
        udrv_net_close(dev);
        return "HTTP body length != 65536";
    }

    char sha_hex[65];
    udrv_sha256_hex(body, body_len, sha_hex);
    bs->FreePool(resp_mem);

    uint64_t rx_cnt = 0, tx_cnt = 0;
    udrv_net_stats(dev, &rx_cnt, &tx_cnt);
    udrv_net_close(dev);

    log_str("UDRV_E1000_PASS mac=");
    log_mac(mac);
    log_str(" ip=");
    log_ip(local_ip);
    log_str(" icmp=");
    log_u64(icmp_ok);
    log_str("/3 tcp_bytes=");
    log_u64(body_len);
    log_str(" sha256=");
    log_str(sha_hex);
    log_str(" rx=");
    log_u64(rx_cnt);
    log_str(" tx=");
    log_u64(tx_cnt);
    log_str("\n");

    return NULL;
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

    bs->Stall(100000); /* 100 ms */
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
