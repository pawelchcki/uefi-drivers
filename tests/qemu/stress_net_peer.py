#!/usr/bin/env python3
"""Shared pure-Python L3/L4 stress responder (ARP, DHCPv4, ICMP, streaming TCP RW)
with windowing, fast retransmit, and hostile-packet injection hooks for QEMU tests.
"""

import hashlib
import struct
import time


def ip_checksum(data: bytes) -> int:
    if len(data) % 2:
        data += b"\x00"
    s = sum(struct.unpack(f"!{len(data)//2}H", data))
    while s >> 16:
        s = (s & 0xFFFF) + (s >> 16)
    return (~s) & 0xFFFF


def gen_pattern(length: int, mul: int, shift: int, salt: int) -> bytes:
    out = bytearray(length)
    for i in range(length):
        out[i] = ((i * mul) ^ (i >> shift) ^ salt) & 0xFF
    return bytes(out)


class TcpConn:
    """Minimal reliable TCP endpoint supporting bulk RX, bulk TX, and full-duplex echo."""

    def __init__(self, sport: int, dport: int, client_isn: int, mode: str,
                 download_data: bytes = b"", upload_target: int = 0):
        self.sport = sport  # server port (9001/9002/9003)
        self.dport = dport  # client port
        self.mode = mode    # "download" | "upload" | "echo"
        self.iss = 0x20000000 + (dport * 65537 & 0x0FFFFFFF)
        self.snd_una = self.iss
        self.snd_nxt = self.iss
        self.rcv_nxt = (client_isn + 1) & 0xFFFFFFFF
        self.peer_wnd = 16384
        self.syn_acked = False
        self.fin_sent = False
        self.closed = False
        self.last_tx_time = time.monotonic()
        self.dup_acks = 0

        self.tx_buf = bytearray(download_data) if mode == "download" else bytearray()
        self.tx_eof_len = len(download_data) if mode == "download" else None
        self.rx_target = upload_target
        self.rx_bytes = 0
        self.rx_sha = hashlib.sha256()
        self.rx_done = False

    def seq_to_tx_off(self, seq: int) -> int:
        return (seq - self.iss - 1) & 0xFFFFFFFF


