#![no_main]
#![no_std]

extern crate alloc;

#[path = "../../common.rs"]
mod common;
#[path = "../../smoltcp_checks.rs"]
mod smoltcp_checks;

use alloc::format;
use core::net::Ipv4Addr;
use uefi::{Status, prelude::*};
use uefi_drivers::{DDE_WIFI_SEC_WPA2, DdeNetDevice, count_snp_handles, find_pci_devices};

use common::{fmt_mac, log_line, log_str, read_esp_file, run_and_shutdown};
use smoltcp_checks::{NetCheckSpec, run_smoltcp_checks};

const EXPECTED_MAC: [u8; 6] = [0x52, 0x54, 0x00, 0xde, 0xad, 0x02];
const TARGET_SSID: &str = "UEFI-Drivers-Lab";
const TARGET_PASS: &str = "uefi-wpa2-secret-2026";
const AP_IP: Ipv4Addr = Ipv4Addr::new(10, 88, 0, 1);

fn run_demo() -> Result<(), &'static str> {
    log_line("UDRV_WIFI_START");
    if count_snp_handles() != 0 {
        return Err("expected 0 OVMF SNP handles");
    }

    let devs = find_pci_devices(Some(0x8086), Some(0x100e));
    let pci = devs.first().ok_or("PCI 8086:100e air-medium NIC not found")?;
    let udrv = read_esp_file(cstr16!("\\EFI\\UEFIDRV\\SIM80211.UDRV"))?;
    log_line(&format!("loaded_sim80211_bytes={}", udrv.len()));

    let mut dev = DdeNetDevice::load_and_probe(&udrv, pci, Some(log_str))?;
    if !dev.is_wifi() {
        return Err("driver did not advertise Wi-Fi capability");
    }
    if dev.mac() != EXPECTED_MAC {
        return Err("STA MAC mismatch");
    }

    let bss_list = dev.wifi_scan()?;
    let target = bss_list
        .iter()
        .find(|b| {
            &b.ssid[..(b.ssid_len as usize).min(32)] == TARGET_SSID.as_bytes()
                && b.security == DDE_WIFI_SEC_WPA2
        })
        .ok_or("target WPA2 SSID not found in scan")?;

    dev.wifi_connect(TARGET_SSID, TARGET_PASS)?;
    if !dev.link_up() {
        return Err("wifi link not up after connect");
    }

    let res = run_smoltcp_checks(
        &mut dev,
        &NetCheckSpec {
            random_seed: 0x7564_7276_8021_1001,
            default_gw: AP_IP,
            default_dns: AP_IP,
            dns_host: "payload.uefi.test",
            expected_dns_ip: AP_IP,
            icmp_ident: 0x8021,
            icmp_payload: b"uefi-drivers-wpa2",
            icmp_to_resolved: true,
            http_host_override: None,
            http_port: 8080,
            http_req: b"GET /wifi-payload HTTP/1.0\r\nHost: payload.uefi.test\r\nConnection: close\r\n\r\n",
            expected_body_len: 32768,
            tcp_rx_cap: 32 * 1024,
            local_port: 49200,
        },
    )?;

    let wst = dev.wifi_status().unwrap_or_default();
    dev.shutdown();
    log_line(&format!(
        "UDRV_WIFI_PASS ssid={TARGET_SSID} bssid={} ip={} icmp={}/3 tcp_bytes={} sha256={} tx80211={} rx80211={}",
        fmt_mac(target.bssid),
        res.ip,
        res.icmp_ok,
        res.body_len,
        res.sha256_hex,
        wst.tx_frames,
        wst.rx_frames
    ));
    Ok(())
}

#[entry]
fn main() -> Status {
    run_and_shutdown("UDRV_WIFI_FAIL", run_demo)
}
