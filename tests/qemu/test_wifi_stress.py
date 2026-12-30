#!/usr/bin/env python3
"""QEMU OVMF adversarial WPA2-PSK Wi-Fi bidirectional RW & >4,096-frame burst stress test.

Adversarial AP behavior:
  1. Dual-band + Evil Twin: beacons rogue OPEN AP (ch=1, same SSID) + 2.4 GHz WPA2 (ch=6)
     + 5 GHz WPA2 (ch=36). Driver MUST reject open evil twin and pick ch=36!
  2. Handshake Chaos: sends early M1, duplicate M1, forged-MIC M3, and truncated-body_len M3
     before sending valid M3.
  3. Active Data Injection: during 2 MiB RX + 512 KiB TX + 256 KiB full-duplex echo (>4,200
     802.11 frames!), injects unencrypted data frames, CCMP bit-flipped MIC/ciphertext frames,
     replayed PN frames, and runt/oversized 802.11 frames.
  4. Disconnect + Reconnect: fresh ANonce + fresh PTK + 3/3 encrypted ICMP pings.
"""

import ctypes
import ctypes.util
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

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from stress_net_peer import StressNetPeer, gen_pattern
from test_wifi_wpa2 import (
    AIR_ETHERTYPE,
    AP_IP,
    AP_PASS,
    AP_SSID,
    LLC_SNAP,
    RSN_IE,
    STA_IP,
    STA_MAC,
    aes128_enc_rk,
    aes128_expand,
    aes_key_wrap,
    ccmp_nonce_aad,
    prf384,
)

BSSID_EVIL_OPEN = bytes([0x02, 0xEE, 0xEE, 0x00, 0x00, 0x01])
BSSID_2G_WPA2 = bytes([0x02, 0x72, 0x7A, 0x00, 0x00, 0x02])
BSSID_5G_WPA2 = bytes([0x02, 0x72, 0x7A, 0x00, 0x00, 0x36])

RX_LEN = 2 * 1024 * 1024
TX_LEN = 512 * 1024
ECHO_LEN = 256 * 1024


# Fast AES-128-ECB via OpenSSL libcrypto (1000x faster for 2+ MiB CCMP), with pure-Python fallback
class FastAes128:
    _lib = None
    _evp_aes_128_ecb = None

    @classmethod
    def _init_openssl(cls):
        if cls._lib is not None:
            return cls._lib is not False
        name = ctypes.util.find_library("crypto")
        if not name:
            cls._lib = False
            return False
        try:
            lib = ctypes.CDLL(name)
            lib.EVP_CIPHER_CTX_new.restype = ctypes.c_void_p
            lib.EVP_CIPHER_CTX_free.argtypes = [ctypes.c_void_p]
            lib.EVP_aes_128_ecb.restype = ctypes.c_void_p
            lib.EVP_EncryptInit_ex.argtypes = [
                ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_char_p, ctypes.c_void_p
            ]
            lib.EVP_CIPHER_CTX_set_padding.argtypes = [ctypes.c_void_p, ctypes.c_int]
            lib.EVP_EncryptUpdate.argtypes = [
                ctypes.c_void_p, ctypes.c_char_p, ctypes.POINTER(ctypes.c_int),
                ctypes.c_char_p, ctypes.c_int,
            ]
            cls._lib = lib
            cls._evp_aes_128_ecb = lib.EVP_aes_128_ecb()
            return True
        except Exception:
            cls._lib = False
            return False

    def __init__(self, key: bytes):
        self.key = key
        self.ctx = None
        self.rk = None
        if self._init_openssl():
            self.ctx = self._lib.EVP_CIPHER_CTX_new()
            self._lib.EVP_EncryptInit_ex(self.ctx, self._evp_aes_128_ecb, None, key, None)
            self._lib.EVP_CIPHER_CTX_set_padding(self.ctx, 0)
        else:
            self.rk = aes128_expand(key)

    def enc_block(self, blk16: bytes) -> bytes:
        if self.ctx:
            out = ctypes.create_string_buffer(16)
            outl = ctypes.c_int(0)
            self._lib.EVP_EncryptUpdate(self.ctx, out, ctypes.byref(outl), blk16, 16)
            return out.raw
        return aes128_enc_rk(self.rk, blk16)

    def __del__(self):
        if self.ctx and self._lib:
            self._lib.EVP_CIPHER_CTX_free(self.ctx)
            self.ctx = None


