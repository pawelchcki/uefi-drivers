use alloc::{format, string::String, vec, vec::Vec};
use core::{fmt::Write as _, net::Ipv4Addr, time::Duration};
use sha2::{Digest, Sha256};
use smoltcp::{
    iface::{Config, Interface, SocketSet},
    phy::ChecksumCapabilities,
    socket::{dhcpv4, dns, icmp, tcp},
    time::Instant,
    wire::{DnsQueryType, EthernetAddress, Icmpv4Packet, Icmpv4Repr, IpAddress, IpCidr, Ipv4Cidr},
};
use uefi::boot;
use uefi_drivers::DdeNetDevice;

use crate::common::log_line;

pub struct NetCheckSpec<'a> {
    pub random_seed: u64,
    pub default_gw: Ipv4Addr,
    pub default_dns: Ipv4Addr,
    pub dns_host: &'a str,
    pub expected_dns_ip: Ipv4Addr,
    pub icmp_ident: u16,
    pub icmp_payload: &'a [u8],
    pub icmp_to_resolved: bool,
    pub http_host_override: Option<Ipv4Addr>,
    pub http_port: u16,
    pub http_req: &'a [u8],
    pub expected_body_len: usize,
    pub tcp_rx_cap: usize,
    pub local_port: u16,
}

pub struct NetCheckResult {
    pub ip: Ipv4Addr,
    pub icmp_ok: u32,
    pub body_len: usize,
    pub sha256_hex: String,
}

fn poll_iface(iface: &mut Interface, dev: &mut DdeNetDevice, sockets: &mut SocketSet<'_>) {
    let _ = iface.poll(Instant::from_millis(dev.now_ms()), dev, sockets);
}

fn dhcp_configure(
    iface: &mut Interface,
    sockets: &mut SocketSet<'_>,
    dev: &mut DdeNetDevice,
    default_gw: Ipv4Addr,
    default_dns: Ipv4Addr,
) -> Result<(Ipv4Cidr, Ipv4Addr, Ipv4Addr), &'static str> {
    let handle = sockets.add(dhcpv4::Socket::new());
    let deadline = dev.now_ms() + 18_000;
    let mut leased = None;
    while dev.now_ms() < deadline {
        poll_iface(iface, dev, sockets);
        if let Some(dhcpv4::Event::Configured(c)) = sockets.get_mut::<dhcpv4::Socket>(handle).poll()
        {
            leased = Some((
                c.address,
                c.router.unwrap_or(default_gw),
                c.dns_servers.first().copied().unwrap_or(default_dns),
            ));
            break;
        }
        boot::stall(Duration::from_millis(5));
    }
    sockets.remove(handle);

    let (cidr, gw, dns_ip) = leased.ok_or("DHCPv4 timeout")?;
    iface.update_ip_addrs(|addrs| {
        addrs.clear();
        let _ = addrs.push(IpCidr::Ipv4(cidr));
    });
    let _ = iface.routes_mut().add_default_ipv4_route(gw);
    log_line(&format!("dhcp_bound ip={cidr} gw={gw} dns={dns_ip}"));
    Ok((cidr, gw, dns_ip))
}

fn dns_resolve(
    iface: &mut Interface,
    sockets: &mut SocketSet<'_>,
    dev: &mut DdeNetDevice,
    dns_ip: Ipv4Addr,
    host: &str,
    expected: Ipv4Addr,
) -> Result<Ipv4Addr, &'static str> {
    let servers = [IpAddress::Ipv4(dns_ip)];
    let handle = sockets.add(dns::Socket::new(&servers, vec![]));
    let query = sockets
        .get_mut::<dns::Socket>(handle)
        .start_query(iface.context(), host, DnsQueryType::A)
        .map_err(|_| "smoltcp DNS start_query failed")?;

    let mut resolved = None;
    let deadline = dev.now_ms() + 5_000;
    while dev.now_ms() < deadline {
        poll_iface(iface, dev, sockets);
        match sockets.get_mut::<dns::Socket>(handle).get_query_result(query) {
            Ok(addrs) => {
                if let Some(IpAddress::Ipv4(a)) = addrs.first().copied() {
                    resolved = Some(a);
                }
                break;
            }
            Err(dns::GetQueryResultError::Pending) => {}
            Err(dns::GetQueryResultError::Failed) => {
                sockets.remove(handle);
                return Err("smoltcp DNS query failed");
            }
        }
        boot::stall(Duration::from_millis(2));
    }
    sockets.remove(handle);

    let ip = resolved.ok_or("smoltcp DNS query timeout")?;
    if ip != expected {
        return Err("smoltcp DNS resolved unexpected IP");
    }
    log_line(&format!("dns_resolved host={host} ip={ip}"));
    Ok(ip)
}

