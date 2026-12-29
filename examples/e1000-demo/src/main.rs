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
use uefi_drivers::{
    DdeModule, DdeNetDevice, count_snp_handles, disconnect_snp_on_pci_net, find_pci_devices,
};

const GATEWAY_IP: Ipv4Addr = Ipv4Addr::new(10, 0, 2, 2);
const HTTP_HOST_IP: Ipv4Addr = Ipv4Addr::new(10, 0, 2, 100);
const HTTP_PORT: u16 = 8080;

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
    log_line("UDRV_E1000_START");

    let force_snp = read_esp_file(cstr16!("\\EFI\\UEFIDRV\\MODE_SNP")).is_ok();
    let udrv_opt = if force_snp {
        None
    } else {
        read_esp_file(cstr16!("\\EFI\\UEFIDRV\\DRIVER.UDRV"))
            .or_else(|_| read_esp_file(cstr16!("\\EFI\\UEFIDRV\\E1000.UDRV")))
            .ok()
    };

    let mut dev = if force_snp || (udrv_opt.is_none() && count_snp_handles() > 0) {
        log_line("backend=native_snp");
        DdeNetDevice::open_native_snp(0)?
    } else {
        let udrv = udrv_opt.ok_or("no DRIVER.UDRV/E1000.UDRV and no native UEFI SNP handle")?;

        let mut snp_count = count_snp_handles();
        if snp_count != 0 {
            log_line(&format!(
                "disconnecting_firmware_snp_handles count={snp_count}"
            ));
            snp_count = disconnect_snp_on_pci_net();
            log_line(&format!("snp_handles_after_disconnect={snp_count}"));
        }
        if snp_count != 0 {
            return Err("expected 0 OVMF SNP handles");
        }
        log_line(&format!("loaded_driver_bytes={}", udrv.len()));

        // Load-only + -ENODEV verification mode (for non-QEMU real-hardware drivers).
        if read_esp_file(cstr16!("\\EFI\\UEFIDRV\\LOADONLY")).is_ok() {
            let mut module = DdeModule::load(&udrv, Some(log_str), None)?;
            let driver_count = module.driver_count();
            let is_wifi = module.is_wifi();
            if driver_count == 0 {
                return Err("expected driver_count >= 1");
            }
            let devs = find_pci_devices(Some(0x8086), Some(0x100e));
            let non_match = devs.first().ok_or("expected QEMU 8086:100e PCI device")?;
            let probe_rc = module.try_probe_pci(non_match);
            if probe_rc != -19 {
                log_line(&format!("unexpected_probe_rc={probe_rc}"));
                return Err("expected -ENODEV (-19) for non-matching PCI device");
            }
            module.shutdown();
            log_line(&format!(
                "UDRV_ETH_LOAD_PASS bytes={} drivers={} is_wifi={} non_match_rc={}",
                udrv.len(),
                driver_count,
                is_wifi as u8,
                probe_rc
            ));
            return Ok(());
        }

        // Probe any PCI Ethernet / network controller (class 0x02), falling back to all PCI devices.
        let all_pci = find_pci_devices(None, None);
        let mut candidates: Vec<_> = all_pci
            .iter()
            .filter(|d| (d.class_rev >> 24) == 0x02)
            .collect();
        if candidates.is_empty() {
            candidates.extend(all_pci.iter());
        }

        log_line("backend=linux_udrv");
        let mut probed: Option<DdeNetDevice> = None;
        for pci in candidates {
            log_line(&format!(
                "trying_pci {:04x}:{:04x} class={:06x}",
                pci.vendor,
                pci.device,
                pci.class_rev >> 8
            ));
            match DdeNetDevice::load_and_probe(&udrv, pci, Some(log_str)) {
                Ok(dev) => {
                    probed = Some(dev);
                    break;
                }
                Err(e) => {
                    log_line(&format!(
                        "probe_skip {:04x}:{:04x}: {e}",
                        pci.vendor, pci.device
                    ));
                }
            }
        }
        probed.ok_or("no matching PCI Ethernet device probed")?
    };
    let mac = dev.mac();
    if mac == [0u8; 6] || (mac[0] & 0x01) != 0 {
        return Err("invalid MAC address");
    }

    // Give link detection a chance to settle if carrier wasn't up immediately after ndo_open.
    let link_deadline = dev.now_ms() + 5_000;
    while !dev.link_up() && dev.now_ms() < link_deadline {
        dev.poll_driver();
        boot::stall(Duration::from_millis(5));
    }
    if !dev.link_up() {
        return Err("NIC link not up");
    }

    let mut cfg = Config::new(EthernetAddress(mac).into());
    cfg.random_seed = 0x7564_7276_e100_0001;
    let now = Instant::from_millis(dev.now_ms());
    let mut iface = Interface::new(cfg, &mut dev, now);
    let mut sockets = SocketSet::new(vec![]);

    // 1. DHCPv4 via smoltcp::socket::dhcpv4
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

    let ip_cidr = ip_cidr.ok_or("DHCPv4 timeout")?;
    let ip = ip_cidr.address();
    let gw = router.unwrap_or(GATEWAY_IP);
    let dns_ip = dns_server.unwrap_or(Ipv4Addr::new(10, 0, 2, 3));
    iface.update_ip_addrs(|addrs| {
        addrs.clear();
        let _ = addrs.push(IpCidr::Ipv4(ip_cidr));
    });
    let _ = iface.routes_mut().add_default_ipv4_route(gw);
    log_line(&format!("dhcp_bound ip={ip_cidr} gw={gw} dns={dns_ip}"));

    // 1b. DNS A-record resolution of "localhost" via smoltcp::socket::dns
    let dns_servers = [IpAddress::Ipv4(dns_ip)];
    let dns_handle = sockets.add(dns::Socket::new(&dns_servers, vec![]));
    let query = sockets
        .get_mut::<dns::Socket>(dns_handle)
        .start_query(iface.context(), "localhost", DnsQueryType::A)
        .map_err(|_| "smoltcp DNS start_query failed")?;
    let mut resolved_ip: Option<Ipv4Addr> = None;
    let dns_deadline = dev.now_ms() + 5_000;
    while dev.now_ms() < dns_deadline {
        let _ = iface.poll(Instant::from_millis(dev.now_ms()), &mut dev, &mut sockets);
        match sockets
            .get_mut::<dns::Socket>(dns_handle)
            .get_query_result(query)
        {
            Ok(addrs) => {
                if let Some(IpAddress::Ipv4(a)) = addrs.first().copied() {
                    resolved_ip = Some(a);
                }
                break;
            }
            Err(dns::GetQueryResultError::Pending) => {}
            Err(dns::GetQueryResultError::Failed) => {
                return Err("smoltcp DNS query localhost failed");
            }
        }
        boot::stall(Duration::from_millis(2));
    }
    sockets.remove(dns_handle);
    let resolved_ip = resolved_ip.ok_or("smoltcp DNS query localhost timeout")?;
    if resolved_ip != Ipv4Addr::new(127, 0, 0, 1) {
        return Err("smoltcp DNS resolved localhost to unexpected IP");
    }
    log_line(&format!("dns_resolved host=localhost ip={resolved_ip}"));

    // 2. 3x ICMPv4 Echo to gateway
    let icmp_rx = icmp::PacketBuffer::new(vec![icmp::PacketMetadata::EMPTY; 8], vec![0u8; 1024]);
    let icmp_tx = icmp::PacketBuffer::new(vec![icmp::PacketMetadata::EMPTY; 8], vec![0u8; 1024]);
    let mut icmp_sock = icmp::Socket::new(icmp_rx, icmp_tx);
    icmp_sock
        .bind(icmp::Endpoint::Ident(0xe100))
        .map_err(|_| "icmp bind failed")?;
    let icmp_handle = sockets.add(icmp_sock);

    let mut icmp_ok = 0u32;
    for seq in 1u16..=3 {
        let repr = Icmpv4Repr::EchoRequest {
            ident: 0xe100,
            seq_no: seq,
            data: b"uefi-drivers-e1000",
        };
        let sock = sockets.get_mut::<icmp::Socket>(icmp_handle);
        let buf = sock
            .send(repr.buffer_len(), IpAddress::Ipv4(gw))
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
                        if ident == 0xe100 && seq_no == seq {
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
            return Err("ICMP echo timeout");
        }
    }
    sockets.remove(icmp_handle);

    // 3. TCP HTTP GET 64 KiB payload & SHA-256 verification
    let tcp_rx = tcp::SocketBuffer::new(vec![0u8; 64 * 1024]);
    let tcp_tx = tcp::SocketBuffer::new(vec![0u8; 8 * 1024]);
    let tcp_handle = sockets.add(tcp::Socket::new(tcp_rx, tcp_tx));
    {
        let sock = sockets.get_mut::<tcp::Socket>(tcp_handle);
        sock.connect(
            iface.context(),
            (IpAddress::Ipv4(HTTP_HOST_IP), HTTP_PORT),
            49152,
        )
        .map_err(|_| "tcp connect failed")?;
    }

    let mut sent_req = false;
    let mut raw_resp = Vec::with_capacity(66 * 1024);
    let tcp_deadline = dev.now_ms() + 15_000;
    while dev.now_ms() < tcp_deadline {
        let _ = iface.poll(Instant::from_millis(dev.now_ms()), &mut dev, &mut sockets);
        let sock = sockets.get_mut::<tcp::Socket>(tcp_handle);
        if !sent_req && sock.can_send() {
            let req = b"GET /payload HTTP/1.0\r\nHost: 10.0.2.100\r\nConnection: close\r\n\r\n";
            let _ = sock.send_slice(req);
            sent_req = true;
        }
        while sock.can_recv() {
            let mut tmp = [0u8; 4096];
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
    if body.len() != 65536 {
        return Err("HTTP body length != 65536");
    }
    let digest = Sha256::digest(body);
    let mut hex = alloc::string::String::with_capacity(64);
    for b in digest {
        let _ = write!(hex, "{b:02x}");
    }

    let (rx, tx) = dev.stats();
    dev.shutdown();
    log_line(&format!(
        "UDRV_E1000_PASS mac={:02x}:{:02x}:{:02x}:{:02x}:{:02x}:{:02x} ip={ip} icmp={icmp_ok}/3 tcp_bytes={} sha256={hex} rx={rx} tx={tx}",
        mac[0],
        mac[1],
        mac[2],
        mac[3],
        mac[4],
        mac[5],
        body.len()
    ));
    Ok(())
}

#[entry]
fn main() -> Status {
    let _ = uefi::helpers::init();
    if let Err(msg) = run_demo() {
        log_line(&format!("UDRV_E1000_FAIL reason={msg}"));
    }
    boot::stall(Duration::from_millis(100));
    runtime::reset(ResetType::SHUTDOWN, Status::SUCCESS, None);
}
