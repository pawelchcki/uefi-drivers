#!/usr/bin/env python3
"""QEMU OVMF KVM verification for full 802.11 STA MLME + WPA2-PSK 4-Way Handshake +
AES-CCMP-128 encryption + smoltcp DHCP/ICMP/TCP inside UEFI via dde_linux + dde_mac80211.

An independent pure-Python Virtual WPA2-PSK 802.11 Access Point talks raw L2 frames
over QEMU `-netdev dgram` (EtherType 0x88B5 air medium over real PCI e1000 DMA) and
strictly rejects any unencrypted Data frame after the 4-way handshake completes.
"""

import hashlib
import hmac
import os
import pathlib
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading


AP_BSSID = bytes([0x02, 0x72, 0x7a, 0x00, 0x00, 0x01])
STA_MAC = bytes([0x52, 0x54, 0x00, 0xde, 0xad, 0x02])
AP_SSID = b"UEFI-Drivers-Lab"
AP_PASS = b"uefi-wpa2-secret-2026"
AP_CHANNEL = 6
AP_IP = bytes([10, 88, 0, 1])
STA_IP = bytes([10, 88, 0, 15])
AIR_ETHERTYPE = 0x88B5
LLC_SNAP = bytes([0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00])
RSN_IE = bytes([
    48, 20, 0x01, 0x00,
    0x00, 0x0f, 0xac, 0x04,
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x04,
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x02,
    0x00, 0x00,
])

# ---------------------------------------------------------------------------
# Independent pure-Python AES-128 + RFC 3394 Key Wrap + IEEE 802.11i CCMP-128
# ---------------------------------------------------------------------------
SBOX = [
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16,
]
RCON = [0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36]


def xtime(x):
    return ((x << 1) ^ 0x1b) & 0xff if (x & 0x80) else (x << 1)