fn icmp_ping(
    iface: &mut Interface,
    sockets: &mut SocketSet<'_>,
    dev: &mut DdeNetDevice,
    target: Ipv4Addr,
    ident: u16,
    payload: &[u8],
) -> Result<u32, &'static str> {
    let rx = icmp::PacketBuffer::new(vec![icmp::PacketMetadata::EMPTY; 8], vec![0u8; 1024]);
    let tx = icmp::PacketBuffer::new(vec![icmp::PacketMetadata::EMPTY; 8], vec![0u8; 1024]);
    let mut sock = icmp::Socket::new(rx, tx);
    sock.bind(icmp::Endpoint::Ident(ident))
        .map_err(|_| "icmp bind failed")?;
    let handle = sockets.add(sock);
    let csum = ChecksumCapabilities::default();

    let mut ok = 0u32;
    for seq in 1u16..=3 {
        let repr = Icmpv4Repr::EchoRequest {
            ident,
            seq_no: seq,
            data: payload,
        };
        let buf = sockets
            .get_mut::<icmp::Socket>(handle)
            .send(repr.buffer_len(), IpAddress::Ipv4(target))
            .map_err(|_| "icmp send failed")?;
        repr.emit(&mut Icmpv4Packet::new_unchecked(buf), &csum);

        let deadline = dev.now_ms() + 3_000;
        let mut got = false;
        while dev.now_ms() < deadline {
            poll_iface(iface, dev, sockets);
            if let Ok((data, _)) = sockets.get_mut::<icmp::Socket>(handle).recv()
                && let Ok(pkt) = Icmpv4Packet::new_checked(data)
                && let Ok(Icmpv4Repr::EchoReply { ident: rx_id, seq_no, .. }) =
                    Icmpv4Repr::parse(&pkt, &csum)
                && rx_id == ident
                && seq_no == seq
            {
                got = true;
                ok += 1;
                break;
            }
            boot::stall(Duration::from_millis(2));
        }
        if !got {
            sockets.remove(handle);
            return Err("ICMP echo timeout");
        }
    }
    sockets.remove(handle);
    Ok(ok)
}

fn http_get_sha256(
    iface: &mut Interface,
    sockets: &mut SocketSet<'_>,
    dev: &mut DdeNetDevice,
    spec: &NetCheckSpec<'_>,
    target: Ipv4Addr,
) -> Result<(usize, String), &'static str> {
    let rx = tcp::SocketBuffer::new(vec![0u8; spec.tcp_rx_cap]);
    let tx = tcp::SocketBuffer::new(vec![0u8; 8 * 1024]);
    let handle = sockets.add(tcp::Socket::new(rx, tx));
    sockets
        .get_mut::<tcp::Socket>(handle)
        .connect(iface.context(), (IpAddress::Ipv4(target), spec.http_port), spec.local_port)
        .map_err(|_| "tcp connect failed")?;

    let mut sent = false;
    let mut resp = Vec::with_capacity(spec.expected_body_len + 2048);
    let deadline = dev.now_ms() + 15_000;
    while dev.now_ms() < deadline {
        poll_iface(iface, dev, sockets);
        let sock = sockets.get_mut::<tcp::Socket>(handle);
        if !sent && sock.can_send() {
            let _ = sock.send_slice(spec.http_req);
            sent = true;
        }
        while sock.can_recv() {
            let mut tmp = [0u8; 4096];
            match sock.recv_slice(&mut tmp) {
                Ok(n) if n > 0 => resp.extend_from_slice(&tmp[..n]),
                _ => break,
            }
        }
        if sent && !sock.may_recv() && sock.recv_queue() == 0 {
            break;
        }
        boot::stall(Duration::from_millis(2));
    }
    sockets.remove(handle);

    let sep = resp
        .windows(4)
        .position(|w| w == b"\r\n\r\n")
        .ok_or("HTTP response missing header separator")?;
    let body = &resp[sep + 4..];
    if body.len() != spec.expected_body_len {
        return Err("HTTP body length mismatch");
    }
    let mut hex = String::with_capacity(64);
    for b in Sha256::digest(body) {
        let _ = write!(hex, "{b:02x}");
    }
    Ok((body.len(), hex))
}

pub fn run_smoltcp_checks(
    dev: &mut DdeNetDevice,
    spec: &NetCheckSpec<'_>,
) -> Result<NetCheckResult, &'static str> {
    let mut cfg = Config::new(EthernetAddress(dev.mac()).into());
    cfg.random_seed = spec.random_seed;
    let now = Instant::from_millis(dev.now_ms());
    let mut iface = Interface::new(cfg, dev, now);
    let mut sockets = SocketSet::new(vec![]);

    let (cidr, gw, dns_ip) =
        dhcp_configure(&mut iface, &mut sockets, dev, spec.default_gw, spec.default_dns)?;
    let resolved = dns_resolve(
        &mut iface,
        &mut sockets,
        dev,
        dns_ip,
        spec.dns_host,
        spec.expected_dns_ip,
    )?;
    let icmp_target = if spec.icmp_to_resolved { resolved } else { gw };
    let icmp_ok = icmp_ping(
        &mut iface,
        &mut sockets,
        dev,
        icmp_target,
        spec.icmp_ident,
        spec.icmp_payload,
    )?;
    let http_target = spec.http_host_override.unwrap_or(resolved);
    let (body_len, sha256_hex) = http_get_sha256(&mut iface, &mut sockets, dev, spec, http_target)?;

    Ok(NetCheckResult {
        ip: cidr.address(),
        icmp_ok,
        body_len,
        sha256_hex,
    })
}