def fast_ccmp_cbc_mac(aes: FastAes128, nonce: bytes, aad: bytes, plain: bytes) -> bytes:
    b0 = bytes([0x59]) + nonce + struct.pack("!H", len(plain))
    x = aes.enc_block(b0)
    aad_p = struct.pack("!H", len(aad)) + aad
    aad_p += b"\x00" * ((16 - len(aad_p) % 16) % 16)
    for off in range(0, len(aad_p), 16):
        blk = bytes(x[i] ^ aad_p[off + i] for i in range(16))
        x = aes.enc_block(blk)
    for off in range(0, len(plain), 16):
        chunk = plain[off : off + 16].ljust(16, b"\x00")
        blk = bytes(x[i] ^ chunk[i] for i in range(16))
        x = aes.enc_block(blk)
    return x[:8]


def fast_ccmp_ctr(aes: FastAes128, nonce: bytes, data: bytes, mic: bytes):
    s0 = aes.enc_block(bytes([1]) + nonce + b"\x00\x00")
    out_mic = bytes(mic[i] ^ s0[i] for i in range(8))
    out = bytearray(len(data))
    blk_idx = 1
    for off in range(0, len(data), 16):
        s = aes.enc_block(bytes([1]) + nonce + struct.pack("!H", blk_idx))
        chunk = data[off : off + 16]
        for i, v in enumerate(chunk):
            out[off + i] = v ^ s[i]
        blk_idx += 1
    return bytes(out), out_mic


def fast_ccmp_encrypt(aes: FastAes128, key_id: int, pn: int, hdr: bytes, plain: bytes) -> bytes:
    hdr_p = bytes([hdr[0], hdr[1] | 0x40]) + hdr[2:24]
    ccmp_hdr = bytes([
        pn & 0xFF, (pn >> 8) & 0xFF, 0, 0x20 | ((key_id & 3) << 6),
        (pn >> 16) & 0xFF, (pn >> 24) & 0xFF, (pn >> 32) & 0xFF, (pn >> 40) & 0xFF,
    ])
    nonce, aad = ccmp_nonce_aad(hdr_p, pn)
    raw_mic = fast_ccmp_cbc_mac(aes, nonce, aad, plain)
    ct, enc_mic = fast_ccmp_ctr(aes, nonce, plain, raw_mic)
    return hdr_p + ccmp_hdr + ct + enc_mic


def fast_ccmp_decrypt(aes: FastAes128, frame: bytes):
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
    plain, dec_mic = fast_ccmp_ctr(aes, nonce, ct, enc_mic)
    calc_mic = fast_ccmp_cbc_mac(aes, nonce, aad, plain)
    if not hmac.compare_digest(dec_mic, calc_mic):
        return None
    return bytes([frame[0], frame[1] & ~0x40]) + frame[2:24], plain, pn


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
    raise FileNotFoundError("OVMF firmware not found")


