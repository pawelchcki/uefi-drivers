#![no_main]
#![no_std]

extern crate alloc;

use alloc::{format, vec, vec::Vec};
use core::{fmt::Write as _, net::Ipv4Addr, time::Duration};
use sha2::{Digest, Sha256};
use smoltcp::{
    iface::{Config, Interface, SocketSet},
    socket::{dhcpv4, dns, icmp, tcp},
    time::Instant,
    wire::{DnsQueryType, EthernetAddress, Icmpv4Packet, Icmpv4Repr, IpAddress, IpCidr, Ipv4Cidr},
};
use uefi::{
    CStr16, Status, boot,
    prelude::*,
    proto::media::file::{File, FileAttribute, FileInfo, FileMode},
    runtime::{self, ResetType},
};
use uefi_drivers::{DDE_WIFI_SEC_WPA2, DdeNetDevice, count_snp_handles, find_pci_devices};

const EXPECTED_MAC: [u8; 6] = [0x52, 0x54, 0x00, 0xde, 0xad, 0x02];
const TARGET_SSID: &str = "UEFI-Drivers-Lab";
const TARGET_PASS: &str = "uefi-wpa2-secret-2026";
const AP_IP: Ipv4Addr = Ipv4Addr::new(10, 88, 0, 1);
const AP_HTTP_PORT: u16 = 8080;

fn com1_write_byte(b: u8) {
    unsafe {
        for _ in 0..10_000 {
            let lsr: u8;
            core::arch::asm!("in al, dx", in("dx") 0x3fdu16, out("al") lsr, options(nomem, nostack));
            if (lsr & 0x20) != 0 {
                break;
            }
        }
        core::arch::asm!("out dx, al", in("dx") 0x3f8u16, in("al") b, options(nomem, nostack));
    }
}

fn log_str(s: &str) {
    for b in s.bytes() {
        if b == b'\n' {
            com1_write_byte(b'\r');
        }
        com1_write_byte(b);
    }
}

fn log_line(s: &str) {
    log_str(s);
    if !s.ends_with('\n') {
        log_str("\n");
    }
}

fn read_esp_file(path: &CStr16) -> Result<Vec<u8>, &'static str> {
    let mut fs = boot::get_image_file_system(boot::image_handle())
        .map_err(|_| "open SimpleFileSystem failed")?;
    let mut root = fs.open_volume().map_err(|_| "open_volume failed")?;
    let handle = root
        .open(path, FileMode::Read, FileAttribute::empty())
        .map_err(|_| "open file failed")?;
    let mut file = handle.into_regular_file().ok_or("not a regular file")?;
    let mut info_buf = vec![0u8; 512];
    let info = file
        .get_info::<FileInfo>(&mut info_buf)
        .map_err(|_| "get_info failed")?;
    let size = info.file_size() as usize;
    let mut data = vec![0u8; size];
    let mut off = 0usize;
    while off < size {
        let n = file
            .read(&mut data[off..])
            .map_err(|_| "file read failed")?;
        if n == 0 {
            break;
        }
        off += n;
    }
    data.truncate(off);
    Ok(data)
}

