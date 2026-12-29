#![no_main]
#![no_std]

extern crate alloc;

#[path = "../../common.rs"]
mod common;
#[path = "../../smoltcp_checks.rs"]
mod smoltcp_checks;

use alloc::{format, vec::Vec};
use core::{net::Ipv4Addr, time::Duration};
use uefi::{Status, boot, prelude::*};
use uefi_drivers::{DdeNetDevice, count_snp_handles, disconnect_snp_on_pci_net, find_pci_devices};

use common::{fmt_mac, log_line, log_str, read_esp_file, run_and_shutdown, verify_load_only};
use smoltcp_checks::{NetCheckSpec, run_smoltcp_checks};

fn open_device() -> Result<Option<DdeNetDevice>, &'static str> {
    let force_snp = read_esp_file(cstr16!("\\EFI\\UEFIDRV\\MODE_SNP")).is_ok();
    let udrv_opt = if force_snp {
        None
    } else {
        read_esp_file(cstr16!("\\EFI\\UEFIDRV\\DRIVER.UDRV"))
            .or_else(|_| read_esp_file(cstr16!("\\EFI\\UEFIDRV\\E1000.UDRV")))
            .ok()
    };

    if force_snp || (udrv_opt.is_none() && count_snp_handles() > 0) {
        log_line("backend=native_snp");
        return Ok(Some(DdeNetDevice::open_native_snp(0)?));
    }

    let udrv = udrv_opt.ok_or("no DRIVER.UDRV/E1000.UDRV and no native UEFI SNP handle")?;
    let mut snp_count = count_snp_handles();
    if snp_count != 0 {
        log_line(&format!("disconnecting_firmware_snp_handles count={snp_count}"));
        snp_count = disconnect_snp_on_pci_net();
        log_line(&format!("snp_handles_after_disconnect={snp_count}"));
    }
    if snp_count != 0 {
        return Err("expected 0 OVMF SNP handles");
    }
    log_line(&format!("loaded_driver_bytes={}", udrv.len()));

    if read_esp_file(cstr16!("\\EFI\\UEFIDRV\\LOADONLY")).is_ok() {
        let (drivers, is_wifi, rc) = verify_load_only(&udrv, false)?;
        log_line(&format!(
            "UDRV_ETH_LOAD_PASS bytes={} drivers={drivers} is_wifi={} non_match_rc={rc}",
            udrv.len(),
            is_wifi as u8
        ));
        return Ok(None);
    }

    let all_pci = find_pci_devices(None, None);
    let mut candidates: Vec<_> = all_pci.iter().filter(|d| (d.class_rev >> 24) == 0x02).collect();
    if candidates.is_empty() {
        candidates.extend(all_pci.iter());
    }

    log_line("backend=linux_udrv");
    for pci in candidates {
        log_line(&format!(
            "trying_pci {:04x}:{:04x} class={:06x}",
            pci.vendor,
            pci.device,
            pci.class_rev >> 8
        ));
        match DdeNetDevice::load_and_probe(&udrv, pci, Some(log_str)) {
            Ok(dev) => return Ok(Some(dev)),
            Err(e) => log_line(&format!("probe_skip {:04x}:{:04x}: {e}", pci.vendor, pci.device)),
        }
    }
    Err("no matching PCI Ethernet device probed")
}

fn run_demo() -> Result<(), &'static str> {
    log_line("UDRV_E1000_START");
    let Some(mut dev) = open_device()? else {
        return Ok(());
    };

    let mac = dev.mac();
    if mac == [0u8; 6] || (mac[0] & 0x01) != 0 {
        return Err("invalid MAC address");
    }

    let link_deadline = dev.now_ms() + 5_000;
    while !dev.link_up() && dev.now_ms() < link_deadline {
        dev.poll_driver();
        boot::stall(Duration::from_millis(5));
    }
    if !dev.link_up() {
        return Err("NIC link not up");
    }

    let res = run_smoltcp_checks(
        &mut dev,
        &NetCheckSpec {
            random_seed: 0x7564_7276_e100_0001,
            default_gw: Ipv4Addr::new(10, 0, 2, 2),
            default_dns: Ipv4Addr::new(10, 0, 2, 3),
            dns_host: "localhost",
            expected_dns_ip: Ipv4Addr::new(127, 0, 0, 1),
            icmp_ident: 0xe100,
            icmp_payload: b"uefi-drivers-e1000",
            icmp_to_resolved: false,
            http_host_override: Some(Ipv4Addr::new(10, 0, 2, 100)),
            http_port: 8080,
            http_req: b"GET /payload HTTP/1.0\r\nHost: 10.0.2.100\r\nConnection: close\r\n\r\n",
            expected_body_len: 65536,
            tcp_rx_cap: 64 * 1024,
            local_port: 49152,
        },
    )?;

    let (rx, tx) = dev.stats();
    dev.shutdown();
    log_line(&format!(
        "UDRV_E1000_PASS mac={} ip={} icmp={}/3 tcp_bytes={} sha256={} rx={rx} tx={tx}",
        fmt_mac(mac),
        res.ip,
        res.icmp_ok,
        res.body_len,
        res.sha256_hex
    ));
    Ok(())
}

#[entry]
fn main() -> Status {
    run_and_shutdown("UDRV_E1000_FAIL", run_demo)
}