class AdversarialWpa2Ap:
    def __init__(self, listen_sock: socket.socket, download_bytes: bytes):
        self.sock = listen_sock
        self.conn = None
        self.stop_event = threading.Event()
        self.pmk = hashlib.pbkdf2_hmac("sha1", AP_PASS, AP_SSID, 4096, 32)
        self.gtk = bytes((0x30 + i) & 0xFF for i in range(16))
        self.session_num = 0
        self.anonce = bytes((0xA0 + i) & 0xFF for i in range(32))
        self.kck = self.kek = self.tk = None
        self.tk_aes = None
        self.handshake_count = 0
        self.seq = 0
        self.tx_pn = 1
        self.last_rx_pn = 0
        self.enc_rx = 0
        self.enc_tx = 0
        self.attacks_injected = 0
        self.evil_twin_hits = 0
        self.unenc_rejected = 0
        self.replay_sample = None

        self.peer = StressNetPeer(
            BSSID_5G_WPA2, STA_MAC, AP_IP, STA_IP,
            download_bytes, TX_LEN, ECHO_LEN,
            self.send_eth_over_wifi, hostile_hook=self.inject_wifi_attacks,
        )

    def next_sc(self) -> int:
        s = self.seq
        self.seq = (self.seq + 1) & 0xFFF
        return s << 4

    def send_air(self, channel: int, frame_80211: bytes, src_bssid: bytes = BSSID_5G_WPA2):
        if not self.conn:
            return
        air = STA_MAC + src_bssid + struct.pack("!HH", AIR_ETHERTYPE, channel) + frame_80211
        try:
            self.conn.sendall(struct.pack("!I", len(air)) + air)
        except OSError:
            pass

    def _build_probe_resp(self, bssid: bytes, ch: int, wpa2: bool) -> bytes:
        hdr = struct.pack("<HH6s6s6sH", 0x0050, 0, STA_MAC, bssid, bssid, self.next_sc())
        cap = 0x0411 if wpa2 else 0x0401
        fixed = struct.pack("<QHH", 0, 100, cap)
        ies = bytes([0, len(AP_SSID)]) + AP_SSID + bytes([3, 1, ch])
        if wpa2:
            ies += RSN_IE
        return hdr + fixed + ies

    def _build_eapol(self, key_info: int, key_len: int, replay: bytes,
                     nonce: bytes, kd: bytes, mic_kck=None,
                     corrupt_mic: bool = False, bad_body_len=None) -> bytes:
        eapol_len = 99 + len(kd)
        e = bytearray(eapol_len)
        e[0] = 2
        e[1] = 3
        blen = (eapol_len - 4) if bad_body_len is None else bad_body_len
        struct.pack_into("!H", e, 2, blen)
        e[4] = 2
        struct.pack_into("!HH", e, 5, key_info, key_len)
        e[9:17] = replay
        if nonce:
            e[17:49] = nonce
        if kd:
            struct.pack_into("!H", e, 97, len(kd))
            e[99:] = kd
        if mic_kck:
            mic = hmac.new(mic_kck, bytes(e), hashlib.sha1).digest()[:16]
            if corrupt_mic:
                mic = bytes([mic[0] ^ 0xFF]) + mic[1:]
            e[81:97] = mic
        hdr = struct.pack("<HH6s6s6sH", 0x0208, 0, STA_MAC, BSSID_5G_WPA2, BSSID_5G_WPA2, self.next_sc())
        return hdr + LLC_SNAP + struct.pack("!H", 0x888E) + bytes(e)

    def send_eth_over_wifi(self, eth_frame: bytes):
        if not self.tk_aes or len(eth_frame) < 14:
            return
        dst, src, etype = eth_frame[:6], eth_frame[6:12], eth_frame[12:14]
        plain = LLC_SNAP + etype + eth_frame[14:]
        hdr = struct.pack("<HH6s6s6sH", 0x0208, 0, dst, BSSID_5G_WPA2, src, self.next_sc())
        enc = fast_ccmp_encrypt(self.tk_aes, 0, self.tx_pn, hdr, plain)
        self.tx_pn += 1
        self.enc_tx += 1
        if self.replay_sample is None and len(plain) > 64:
            self.replay_sample = enc
        self.send_air(36, enc)

    def inject_wifi_attacks(self, pkt_idx: int):
        """Inject active 802.11i attacks right into the encrypted stream!"""
        if not self.tk_aes:
            return
        # 1. Unencrypted spoofed data frame (downgrade/injection attack -> MUST drop!)
        spoof_hdr = struct.pack("<HH6s6s6sH", 0x0208, 0, STA_MAC, BSSID_5G_WPA2, BSSID_5G_WPA2, self.next_sc())
        self.send_air(36, spoof_hdr + LLC_SNAP + struct.pack("!H", 0x0800) + b"\x45" + b"\x00" * 60)

        # 2. CCMP bit-flipped ciphertext/MIC frame (MUST fail MIC and drop!)
        plain = LLC_SNAP + struct.pack("!H", 0x0800) + b"\x45" + b"\xCC" * 60
        enc_bad = bytearray(fast_ccmp_encrypt(self.tk_aes, 0, self.tx_pn, spoof_hdr, plain))
        self.tx_pn += 1
        enc_bad[-3] ^= 0x80
        self.send_air(36, bytes(enc_bad))

        # 3. Replayed PN frame (re-send an older encrypted frame -> MUST drop on PN <= last_pn!)
        if self.replay_sample:
            self.send_air(36, self.replay_sample)

        # 4. Runt and oversized 802.11 frames (0B, 10B, 23B, 2400B -> MUST not crash!)
        self.send_air(36, b"")
        self.send_air(36, b"\x08\x02" + b"\x00" * 8)
        self.send_air(36, b"\x08\x02" + b"\x00" * 21)
        self.send_air(36, spoof_hdr + b"\xAA" * 2380)
        self.attacks_injected += 7

    def _handle_80211(self, ch: int, f: bytes):
        if len(f) < 24:
            return
        fc = struct.unpack("<H", f[:2])[0]
        ftype = fc & 0x000C
        stype = fc & 0x00F0
        a1 = f[4:10]

        if ftype == 0x0000:  # MGMT
            if stype == 0x0040:  # Probe Req
                if ch == 1:
                    # Beacon-flood DoS: spam 20 rogue APs (> old MAX_SCAN_BSS=16!) + rogue OPEN evil twin!
                    for idx in range(20):
                        spam_bssid = bytes([0x02, 0xBA, 0xAD, 0x00, 0x00, idx + 1])
                        spam_ssid = f"SpamNet-{idx:02d}".encode()
                        hdr = struct.pack("<HH6s6s6sH", 0x0050, 0, STA_MAC, spam_bssid, spam_bssid, self.next_sc())
                        fixed = struct.pack("<QHH", 0, 100, 0x0401)
                        ies = bytes([0, len(spam_ssid)]) + spam_ssid + bytes([3, 1, 1])
                        self.send_air(1, hdr + fixed + ies, spam_bssid)
                    self.send_air(1, self._build_probe_resp(BSSID_EVIL_OPEN, 1, wpa2=False), BSSID_EVIL_OPEN)
                elif ch == 6:
                    self.send_air(6, self._build_probe_resp(BSSID_2G_WPA2, 6, wpa2=True), BSSID_2G_WPA2)
                elif ch == 36:
                    self.send_air(36, self._build_probe_resp(BSSID_5G_WPA2, 36, wpa2=True), BSSID_5G_WPA2)
                return

            if a1 == BSSID_EVIL_OPEN:
                self.evil_twin_hits += 1
                return
            if a1 != BSSID_5G_WPA2:
                return

            if stype == 0x00B0:  # Auth Req
                resp = struct.pack("<HH6s6s6sHHHH", 0x00B0, 0, STA_MAC, BSSID_5G_WPA2, BSSID_5G_WPA2,
                                   self.next_sc(), 0, 2, 0)
                self.send_air(36, resp)
            elif stype == 0x0000:  # Assoc Req
                self.session_num += 1
                self.anonce = bytes(((0xA0 + self.session_num * 17 + i) & 0xFF) for i in range(32))
                self.tx_pn = 1
                self.last_rx_pn = 0
                self.replay_sample = None
                resp = struct.pack("<HH6s6s6sHHHH", 0x0010, 0, STA_MAC, BSSID_5G_WPA2, BSSID_5G_WPA2,
                                   self.next_sc(), 0x0411, 0, 0xC001)
                self.send_air(36, resp)
                # Chaos: send early M1 immediately after Assoc Resp AND a duplicate M1!
                m1 = self._build_eapol(0x008A, 16, struct.pack("!Q", 1), self.anonce, b"")
                self.send_air(36, m1)
                self.send_air(36, m1)
            return

        if ftype == 0x0008 and (fc & 0x0100):  # Data ToDS
            if a1 != BSSID_5G_WPA2:
                return
            protected = bool(fc & 0x4000)
            if not protected:
                if len(f) < 32 or f[24:30] != LLC_SNAP:
                    return
                etype = struct.unpack("!H", f[30:32])[0]
                if etype == 0x888E:
                    self._handle_eapol(f[32:])
                else:
                    self.unenc_rejected += 1
                return

            if not self.tk_aes:
                return
            dec = fast_ccmp_decrypt(self.tk_aes, f)
            if not dec:
                return
            hdr_clear, plain, pn = dec
            if pn <= self.last_rx_pn:
                return
            self.last_rx_pn = pn
            self.enc_rx += 1
            if len(plain) < 8 or plain[:6] != LLC_SNAP:
                return
            eth = hdr_clear[16:22] + hdr_clear[10:16] + plain[6:8] + plain[8:]
            self.peer.handle_eth_frame(eth)

    def _handle_eapol(self, eapol: bytes):
        if len(eapol) < 99 or eapol[1] != 3 or eapol[4] != 2:
            return
        key_info = struct.unpack("!H", eapol[5:7])[0]
        replay = eapol[9:17]
        snonce = eapol[17:49]

        if (key_info & 0x010A) == 0x010A and not (key_info & 0x0200):  # M2
            ptk = prf384(self.pmk, BSSID_5G_WPA2, STA_MAC, self.anonce, snonce)
            self.kck, self.kek, self.tk = ptk[:16], ptk[16:32], ptk[32:48]
            self.tk_aes = FastAes128(self.tk)
            gtk_kde = bytes([0xDD, 22, 0x00, 0x0F, 0xAC, 0x01, 0x01, 0x00]) + self.gtk
            kd_plain = RSN_IE + gtk_kde
            kd_plain += b"\xDD" + b"\x00" * ((8 - (len(kd_plain) + 1) % 8) % 8)
            wrapped = aes_key_wrap(self.kek, kd_plain)
            r2 = struct.pack("!Q", 2)

            # Chaos 1: forged-MIC M3 (MUST be rejected!)
            self.send_air(36, self._build_eapol(0x13CA, 16, r2, self.anonce, wrapped, self.kck, corrupt_mic=True))
            # Chaos 2: truncated body_len M3 (regression test for handle_eapol_rx bounds check!)
            self.send_air(36, self._build_eapol(0x13CA, 16, r2, self.anonce, wrapped, self.kck, bad_body_len=40))
            # Chaos 3: wrong-ANonce M3 with valid MIC (IEEE 802.11i §12.7.6.4 regression!)
            wrong_anonce = bytes([self.anonce[0] ^ 0xFF]) + self.anonce[1:]
            self.send_air(36, self._build_eapol(0x13CA, 16, r2, wrong_anonce, wrapped, self.kck))
            # Chaos 4: multicast/broadcast EAPOL M3 (MUST be ignored!)
            mcast_m3 = bytearray(self._build_eapol(0x13CA, 16, r2, self.anonce, wrapped, self.kck))
            mcast_m3[4:10] = b"\xff\xff\xff\xff\xff\xff"
            self.send_air(36, bytes(mcast_m3))
            # Valid M3
            self.send_air(36, self._build_eapol(0x13CA, 16, r2, self.anonce, wrapped, self.kck))
        elif (key_info & 0x030A) == 0x030A:  # M4
            self.handshake_count += 1

    def _recv_exact(self, n: int):
        buf = bytearray()
        while len(buf) < n and not self.stop_event.is_set():
            try:
                chunk = self.conn.recv(n - len(buf))
            except socket.timeout:
                self.peer.tick()
                continue
            except OSError:
                return None
            if not chunk:
                return None
            buf.extend(chunk)
        return bytes(buf) if len(buf) == n else None

    def serve(self):
        self.sock.settimeout(30.0)
        try:
            self.conn, _ = self.sock.accept()
        except OSError:
            return
        self.conn.settimeout(0.05)
        try:
            while not self.stop_event.is_set():
                hdr = self._recv_exact(4)
                if not hdr:
                    break
                flen = struct.unpack("!I", hdr)[0]
                if flen == 0 or flen > 65536:
                    break
                air = self._recv_exact(flen)
                if not air:
                    break
                if len(air) >= 16:
                    etype, ch = struct.unpack("!HH", air[12:16])
                    if etype == AIR_ETHERTYPE:
                        self._handle_80211(ch, air[16:])
                self.peer.tick()
        finally:
            try:
                self.conn.close()
            except OSError:
                pass