def aes128_expand(key: bytes):
    rk = list(key)
    for i in range(16, 176, 4):
        t = rk[i - 4 : i]
        if i % 16 == 0:
            t = [SBOX[t[1]] ^ RCON[i // 16 - 1], SBOX[t[2]], SBOX[t[3]], SBOX[t[0]]]
        for j in range(4):
            rk.append(rk[i - 16 + j] ^ t[j])
    return rk


def aes128_enc_rk(rk, block: bytes) -> bytes:
    s = [block[i] ^ rk[i] for i in range(16)]
    for r in range(1, 11):
        s = [SBOX[b] for b in s]
        s[1], s[5], s[9], s[13] = s[5], s[9], s[13], s[1]
        s[2], s[10] = s[10], s[2]
        s[6], s[14] = s[14], s[6]
        s[15], s[11], s[7], s[3] = s[11], s[7], s[3], s[15]
        if r < 10:
            for c in range(0, 16, 4):
                a0, a1, a2, a3 = s[c], s[c + 1], s[c + 2], s[c + 3]
                xr = a0 ^ a1 ^ a2 ^ a3
                s[c] ^= xr ^ xtime(a0 ^ a1)
                s[c + 1] ^= xr ^ xtime(a1 ^ a2)
                s[c + 2] ^= xr ^ xtime(a2 ^ a3)
                s[c + 3] ^= xr ^ xtime(a3 ^ a0)
        base = r * 16
        for i in range(16):
            s[i] ^= rk[base + i]
    return bytes(s)


def aes_key_wrap(kek: bytes, plaintext: bytes) -> bytes:
    rk = aes128_expand(kek)
    n = len(plaintext) // 8
    r = [bytearray(plaintext[i * 8 : (i + 1) * 8]) for i in range(n)]
    a = bytearray(b"\xa6" * 8)
    for j in range(6):
        for i in range(1, n + 1):
            b = aes128_enc_rk(rk, bytes(a) + bytes(r[i - 1]))
            t = n * j + i
            a = bytearray(b[k] ^ ((t >> (56 - k * 8)) & 0xff) for k in range(8))
            r[i - 1] = bytearray(b[8:])
    return bytes(a) + b"".join(bytes(x) for x in r)


def prf384(pmk: bytes, aa: bytes, spa: bytes, anonce: bytes, snonce: bytes) -> bytes:
    a, b = (aa, spa) if aa < spa else (spa, aa)
    n1, n2 = (anonce, snonce) if anonce < snonce else (snonce, anonce)
    ctx = a + b + n1 + n2
    out = b""
    for i in range(3):
        out += hmac.new(pmk, b"Pairwise key expansion\x00" + ctx + bytes([i]), hashlib.sha1).digest()
    return out[:48]


def ccmp_nonce_aad(hdr: bytes, pn: int):
    nonce = bytes([0]) + hdr[10:16] + bytes([
        (pn >> 40) & 0xff, (pn >> 32) & 0xff, (pn >> 24) & 0xff,
        (pn >> 16) & 0xff, (pn >> 8) & 0xff, pn & 0xff,
    ])
    aad = bytes([hdr[0] & 0x8f, (hdr[1] & 0xc7) | 0x40]) + hdr[4:22] + bytes([hdr[22] & 0x0f, 0])
    return nonce, aad


def ccmp_cbc_mac(rk, nonce: bytes, aad: bytes, plain: bytes) -> bytes:
    b0 = bytes([0x59]) + nonce + struct.pack("!H", len(plain))
    x = aes128_enc_rk(rk, b0)
    aad_padded = struct.pack("!H", len(aad)) + aad
    aad_padded += b"\x00" * ((16 - len(aad_padded) % 16) % 16)
    for off in range(0, len(aad_padded), 16):
        x = aes128_enc_rk(rk, bytes(x[i] ^ aad_padded[off + i] for i in range(16)))
    for off in range(0, len(plain), 16):
        blk = plain[off : off + 16].ljust(16, b"\x00")
        x = aes128_enc_rk(rk, bytes(x[i] ^ blk[i] for i in range(16)))
    return x[:8]


def ccmp_ctr(rk, nonce: bytes, data: bytes, mic: bytes):
    s0 = aes128_enc_rk(rk, bytes([1]) + nonce + b"\x00\x00")
    out_mic = bytes(mic[i] ^ s0[i] for i in range(8))
    out = bytearray(len(data))
    blk_idx = 1
    for off in range(0, len(data), 16):
        s = aes128_enc_rk(rk, bytes([1]) + nonce + struct.pack("!H", blk_idx))
        chunk = data[off : off + 16]
        for i, v in enumerate(chunk):
            out[off + i] = v ^ s[i]
        blk_idx += 1
    return bytes(out), out_mic


def ccmp_encrypt(rk, key_id: int, pn: int, hdr: bytes, plain: bytes) -> bytes:
    hdr_p = bytes([hdr[0], hdr[1] | 0x40]) + hdr[2:24]
    ccmp_hdr = bytes([
        pn & 0xff, (pn >> 8) & 0xff, 0, 0x20 | ((key_id & 3) << 6),
        (pn >> 16) & 0xff, (pn >> 24) & 0xff, (pn >> 32) & 0xff, (pn >> 40) & 0xff,
    ])
    nonce, aad = ccmp_nonce_aad(hdr_p, pn)
    raw_mic = ccmp_cbc_mac(rk, nonce, aad, plain)
    ct, enc_mic = ccmp_ctr(rk, nonce, plain, raw_mic)
    return hdr_p + ccmp_hdr + ct + enc_mic


def ccmp_decrypt(rk, frame: bytes):
    if len(frame) < 40 or not (frame[1] & 0x40):
        return None
    ccmp = frame[24:32]
    if not (ccmp[3] & 0x20):
        return None
    pn = (ccmp[0] | (ccmp[1] << 8) | (ccmp[4] << 16) |
          (ccmp[5] << 24) | (ccmp[6] << 32) | (ccmp[7] << 40))
    ct = frame[32:-8]
    enc_mic = frame[-8:]
    nonce, aad = ccmp_nonce_aad(frame[:24], pn)
    plain, dec_mic = ccmp_ctr(rk, nonce, ct, enc_mic)
    calc_mic = ccmp_cbc_mac(rk, nonce, aad, plain)
    if not hmac.compare_digest(dec_mic, calc_mic):
        return None
    hdr_clear = bytes([frame[0], frame[1] & ~0x40]) + frame[2:24]
    return hdr_clear, plain, pn


def ip_checksum(data: bytes) -> int:
    if len(data) % 2:
        data += b"\x00"
    s = sum(struct.unpack(f"!{len(data)//2}H", data))
    while s >> 16:
        s = (s & 0xffff) + (s >> 16)
    return (~s) & 0xffff


def build_payload() -> bytes:
    out = bytearray(32768)
    for i in range(32768):
        out[i] = ((i * 59) ^ (i >> 4) ^ 0x5A) & 0xff
    return bytes(out)


class VirtualWpa2Ap:
    """Pure-Python IEEE 802.11i WPA2-PSK AP + L3/L4 DHCP/ICMP/HTTP responder."""

    def __init__(self, listen_sock: socket.socket, payload: bytes):
        self.sock = listen_sock
        self.conn = None
        self.payload = payload
        self.http_resp = (
            b"HTTP/1.0 200 OK\r\n"
            + f"Content-Length: {len(payload)}\r\n".encode()
            + b"Connection: close\r\n\r\n"
            + payload
        )
        self.pmk = hashlib.pbkdf2_hmac("sha1", AP_PASS, AP_SSID, 4096, 32)
        self.anonce = bytes((0xA0 + i) & 0xff for i in range(32))
        self.gtk = bytes((0x30 + i) & 0xff for i in range(16))
        self.kck = self.kek = self.tk = None
        self.tk_rk = self.gtk_rk = None
        self.handshake_done = False
        self.seq = 0
        self.tx_pn_ucast = 1
        self.tx_pn_mcast = 1
        self.enc_rx_frames = 0
        self.enc_tx_frames = 0
        self.unenc_rejected = 0
        self.dns_queries = 0
        # Minimal TCP state for single HTTP GET
        self.tcp_client_port = 0
        self.tcp_seq = 0x10000000
        self.tcp_ack = 0
        self.tcp_sent_http = False
        self.stop_event = threading.Event()

    def next_sc(self) -> int:
        s = self.seq
        self.seq = (self.seq + 1) & 0xfff
        return s << 4

    def send_air(self, frame_80211: bytes):
        air = (
            STA_MAC
            + AP_BSSID
            + struct.pack("!HH", AIR_ETHERTYPE, AP_CHANNEL)
            + frame_80211
        )
        if len(air) < 60:
            air += b"\x00" * (60 - len(air))
        if self.conn is not None:
            self.conn.sendall(struct.pack("!I", len(air)) + air)

    def send_eapol(self, eapol: bytes):
        hdr = struct.pack("<HH", 0x0208, 0) + STA_MAC + AP_BSSID + AP_BSSID + struct.pack("<H", self.next_sc())
        self.send_air(hdr + LLC_SNAP + struct.pack("!H", 0x888E) + eapol)

    def send_eth_to_sta(self, dst_mac: bytes, ethertype: int, payload: bytes):
        assert self.handshake_done and self.tk_rk is not None
        hdr = struct.pack("<HH", 0x0208, 0) + dst_mac + AP_BSSID + AP_BSSID + struct.pack("<H", self.next_sc())
        plain = LLC_SNAP + struct.pack("!H", ethertype) + payload
        if dst_mac[0] & 1:
            enc = ccmp_encrypt(self.gtk_rk, 1, self.tx_pn_mcast, hdr, plain)
            self.tx_pn_mcast += 1
        else:
            enc = ccmp_encrypt(self.tk_rk, 0, self.tx_pn_ucast, hdr, plain)
            self.tx_pn_ucast += 1
        self.enc_tx_frames += 1
        self.send_air(enc)

    def send_ipv4(self, proto: int, dst_ip: bytes, dst_mac: bytes, l4: bytes):
        total = 20 + len(l4)
        ip_hdr = struct.pack("!BBHHHBBH4s4s", 0x45, 0, total, 0x1234, 0, 64, proto, 0, AP_IP, dst_ip)
        cs = ip_checksum(ip_hdr)
        ip_hdr = struct.pack("!BBHHHBBH4s4s", 0x45, 0, total, 0x1234, 0, 64, proto, cs, AP_IP, dst_ip)
        self.send_eth_to_sta(dst_mac, 0x0800, ip_hdr + l4)

    def send_tcp(self, dst_port: int, flags: int, seq: int, ack: int, data: bytes = b""):
        hdr = struct.pack("!HHIIBBHHH", 8080, dst_port, seq, ack, 0x50, flags, 65535, 0, 0)
        pseudo = AP_IP + STA_IP + struct.pack("!BBH", 0, 6, len(hdr) + len(data))
        cs = ip_checksum(pseudo + hdr + data)
        hdr = struct.pack("!HHIIBBHHH", 8080, dst_port, seq, ack, 0x50, flags, 65535, cs, 0)
        self.send_ipv4(6, STA_IP, STA_MAC, hdr + data)

    def handle_l2(self, ethertype: int, payload: bytes):
        if ethertype == 0x0806 and len(payload) >= 28:  # ARP
            op = struct.unpack("!H", payload[6:8])[0]
            sha, spa, _, tpa = payload[8:14], payload[14:18], payload[18:24], payload[24:28]
            if op == 1 and tpa == AP_IP:
                rep = struct.pack("!HHBBH", 1, 0x0800, 6, 4, 2) + AP_BSSID + AP_IP + sha + spa
                self.send_eth_to_sta(sha, 0x0806, rep)
            return
        if ethertype != 0x0800 or len(payload) < 20:
            return
        ihl = (payload[0] & 0x0f) * 4
        proto = payload[9]
        src_ip = payload[12:16]
        dst_ip = payload[16:20]
        l4 = payload[ihl:]

        if proto == 17 and len(l4) >= 8:  # UDP (DHCP / DNS)
            sport, dport = struct.unpack("!HH", l4[:4])
            if sport == 68 and dport == 67:
                self.handle_dhcp(l4[8:])
            elif dst_ip == AP_IP and dport == 53 and len(l4) >= 20:
                self.handle_dns(src_ip, sport, l4[8:])
        elif proto == 1 and dst_ip == AP_IP and len(l4) >= 8 and l4[0] == 8:  # ICMP Echo
            rep = bytearray(l4)
            rep[0] = 0
            rep[2] = rep[3] = 0
            cs = ip_checksum(bytes(rep))
            rep[2:4] = struct.pack("!H", cs)
            self.send_ipv4(1, src_ip, STA_MAC, bytes(rep))
        elif proto == 6 and dst_ip == AP_IP and len(l4) >= 20:  # TCP
            sport, dport, seq, ack, doff_r, flags = struct.unpack("!HHIIBB", l4[:14])
            if dport != 8080:
                return
            thlen = (doff_r >> 4) * 4
            data = l4[thlen:]
            if flags & 0x02:  # SYN
                self.tcp_client_port = sport
                self.tcp_seq = 0x20000000
                self.tcp_ack = (seq + 1) & 0xffffffff
                self.tcp_sent_http = False
                self.send_tcp(sport, 0x12, self.tcp_seq, self.tcp_ack)  # SYN-ACK
                self.tcp_seq = (self.tcp_seq + 1) & 0xffffffff
            elif data and not self.tcp_sent_http and b"GET " in data:
                self.tcp_ack = (seq + len(data)) & 0xffffffff
                self.tcp_sent_http = True
                # ACK the GET, then stream 32 KiB HTTP response in 1024B segments + FIN
                self.send_tcp(sport, 0x10, self.tcp_seq, self.tcp_ack)
                for off in range(0, len(self.http_resp), 1024):
                    chunk = self.http_resp[off : off + 1024]
                    is_last = (off + len(chunk) >= len(self.http_resp))
                    fl = 0x19 if is_last else 0x18  # PSH+ACK (+FIN on last)
                    self.send_tcp(sport, fl, self.tcp_seq, self.tcp_ack, chunk)
                    self.tcp_seq = (self.tcp_seq + len(chunk)) & 0xffffffff
                    if is_last:
                        self.tcp_seq = (self.tcp_seq + 1) & 0xffffffff
            elif flags & 0x01:  # FIN
                self.tcp_ack = (seq + 1) & 0xffffffff
                self.send_tcp(sport, 0x10, self.tcp_seq, self.tcp_ack)

    def handle_dhcp(self, bootp: bytes):
        if len(bootp) < 244 or bootp[236:240] != b"\x63\x82\x53\x63":
            return
        xid = bootp[4:8]
        chaddr = bootp[28:34]
        msg_type = 0
        i = 240
        while i < len(bootp) and bootp[i] != 255:
            opt = bootp[i]
            if opt == 0:
                i += 1
                continue
            olen = bootp[i + 1]
            if opt == 53 and olen >= 1:
                msg_type = bootp[i + 2]
            i += 2 + olen
        if msg_type not in (1, 3):
            return
        reply_type = 2 if msg_type == 1 else 5  # OFFER or ACK
        pkt = bytearray(300)
        pkt[0:4] = bytes([2, 1, 6, 0])
        pkt[4:8] = xid
        pkt[16:20] = STA_IP
        pkt[20:24] = AP_IP
        pkt[28:34] = chaddr
        pkt[236:240] = b"\x63\x82\x53\x63"
        opts = bytes([
            53, 1, reply_type,
            54, 4, *AP_IP,
            51, 4, 0, 0, 0x0e, 0x10,
            1, 4, 255, 255, 255, 0,
            3, 4, *AP_IP,
            6, 4, *AP_IP,
            255,
        ])
        pkt[240 : 240 + len(opts)] = opts
        udp = struct.pack("!HHHH", 67, 68, 8 + len(pkt), 0) + bytes(pkt)
        self.send_ipv4(17, b"\xff\xff\xff\xff", STA_MAC, udp)

    def handle_dns(self, src_ip: bytes, sport: int, query: bytes):
        if len(query) < 17:
            return
        txid, flags, qdcount = struct.unpack("!HHH", query[:6])
        if (flags & 0x8000) != 0 or qdcount < 1:
            return
        idx = 12
        labels = []
        while idx < len(query):
            llen = query[idx]
            idx += 1
            if llen == 0:
                break
            if idx + llen > len(query):
                return
            labels.append(query[idx : idx + llen].decode("ascii", errors="ignore").lower())
            idx += llen
        if idx + 4 > len(query):
            return
        qtype, qclass = struct.unpack("!HH", query[idx : idx + 4])
        question = query[12 : idx + 4]
        qname = ".".join(labels)
        if qname == "payload.uefi.test" and qtype == 1 and qclass == 1:
            self.dns_queries += 1
            hdr = struct.pack("!HHHHHH", txid, 0x8180, 1, 1, 0, 0)
            answer = struct.pack("!HHHIH", 0xC00C, 1, 1, 60, 4) + AP_IP
            dns_resp = hdr + question + answer
        else:
            hdr = struct.pack("!HHHHHH", txid, 0x8183, 1, 0, 0, 0)  # NXDOMAIN
            dns_resp = hdr + question
        udp_len = 8 + len(dns_resp)
        udp_hdr = struct.pack("!HHHH", 53, sport, udp_len, 0)
        pseudo = AP_IP + src_ip + struct.pack("!BBH", 0, 17, udp_len)
        cs = ip_checksum(pseudo + udp_hdr + dns_resp) or 0xFFFF
        udp = struct.pack("!HHHH", 53, sport, udp_len, cs) + dns_resp
        self.send_ipv4(17, src_ip, STA_MAC, udp)

    def handle_eapol(self, eapol: bytes):
        if len(eapol) < 99 or eapol[1] != 3 or eapol[4] != 2:
            return
        key_info = struct.unpack("!H", eapol[5:7])[0]
        replay = eapol[9:17]
        snonce = eapol[17:49]
        rx_mic = eapol[81:97]
        body_len = struct.unpack("!H", eapol[2:4])[0]
        full = bytearray(eapol[: 4 + body_len])

        if (key_info & 0x0200) == 0:  # M2 (Pairwise | MIC, not Secure)
            ptk = prf384(self.pmk, AP_BSSID, STA_MAC, self.anonce, snonce)
            self.kck, self.kek, self.tk = ptk[:16], ptk[16:32], ptk[32:48]
            full[81:97] = b"\x00" * 16
            calc = hmac.new(self.kck, bytes(full), hashlib.sha1).digest()[:16]
            if not hmac.compare_digest(calc, rx_mic):
                print("AP: M2 MIC MISMATCH!", flush=True)
                return
            print("AP: M2 MIC verified! Sending M3 with wrapped GTK...", flush=True)
            # Build Key Data: RSN IE (22B) + GTK KDE (24B) + pad to 8B multiple (48B)
            gtk_kde = bytes([0xdd, 22, 0x00, 0x0f, 0xac, 0x01, 0x01, 0x00]) + self.gtk
            kd_plain = RSN_IE + gtk_kde
            if len(kd_plain) % 8 != 0:
                kd_plain += b"\xdd" + b"\x00" * (7 - (len(kd_plain) % 8))
            kd_wrapped = aes_key_wrap(self.kek, kd_plain)
            m3 = bytearray(99 + len(kd_wrapped))
            m3[0:4] = struct.pack("!BBH", 2, 3, len(m3) - 4)
            m3[4] = 2
            m3[5:9] = struct.pack("!HH", 0x13CA, 16)  # Ver2|Pairwise|Install|Ack|MIC|Secure|EncKD
            m3[9:17] = struct.pack("!Q", 2)
            m3[17:49] = self.anonce
            m3[97:99] = struct.pack("!H", len(kd_wrapped))
            m3[99:] = kd_wrapped
            mic = hmac.new(self.kck, bytes(m3), hashlib.sha1).digest()[:16]
            m3[81:97] = mic
            self.send_eapol(bytes(m3))
        else:  # M4 (Pairwise | MIC | Secure)
            if not self.kck:
                return
            full[81:97] = b"\x00" * 16
            calc = hmac.new(self.kck, bytes(full), hashlib.sha1).digest()[:16]
            if not hmac.compare_digest(calc, rx_mic):
                print("AP: M4 MIC MISMATCH!", flush=True)
                return
            self.tk_rk = aes128_expand(self.tk)
            self.gtk_rk = aes128_expand(self.gtk)
            self.handshake_done = True
            print("AP: M4 verified! WPA2-PSK AES-CCMP active (unencrypted data blocked).", flush=True)

    def handle_80211(self, ch: int, frame: bytes):
        if len(frame) < 24:
            return
        fc = struct.unpack("<H", frame[:2])[0]
        ftype, stype = fc & 0x000c, fc & 0x00f0

        if ftype == 0x0000:  # Management
            if stype == 0x0040 and ch == AP_CHANNEL:  # Probe Req
                hdr = struct.pack("<HH", 0x0050, 0) + STA_MAC + AP_BSSID + AP_BSSID + struct.pack("<H", self.next_sc())
                fixed = struct.pack("<QHH", 0, 100, 0x0411)
                ies = (
                    bytes([0, len(AP_SSID)]) + AP_SSID
                    + bytes([1, 4, 0x82, 0x84, 0x8b, 0x96])
                    + bytes([3, 1, AP_CHANNEL])
                    + RSN_IE
                )
                self.send_air(hdr + fixed + ies)
            elif stype == 0x00b0 and frame[4:10] == AP_BSSID:  # Auth Req
                hdr = struct.pack("<HH", 0x00b0, 0) + STA_MAC + AP_BSSID + AP_BSSID + struct.pack("<H", self.next_sc())
                self.send_air(hdr + struct.pack("<HHH", 0, 2, 0))
            elif stype == 0x0000 and frame[4:10] == AP_BSSID:  # Assoc Req
                hdr = struct.pack("<HH", 0x0010, 0) + STA_MAC + AP_BSSID + AP_BSSID + struct.pack("<H", self.next_sc())
                self.send_air(hdr + struct.pack("<HHH", 0x0411, 0, 0xC001))
                # Immediately kick off WPA2-PSK 4-Way Handshake M1!
                m1 = bytearray(99)
                m1[0:4] = struct.pack("!BBH", 2, 3, 95)
                m1[4] = 2
                m1[5:9] = struct.pack("!HH", 0x008A, 16)  # Ver2 | Pairwise | Ack
                m1[9:17] = struct.pack("!Q", 1)
                m1[17:49] = self.anonce
                self.send_eapol(bytes(m1))
            return

        if ftype == 0x0008 and (fc & 0x0100):  # Data ToDS
            if frame[4:10] != AP_BSSID:
                return
            if fc & 0x4000:  # Protected (AES-CCMP)
                if not self.handshake_done or not self.tk_rk:
                    return
                res = ccmp_decrypt(self.tk_rk, frame)
                if res is None:
                    print("AP: CCMP DECRYPT/MIC FAILED!", flush=True)
                    return
                _, plain, _ = res
                self.enc_rx_frames += 1
                if len(plain) >= 8 and plain[:6] == LLC_SNAP:
                    et = struct.unpack("!H", plain[6:8])[0]
                    self.handle_l2(et, plain[8:])
            else:
                if len(frame) < 32 or frame[24:30] != LLC_SNAP:
                    return
                et = struct.unpack("!H", frame[30:32])[0]
                if et == 0x888E:
                    self.handle_eapol(frame[32:])
                else:
                    # Strictly reject unencrypted non-EAPOL data!
                    self.unenc_rejected += 1

    def _recv_exact(self, n: int):
        buf = bytearray()
        while len(buf) < n and not self.stop_event.is_set():
            try:
                chunk = self.conn.recv(n - len(buf))
            except socket.timeout:
                continue
            except OSError:
                return None
            if not chunk:
                return None
            buf.extend(chunk)
        return bytes(buf) if len(buf) == n else None

    def serve(self):
        self.sock.settimeout(0.2)
        self.udp_rx = 0
        while not self.stop_event.is_set():
            try:
                self.conn, _ = self.sock.accept()
                break
            except socket.timeout:
                continue
            except OSError:
                return
        if not self.conn:
            return
        self.conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.conn.settimeout(0.2)
        while not self.stop_event.is_set():
            hdr = self._recv_exact(4)
            if not hdr:
                break
            plen = struct.unpack("!I", hdr)[0]
            if plen == 0 or plen > 4096:
                break
            pkt = self._recv_exact(plen)
            if not pkt:
                break
            self.udp_rx += 1
            if len(pkt) >= 16 + 24:
                et, ch = struct.unpack("!HH", pkt[12:16])
                if et == AIR_ETHERTYPE:
                    self.handle_80211(ch, pkt[16:])


def find_ovmf():
    env_code = os.environ.get("OVMF_CODE")
    env_vars = os.environ.get("OVMF_VARS")
    candidates = []
    if env_code and env_vars:
        candidates.append((pathlib.Path(env_code), pathlib.Path(env_vars)))
    candidates.extend([
        (pathlib.Path("/usr/share/OVMF/OVMF_CODE.fd"), pathlib.Path("/usr/share/OVMF/OVMF_VARS.fd")),
        (pathlib.Path("/usr/share/OVMF/OVMF_CODE_4M.fd"), pathlib.Path("/usr/share/OVMF/OVMF_VARS_4M.fd")),
        (pathlib.Path("/usr/share/edk2/ovmf/OVMF_CODE.fd"), pathlib.Path("/usr/share/edk2/ovmf/OVMF_VARS.fd")),
        (pathlib.Path("/usr/share/qemu/OVMF_CODE.fd"), pathlib.Path("/usr/share/qemu/OVMF_VARS.fd")),
    ])
    for code, vars_src in candidates:
        if code.is_file() and vars_src.is_file():
            return code, vars_src
    raise FileNotFoundError("OVMF firmware not found; set OVMF_CODE and OVMF_VARS")


def main():
    if len(sys.argv) != 3:
        raise SystemExit(f"usage: {sys.argv[0]} <wifi-wpa2-demo.efi> <sim80211.udrv>")

    efi_bin = pathlib.Path(sys.argv[1])
    udrv_bin = pathlib.Path(sys.argv[2])
    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found in PATH")
    ovmf_code, ovmf_vars_src = find_ovmf()

    payload = build_payload()
    expected_sha256 = hashlib.sha256(payload).hexdigest()

    ap_sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    ap_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ap_sock.bind(("127.0.0.1", 0))
    ap_sock.listen(1)
    ap_port = ap_sock.getsockname()[1]

    ap = VirtualWpa2Ap(ap_sock, payload)
    ap_thread = threading.Thread(target=ap.serve, daemon=True)
    ap_thread.start()

    try:
        with tempfile.TemporaryDirectory(prefix="udrv_wifi_") as tmp:
            tmp_dir = pathlib.Path(tmp)
            vars_fd = tmp_dir / "OVMF_VARS.fd"
            shutil.copyfile(ovmf_vars_src, vars_fd)
            vars_fd.chmod(0o644)

            esp_dir = tmp_dir / "esp"
            (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
            (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
            shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
            shutil.copyfile(udrv_bin, esp_dir / "EFI" / "UEFIDRV" / "SIM80211.UDRV")

            accel = os.environ.get("QEMU_ACCEL", "kvm" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "tcg")
            cmd = [
                qemu,
                "-machine", "q35",
                "-accel", accel,
                "-m", "512",
                "-smp", "1",
                "-nodefaults",
                "-no-reboot",
                "-display", "none",
                "-serial", "stdio",
                "-drive", f"if=pflash,format=raw,readonly=on,file={ovmf_code}",
                "-drive", f"if=pflash,format=raw,file={vars_fd}",
                "-drive", f"if=virtio,format=raw,readonly=on,file=fat:ro:{esp_dir}",
                "-netdev", f"socket,id=air,connect=127.0.0.1:{ap_port}",
                "-device", "e1000,netdev=air,mac=52:54:00:de:ad:02,romfile=",
            ]
            print("Launching QEMU Wi-Fi lab:", " ".join(cmd), flush=True)
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=90)
            output = proc.stdout + "\n" + proc.stderr
            print("=== QEMU SERIAL OUTPUT ===", flush=True)
            print(output, flush=True)
            print(
                f"AP STATS: handshake_done={ap.handshake_done} dns_queries={ap.dns_queries} "
                f"enc_rx={ap.enc_rx_frames} enc_tx={ap.enc_tx_frames} unenc_rejected={ap.unenc_rejected}",
                flush=True,
            )

            expected_dns = "dns_resolved host=payload.uefi.test ip=10.88.0.1"
            if expected_dns not in output:
                raise AssertionError(f"Missing DNS marker:\n  expected: {expected_dns}")
            expected_marker = (
                f"UDRV_WIFI_PASS ssid=UEFI-Drivers-Lab bssid=02:72:7a:00:00:01 "
                f"ip=10.88.0.15 icmp=3/3 tcp_bytes=32768 sha256={expected_sha256}"
            )
            if expected_marker not in output:
                raise AssertionError(f"Missing pass marker:\n  expected: {expected_marker}")
            assert ap.handshake_done, "WPA2 handshake did not complete on AP"
            assert ap.dns_queries >= 1, "Expected >= 1 encrypted DNS query on AP"
            assert ap.enc_rx_frames >= 20 and ap.enc_tx_frames >= 35, "Expected real encrypted traffic"
            assert ap.unenc_rejected == 0, f"Unexpected unencrypted frames: {ap.unenc_rejected}"
            print("PASS: Full 802.11i WPA2-PSK + AES-CCMP + DHCP/DNS/ICMP/TCP passed inside UEFI!", flush=True)
    finally:
        ap.stop_event.set()
        ap_sock.close()


if __name__ == "__main__":
    main()