class StressNetPeer:
    """Handles Ethernet frames (ARP, DHCPv4, ICMPv4, TCP ports 9001/9002/9003)."""

    def __init__(self, server_mac: bytes, client_mac: bytes, server_ip: bytes, client_ip: bytes,
                 download_bytes: bytes, upload_expected_bytes: int, echo_expected_bytes: int,
                 send_eth_fn, hostile_hook=None):
        self.server_mac = server_mac
        self.client_mac = client_mac
        self.server_ip = server_ip
        self.client_ip = client_ip
        self.download_bytes = download_bytes
        self.upload_expected_bytes = upload_expected_bytes
        self.echo_expected_bytes = echo_expected_bytes
        self.send_eth = send_eth_fn
        self.hostile_hook = hostile_hook

        self.conns: dict[tuple[int, int], TcpConn] = {}
        self.icmp_replies = 0
        self.dhcp_acks = 0
        self.upload_sha256 = None
        self.upload_len = 0
        self.echo_sha256 = None
        self.echo_len = 0
        self.tcp_packets_handled = 0

    def _build_ipv4(self, proto: int, payload: bytes) -> bytes:
        tot = 20 + len(payload)
        hdr = struct.pack(
            "!BBHHHBBH4s4s",
            0x45, 0, tot, 0x1234, 0, 64, proto, 0, self.server_ip, self.client_ip,
        )
        csum = ip_checksum(hdr)
        hdr = hdr[:10] + struct.pack("!H", csum) + hdr[12:]
        return hdr + payload

    def _send_ipv4(self, proto: int, payload: bytes):
        eth = self.client_mac + self.server_mac + struct.pack("!H", 0x0800) + self._build_ipv4(proto, payload)
        self.send_eth(eth)

    def _send_tcp(self, conn: TcpConn, flags: int, seq: int, data: bytes = b""):
        tcp_hdr = struct.pack(
            "!HHIIBBHHH",
            conn.sport, conn.dport,
            seq & 0xFFFFFFFF, conn.rcv_nxt & 0xFFFFFFFF,
            0x50, flags, 32768, 0, 0,
        )
        pseudo = struct.pack("!4s4sBBH", self.server_ip, self.client_ip, 0, 6, len(tcp_hdr) + len(data))
        csum = ip_checksum(pseudo + tcp_hdr + data)
        seg = tcp_hdr[:16] + struct.pack("!H", csum) + tcp_hdr[18:] + data
        self._send_ipv4(6, seg)
        conn.last_tx_time = time.monotonic()

    def _pump_conn_tx(self, conn: TcpConn):
        if not conn.syn_acked or conn.closed:
            return
        mss = 1400
        # Cap in-flight window to avoid overflowing lwIP/NIC rings while staying fast
        max_inflight = min(conn.peer_wnd, 16384)
        una_off = conn.seq_to_tx_off(conn.snd_una)
        nxt_off = conn.seq_to_tx_off(conn.snd_nxt)

        while nxt_off < len(conn.tx_buf) and (nxt_off - una_off) < max_inflight:
            take = min(mss, len(conn.tx_buf) - nxt_off, max_inflight - (nxt_off - una_off))
            if take <= 0:
                break
            chunk = bytes(conn.tx_buf[nxt_off : nxt_off + take])
            self._send_tcp(conn, 0x18, (conn.iss + 1 + nxt_off) & 0xFFFFFFFF, chunk)
            nxt_off += take
            conn.snd_nxt = (conn.iss + 1 + nxt_off) & 0xFFFFFFFF

        if not conn.fin_sent and conn.tx_eof_len is not None and nxt_off >= conn.tx_eof_len:
            self._send_tcp(conn, 0x11, conn.snd_nxt)  # FIN|ACK
            conn.snd_nxt = (conn.snd_nxt + 1) & 0xFFFFFFFF
            conn.fin_sent = True

    def tick(self):
        """Retransmit any stalled TCP segment after 120 ms."""
        now = time.monotonic()
        for conn in list(self.conns.values()):
            if conn.closed or not conn.syn_acked:
                continue
            if conn.snd_una != conn.snd_nxt and (now - conn.last_tx_time) > 0.12:
                una_off = conn.seq_to_tx_off(conn.snd_una)
                if una_off < len(conn.tx_buf):
                    chunk = bytes(conn.tx_buf[una_off : una_off + 1400])
                    self._send_tcp(conn, 0x18, conn.snd_una, chunk)
                elif conn.fin_sent:
                    self._send_tcp(conn, 0x11, conn.snd_una)

    def _handle_arp(self, payload: bytes):
        if len(payload) < 28:
            return
        op = struct.unpack("!H", payload[6:8])[0]
        sha, spa, tpa = payload[8:14], payload[14:18], payload[24:28]
        if op == 1 and tpa == self.server_ip:
            reply = struct.pack("!HHBBH", 1, 0x0800, 6, 4, 2) + self.server_mac + self.server_ip + sha + spa
            self.send_eth(sha + self.server_mac + struct.pack("!H", 0x0806) + reply)

    def _handle_dhcp(self, udp_payload: bytes, sport: int):
        if len(udp_payload) < 240 or udp_payload[236:240] != b"\x63\x82\x53\x63":
            return
        xid = udp_payload[4:8]
        chaddr = udp_payload[28:34]
        msg_type = 0
        pos = 240
        while pos < len(udp_payload):
            opt = udp_payload[pos]
            if opt == 255:
                break
            if opt == 0:
                pos += 1
                continue
            if pos + 2 > len(udp_payload):
                break
            olen = udp_payload[pos + 1]
            if opt == 53 and olen >= 1 and pos + 2 + olen <= len(udp_payload):
                msg_type = udp_payload[pos + 2]
            pos += 2 + olen

        reply_type = 2 if msg_type == 1 else (5 if msg_type == 3 else 0)
        if not reply_type:
            return
        if reply_type == 5:
            self.dhcp_acks += 1

        bootp = bytearray(240)
        bootp[0] = 2
        bootp[1] = 1
        bootp[2] = 6
        bootp[4:8] = xid
        bootp[16:20] = self.client_ip
        bootp[20:24] = self.server_ip
        bootp[28:34] = chaddr
        bootp[236:240] = b"\x63\x82\x53\x63"
        opts = bytes([
            53, 1, reply_type,
            54, 4, *self.server_ip,
            51, 4, 0, 0, 14, 16,
            1, 4, 255, 255, 255, 0,
            3, 4, *self.server_ip,
            6, 4, *self.server_ip,
            255,
        ])
        dhcp_pkt = bytes(bootp) + opts
        udp = struct.pack("!HHHH", 67, sport, 8 + len(dhcp_pkt), 0) + dhcp_pkt
        self._send_ipv4(17, udp)

    def _handle_tcp(self, payload: bytes):
        if len(payload) < 20:
            return
        dport, sport, seq, ack, off_flags, flags, wnd = struct.unpack("!HHIIBBH", payload[:16])
        hdr_len = (off_flags >> 4) * 4
        if hdr_len < 20 or hdr_len > len(payload):
            return
        data = payload[hdr_len:]
        key = (sport, dport)  # (server_port, client_port)

        self.tcp_packets_handled += 1
        if self.hostile_hook and (self.tcp_packets_handled % 45 == 0):
            self.hostile_hook(self.tcp_packets_handled)

        if flags & 0x04:  # RST
            self.conns.pop(key, None)
            return

        if flags & 0x02:  # SYN
            if sport == 9001:
                conn = TcpConn(sport, dport, seq, "download", download_data=self.download_bytes)
            elif sport == 9002:
                conn = TcpConn(sport, dport, seq, "upload", upload_target=self.upload_expected_bytes)
            elif sport == 9003:
                conn = TcpConn(sport, dport, seq, "echo", upload_target=self.echo_expected_bytes)
            else:
                return
            conn.peer_wnd = max(wnd, 1460)
            self.conns[key] = conn
            self._send_tcp(conn, 0x12, conn.iss)  # SYN|ACK
            conn.snd_nxt = (conn.iss + 1) & 0xFFFFFFFF
            return

        conn = self.conns.get(key)
        if not conn:
            return

        conn.peer_wnd = max(wnd, 1460)

        if flags & 0x10:  # ACK
            if not conn.syn_acked and ack == ((conn.iss + 1) & 0xFFFFFFFF):
                conn.syn_acked = True
                conn.snd_una = ack
            else:
                diff = (ack - conn.snd_una) & 0xFFFFFFFF
                if 0 < diff < 0x80000000:
                    conn.snd_una = ack
                    conn.dup_acks = 0
                elif diff == 0 and conn.snd_una != conn.snd_nxt and len(data) == 0:
                    conn.dup_acks += 1
                    if conn.dup_acks >= 3:
                        conn.dup_acks = 0
                        una_off = conn.seq_to_tx_off(conn.snd_una)
                        if una_off < len(conn.tx_buf):
                            chunk = bytes(conn.tx_buf[una_off : una_off + 1400])
                            self._send_tcp(conn, 0x18, conn.snd_una, chunk)

        need_ack = False
        if data:
            if seq == conn.rcv_nxt:
                conn.rcv_nxt = (conn.rcv_nxt + len(data)) & 0xFFFFFFFF
                conn.rx_bytes += len(data)
                conn.rx_sha.update(data)
                need_ack = True

                if conn.mode == "echo":
                    conn.tx_buf.extend(data)
                    if conn.rx_bytes >= conn.rx_target and not conn.rx_done:
                        conn.rx_done = True
                        conn.tx_eof_len = len(conn.tx_buf)
                        self.echo_len = conn.rx_bytes
                        self.echo_sha256 = conn.rx_sha.hexdigest()
                elif conn.mode == "upload":
                    if conn.rx_bytes >= conn.rx_target and not conn.rx_done:
                        conn.rx_done = True
                        self.upload_len = conn.rx_bytes
                        self.upload_sha256 = conn.rx_sha.hexdigest()
                        conn.tx_buf.extend(b"OK\r\n")
                        conn.tx_eof_len = len(conn.tx_buf)
            else:
                # Out-of-order segment: send immediate duplicate ACK so lwIP fast-retransmits
                need_ack = True

        if flags & 0x01:  # FIN
            if seq + len(data) == conn.rcv_nxt:
                conn.rcv_nxt = (conn.rcv_nxt + 1) & 0xFFFFFFFF
            self._send_tcp(conn, 0x10, conn.snd_nxt)
            if conn.fin_sent:
                conn.closed = True
            return

        before_nxt = conn.snd_nxt
        self._pump_conn_tx(conn)
        if need_ack and conn.snd_nxt == before_nxt:
            self._send_tcp(conn, 0x10, conn.snd_nxt)

    def handle_eth_frame(self, frame: bytes):
        if len(frame) < 14:
            return
        ethertype = struct.unpack("!H", frame[12:14])[0]
        payload = frame[14:]
        if ethertype == 0x0806:
            self._handle_arp(payload)
        elif ethertype == 0x0800 and len(payload) >= 20:
            ihl = (payload[0] & 0x0F) * 4
            tot = struct.unpack("!H", payload[2:4])[0]
            proto = payload[9]
            if ihl < 20 or tot < ihl or tot > len(payload):
                return
            ip_data = payload[ihl:tot]
            if proto == 1 and len(ip_data) >= 8 and ip_data[0] == 8:
                # ICMP Echo Request -> Reply
                reply = bytes([0, 0, 0, 0]) + ip_data[4:]
                csum = ip_checksum(reply)
                reply = reply[:2] + struct.pack("!H", csum) + reply[4:]
                self.icmp_replies += 1
                self._send_ipv4(1, reply)
            elif proto == 17 and len(ip_data) >= 8:
                sport, dport = struct.unpack("!HH", ip_data[:4])
                if dport == 67:
                    self._handle_dhcp(ip_data[8:], sport)
            elif proto == 6:
                self._handle_tcp(ip_data)