def main():
    if len(sys.argv) != 3:
        raise SystemExit(f"usage: {sys.argv[0]} <c-wifi-stress-demo.efi> <sim80211.udrv>")

    efi_bin = pathlib.Path(sys.argv[1])
    udrv_bin = pathlib.Path(sys.argv[2])
    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found")
    ovmf_code, ovmf_vars_src = find_ovmf()

    dl_bytes = gen_pattern(RX_LEN, 59, 4, 0x5A)
    dl_sha = hashlib.sha256(dl_bytes).hexdigest()
    ul_expected_sha = hashlib.sha256(gen_pattern(TX_LEN, 97, 6, 0x4D)).hexdigest()
    echo_expected_sha = hashlib.sha256(gen_pattern(ECHO_LEN, 97, 6, 0xE3)).hexdigest()

    ap_sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    ap_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ap_sock.bind(("127.0.0.1", 0))
    ap_sock.listen(1)
    ap_port = ap_sock.getsockname()[1]

    ap = AdversarialWpa2Ap(ap_sock, dl_bytes)
    t = threading.Thread(target=ap.serve, daemon=True)
    t.start()

    try:
        with tempfile.TemporaryDirectory(prefix="udrv_wifi_stress_") as tmp:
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
                qemu, "-machine", "q35", "-accel", accel, "-m", "512", "-smp", "1",
                "-nodefaults", "-no-reboot", "-display", "none", "-serial", "stdio",
                "-drive", f"if=pflash,format=raw,readonly=on,file={ovmf_code}",
                "-drive", f"if=pflash,format=raw,file={vars_fd}",
                "-drive", f"if=virtio,format=raw,readonly=on,file=fat:ro:{esp_dir}",
                "-netdev", f"socket,id=air,connect=127.0.0.1:{ap_port}",
                "-device", "e1000,netdev=air,mac=52:54:00:de:ad:02,romfile=",
            ]
            print("Launching QEMU adversarial Wi-Fi RW stress test:", " ".join(cmd), flush=True)
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=150)
            output = proc.stdout + "\n" + proc.stderr
            print("=== QEMU SERIAL OUTPUT ===", flush=True)
            print(output, flush=True)
            print(
                f"ADVERSARIAL AP STATS: handshakes={ap.handshake_count} evil_twin_hits={ap.evil_twin_hits} "
                f"attacks_injected={ap.attacks_injected} enc_rx={ap.enc_rx} enc_tx={ap.enc_tx} "
                f"unenc_rejected={ap.unenc_rejected} icmp={ap.peer.icmp_replies} "
                f"upload_len={ap.peer.upload_len} echo_len={ap.peer.echo_len}",
                flush=True,
            )

            expected = (
                f"UDRV_WIFI_STRESS_PASS ch=36 rx_bytes={RX_LEN} tx_bytes={TX_LEN} echo_bytes={ECHO_LEN} "
                f"rx_sha256={dl_sha} echo_sha256={echo_expected_sha} reconnect_icmp=3/3"
            )
            if expected not in output:
                raise AssertionError(f"Missing pass marker:\n  expected: {expected}")
            assert ap.evil_twin_hits == 0, f"Driver touched rogue OPEN evil twin {ap.evil_twin_hits} times!"
            assert ap.handshake_count == 2, f"Expected 2 WPA2 handshakes (initial + reconnect), got {ap.handshake_count}"
            assert ap.unenc_rejected == 0, f"Driver sent {ap.unenc_rejected} unencrypted data frames!"
            assert ap.attacks_injected >= 200, f"Expected >=200 injected attacks, got {ap.attacks_injected}"
            assert ap.enc_rx + ap.enc_tx >= 4000, f"Expected >=4000 encrypted frames, got {ap.enc_rx + ap.enc_tx}"
            assert ap.peer.upload_len == TX_LEN and ap.peer.upload_sha256 == ul_expected_sha, "Wi-Fi upload SHA-256 mismatch!"
            assert ap.peer.echo_len == ECHO_LEN and ap.peer.echo_sha256 == echo_expected_sha, "Wi-Fi echo SHA-256 mismatch!"
            assert ap.peer.icmp_replies >= 3, f"Expected >=3 post-reconnect ICMP replies, got {ap.peer.icmp_replies}"
            print(
                f"PASS: Adversarial Wi-Fi stress survived {ap.attacks_injected} attacks, "
                f"{ap.enc_rx + ap.enc_tx} encrypted frames, evil twin, handshake chaos, and reconnect!",
                flush=True,
            )
    finally:
        ap.stop_event.set()
        ap_sock.close()


if __name__ == "__main__":
    main()