fn run_demo() -> Result<(), &'static str> {
    log_line("UDRV_WIFI_START");

    let snp_count = count_snp_handles();
    if snp_count != 0 {
        return Err("expected 0 OVMF SNP handles");
    }

    let devs = find_pci_devices(Some(0x8086), Some(0x100e));
    let pci = devs
        .first()
        .ok_or("PCI 8086:100e air-medium NIC not found")?;

    let udrv = read_esp_file(cstr16!("\\EFI\\UEFIDRV\\SIM80211.UDRV"))?;
    log_line(&format!("loaded_sim80211_bytes={}", udrv.len()));

    let mut dev = DdeNetDevice::load_and_probe(&udrv, pci, Some(log_str))?;
    if !dev.is_wifi() {
        return Err("driver did not advertise Wi-Fi capability");
    }
    let mac = dev.mac();
    if mac != EXPECTED_MAC {
        return Err("STA MAC mismatch");
    }

    // 1. Active scan for WPA2-PSK AP
    let bss_list = dev.wifi_scan()?;
    let target = bss_list
        .iter()
        .find(|b| {
            let ssid = &b.ssid[..(b.ssid_len as usize).min(32)];
            ssid == TARGET_SSID.as_bytes() && b.security == DDE_WIFI_SEC_WPA2
        })
        .ok_or("target WPA2 SSID not found in scan")?;

    // 2. Open Auth -> Assoc -> WPA2-PSK 4-Way Handshake + AES-CCMP
    dev.wifi_connect(TARGET_SSID, TARGET_PASS)?;
    if !dev.link_up() {
        return Err("wifi link not up after connect");
    }

    // 3. DHCPv4 over AES-CCMP encrypted 802.11 Data frames
    let mut cfg = Config::new(EthernetAddress(mac).into());
    cfg.random_seed = 0x7564_7276_8021_1001;
    let now = Instant::from_millis(dev.now_ms());
    let mut iface = Interface::new(cfg, &mut dev, now);
    let mut sockets = SocketSet::new(vec![]);

    let dhcp_handle = sockets.add(dhcpv4::Socket::new());
    let mut ip_cidr: Option<Ipv4Cidr> = None;
    let mut router: Option<Ipv4Addr> = None;
    let mut dns_server: Option<Ipv4Addr> = None;
    let dhcp_deadline = dev.now_ms() + 18_000;
    while dev.now_ms() < dhcp_deadline {
        let _ = iface.poll(Instant::from_millis(dev.now_ms()), &mut dev, &mut sockets);
        if let Some(dhcpv4::Event::Configured(c)) =
            sockets.get_mut::<dhcpv4::Socket>(dhcp_handle).poll()
        {
            ip_cidr = Some(c.address);
            router = c.router;
            dns_server = c.dns_servers.first().copied();
            break;
        }
        boot::stall(Duration::from_millis(5));
    }
    sockets.remove(dhcp_handle);

    let ip_cidr = ip_cidr.ok_or("DHCPv4 over Wi-Fi timeout")?;
    let ip = ip_cidr.address();
    let gw = router.unwrap_or(AP_IP);
    let dns_ip = dns_server.unwrap_or(AP_IP);
    iface.update_ip_addrs(|addrs| {
        addrs.clear();
        let _ = addrs.push(IpCidr::Ipv4(ip_cidr));
    });
    let _ = iface.routes_mut().add_default_ipv4_route(gw);

    // 3b. DNS A-record resolution of "payload.uefi.test" over AES-CCMP encrypted Wi-Fi
    let dns_servers = [IpAddress::Ipv4(dns_ip)];
    let dns_handle = sockets.add(dns::Socket::new(&dns_servers, vec![]));
    let query = sockets
        .get_mut::<dns::Socket>(dns_handle)
        .start_query(iface.context(), "payload.uefi.test", DnsQueryType::A)
        .map_err(|_| "smoltcp DNS start_query over Wi-Fi failed")?;
    let mut target_ip: Option<Ipv4Addr> = None;
    let dns_deadline = dev.now_ms() + 5_000;
    while dev.now_ms() < dns_deadline {
        let _ = iface.poll(Instant::from_millis(dev.now_ms()), &mut dev, &mut sockets);
        match sockets
            .get_mut::<dns::Socket>(dns_handle)
            .get_query_result(query)
        {
            Ok(addrs) => {
                if let Some(IpAddress::Ipv4(a)) = addrs.first().copied() {
                    target_ip = Some(a);
                }
                break;
            }
            Err(dns::GetQueryResultError::Pending) => {}
            Err(dns::GetQueryResultError::Failed) => {
                return Err("smoltcp DNS query payload.uefi.test failed");
            }
        }
        boot::stall(Duration::from_millis(2));
    }
    sockets.remove(dns_handle);
    let target_ip = target_ip.ok_or("smoltcp DNS query payload.uefi.test timeout")?;
    if target_ip != AP_IP {
        return Err("smoltcp DNS resolved payload.uefi.test to unexpected IP");
    }
    log_line(&format!("dns_resolved host=payload.uefi.test ip={target_ip}"));

    // 4. 3x ICMPv4 Echo over AES-CCMP
    let icmp_rx = icmp::PacketBuffer::new(vec![icmp::PacketMetadata::EMPTY; 8], vec![0u8; 1024]);
    let icmp_tx = icmp::PacketBuffer::new(vec![icmp::PacketMetadata::EMPTY; 8], vec![0u8; 1024]);
    let mut icmp_sock = icmp::Socket::new(icmp_rx, icmp_tx);
    icmp_sock
        .bind(icmp::Endpoint::Ident(0x8021))
        .map_err(|_| "icmp bind failed")?;
    let icmp_handle = sockets.add(icmp_sock);

    let mut icmp_ok = 0u32;
    for seq in 1u16..=3 {
        let repr = Icmpv4Repr::EchoRequest {
            ident: 0x8021,
            seq_no: seq,
            data: b"uefi-drivers-wpa2",
        };
        let sock = sockets.get_mut::<icmp::Socket>(icmp_handle);
        let buf = sock
            .send(repr.buffer_len(), IpAddress::Ipv4(target_ip))
            .map_err(|_| "icmp send failed")?;
        let mut pkt = Icmpv4Packet::new_unchecked(buf);
        repr.emit(&mut pkt, &smoltcp::phy::ChecksumCapabilities::default());

        let deadline = dev.now_ms() + 3_000;
        let mut got = false;
        while dev.now_ms() < deadline {
            let _ = iface.poll(Instant::from_millis(dev.now_ms()), &mut dev, &mut sockets);
            let sock = sockets.get_mut::<icmp::Socket>(icmp_handle);
            if let Ok((data, _from)) = sock.recv() {
                if let Ok(rxp) = Icmpv4Packet::new_checked(data) {
                    if let Ok(Icmpv4Repr::EchoReply { ident, seq_no, .. }) =
                        Icmpv4Repr::parse(&rxp, &smoltcp::phy::ChecksumCapabilities::default())
                    {
                        if ident == 0x8021 && seq_no == seq {
                            got = true;
                            icmp_ok += 1;
                            break;
                        }
                    }
                }
            }
            boot::stall(Duration::from_millis(2));
        }
        if !got {
            return Err("ICMP over encrypted Wi-Fi timeout");
        }
    }
    sockets.remove(icmp_handle);

    // 5. TCP HTTP GET 32 KiB over AES-CCMP
    let tcp_rx = tcp::SocketBuffer::new(vec![0u8; 32 * 1024]);
    let tcp_tx = tcp::SocketBuffer::new(vec![0u8; 8 * 1024]);
    let tcp_handle = sockets.add(tcp::Socket::new(tcp_rx, tcp_tx));
    {
        let sock = sockets.get_mut::<tcp::Socket>(tcp_handle);
        sock.connect(
            iface.context(),
            (IpAddress::Ipv4(target_ip), AP_HTTP_PORT),
            49200,
        )
        .map_err(|_| "tcp connect failed")?;
    }

    let mut sent_req = false;
    let mut raw_resp = Vec::with_capacity(34 * 1024);
    let tcp_deadline = dev.now_ms() + 15_000;
    while dev.now_ms() < tcp_deadline {
        let _ = iface.poll(Instant::from_millis(dev.now_ms()), &mut dev, &mut sockets);
        let sock = sockets.get_mut::<tcp::Socket>(tcp_handle);
        if !sent_req && sock.can_send() {
            let req = b"GET /wifi-payload HTTP/1.0\r\nHost: payload.uefi.test\r\nConnection: close\r\n\r\n";
            let _ = sock.send_slice(req);
            sent_req = true;
        }
        while sock.can_recv() {
            let mut tmp = [0u8; 2048];
            match sock.recv_slice(&mut tmp) {
                Ok(n) if n > 0 => raw_resp.extend_from_slice(&tmp[..n]),
                _ => break,
            }
        }
        if sent_req && !sock.may_recv() && sock.recv_queue() == 0 {
            break;
        }
        boot::stall(Duration::from_millis(2));
    }
    sockets.remove(tcp_handle);

    let sep = raw_resp
        .windows(4)
        .position(|w| w == b"\r\n\r\n")
        .ok_or("HTTP response missing header separator")?;
    let body = &raw_resp[sep + 4..];
    if body.len() != 32768 {
        return Err("HTTP body length != 32768");
    }
    let digest = Sha256::digest(body);
    let mut hex = alloc::string::String::with_capacity(64);
    for b in digest {
        let _ = write!(hex, "{b:02x}");
    }

    let wst = dev.wifi_status().unwrap_or_default();
    dev.shutdown();
    log_line(&format!(
        "UDRV_WIFI_PASS ssid={TARGET_SSID} bssid={:02x}:{:02x}:{:02x}:{:02x}:{:02x}:{:02x} ip={ip} icmp={icmp_ok}/3 tcp_bytes={} sha256={hex} tx80211={} rx80211={}",
        target.bssid[0],
        target.bssid[1],
        target.bssid[2],
        target.bssid[3],
        target.bssid[4],
        target.bssid[5],
        body.len(),
        wst.tx_frames,
        wst.rx_frames
    ));
    Ok(())
}

#[entry]
fn main() -> Status {
    let _ = uefi::helpers::init();
    if let Err(msg) = run_demo() {
        log_line(&format!("UDRV_WIFI_FAIL reason={msg}"));
    }
    boot::stall(Duration::from_millis(100));
    runtime::reset(ResetType::SHUTDOWN, Status::SUCCESS, None);
}
