#!/usr/bin/env python3
"""QEMU OVMF adversarial Ethernet bidirectional RW + hostile L2/L3 storm stress test.

Exercises 2 MiB RX + 2 MiB TX + 512 KiB full-duplex echo over real PCI NIC DMA
(virtio-net-pci or e1000) while concurrently injecting runt frames, oversized
frames, corrupt IPv4/TCP packets, spoofed RSTs, and 200-frame broadcast storms.
"""

import argparse
import hashlib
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


SERVER_MAC = bytes([0x02, 0xAA, 0xBB, 0x00, 0x00, 0x01])
CLIENT_MAC = bytes([0x52, 0x54, 0x00, 0xDE, 0xAD, 0x77])
SERVER_IP = bytes([10, 77, 0, 1])
CLIENT_IP = bytes([10, 77, 0, 22])

RX_LEN = 2 * 1024 * 1024
TX_LEN = 2 * 1024 * 1024
ECHO_LEN = 512 * 1024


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


class HostileEthServer:
    def __init__(self, listen_sock: socket.socket, download_bytes: bytes):
        self.sock = listen_sock
        self.conn = None
        self.stop_event = threading.Event()
        self.hostile_injected = 0
        self.storm_done = False
        self.peer = StressNetPeer(
            SERVER_MAC, CLIENT_MAC, SERVER_IP, CLIENT_IP,
            download_bytes, TX_LEN, ECHO_LEN,
            self.send_raw_eth, hostile_hook=self.inject_hostile,
        )

    def send_raw_eth(self, frame: bytes):
        if not self.conn:
            return
        try:
            self.conn.sendall(struct.pack("!I", len(frame)) + frame)
        except OSError:
            pass

    def inject_hostile(self, pkt_idx: int):
        """Inject nasty malformed L2/L3/L4 frames right in the middle of TCP bursts."""
        # 1. Runt frames (1B, 13B, 59B)
        self.send_raw_eth(b"\xff")
        self.send_raw_eth(CLIENT_MAC + SERVER_MAC + b"\x08")
        self.send_raw_eth(CLIENT_MAC + SERVER_MAC + b"\x08\x00" + b"\x45" * 20)
        # 2. Oversized frames (1600B, 2048B, 3000B)
        self.send_raw_eth(CLIENT_MAC + SERVER_MAC + b"\x08\x00" + b"\x00" * 1600)
        self.send_raw_eth(CLIENT_MAC + SERVER_MAC + b"\x08\x00" + b"\xAA" * 2048)
        self.send_raw_eth(CLIENT_MAC + SERVER_MAC + b"\x88\xB5" + b"\x55" * 3000)
        # 3. Malformed IPv4 (ihl=2, tot_len=5, bogus protocol/checksum)
        bad_ip = CLIENT_MAC + SERVER_MAC + struct.pack("!H", 0x0800) + bytes([0x42, 0, 0, 5]) + b"\xde\xad" * 20
        self.send_raw_eth(bad_ip)
        # 4. Spoofed TCP RST from bogus port/IP
        bogus_tcp = struct.pack("!HHIIBBHHH", 12345, 54321, 0x1111, 0x2222, 0x50, 0x04, 0, 0, 0)
        bogus_ip = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 40, 0, 0, 64, 6, 0, bytes([10, 77, 0, 99]), CLIENT_IP)
        self.send_raw_eth(CLIENT_MAC + SERVER_MAC + struct.pack("!H", 0x0800) + bogus_ip + bogus_tcp)
        self.hostile_injected += 8

        # 5. Once during Phase 1: blast a 200-frame broadcast garbage storm!
        if not self.storm_done and pkt_idx >= 90:
            self.storm_done = True
            junk = b"\xff\xff\xff\xff\xff\xff" + SERVER_MAC + struct.pack("!H", 0x88B5) + bytes(64)
            for _ in range(200):
                self.send_raw_eth(junk)
            self.hostile_injected += 200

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
                frame = self._recv_exact(flen)
                if not frame:
                    break
                self.peer.handle_eth_frame(frame)
                self.peer.tick()
        finally:
            try:
                self.conn.close()
            except OSError:
                pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--efi", required=True)
    ap.add_argument("--udrv", required=True)
    ap.add_argument("--device", default="virtio-net-pci")
    ap.add_argument("--timeout", type=int, default=120)
    args = ap.parse_args()

    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found")
    ovmf_code, ovmf_vars_src = find_ovmf()

    dl_bytes = gen_pattern(RX_LEN, 73, 5, 0xA5)
    dl_sha = hashlib.sha256(dl_bytes).hexdigest()
    ul_expected_sha = hashlib.sha256(gen_pattern(TX_LEN, 131, 7, 0x3C)).hexdigest()
    echo_expected_sha = hashlib.sha256(gen_pattern(ECHO_LEN, 131, 7, 0xA7)).hexdigest()

    srv_sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv_sock.bind(("127.0.0.1", 0))
    srv_sock.listen(1)
    srv_port = srv_sock.getsockname()[1]

    srv = HostileEthServer(srv_sock, dl_bytes)
    t = threading.Thread(target=srv.serve, daemon=True)
    t.start()

    try:
        with tempfile.TemporaryDirectory(prefix="udrv_eth_stress_") as tmp:
            tmp_dir = pathlib.Path(tmp)
            vars_fd = tmp_dir / "OVMF_VARS.fd"
            shutil.copyfile(ovmf_vars_src, vars_fd)
            vars_fd.chmod(0o644)

            esp_dir = tmp_dir / "esp"
            (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
            (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
            shutil.copyfile(args.efi, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
            shutil.copyfile(args.udrv, esp_dir / "EFI" / "UEFIDRV" / "DRIVER.UDRV")

            accel = os.environ.get("QEMU_ACCEL", "kvm" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "tcg")
            cmd = [
                qemu, "-machine", "q35", "-accel", accel, "-m", "512", "-smp", "1",
                "-nodefaults", "-no-reboot", "-display", "none", "-serial", "stdio",
                "-drive", f"if=pflash,format=raw,readonly=on,file={ovmf_code}",
                "-drive", f"if=pflash,format=raw,file={vars_fd}",
                "-drive", f"if=virtio,format=raw,readonly=on,file=fat:ro:{esp_dir}",
                "-netdev", f"socket,id=net0,connect=127.0.0.1:{srv_port}",
                "-device", f"{args.device},netdev=net0,mac=52:54:00:de:ad:77,romfile=",
            ]
            print("Launching QEMU Ethernet RW stress test:", " ".join(cmd), flush=True)
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=args.timeout)
            output = proc.stdout + "\n" + proc.stderr
            print("=== QEMU SERIAL OUTPUT ===", flush=True)
            print(output, flush=True)
            print(
                f"HOSTILE PEER STATS: hostile_injected={srv.hostile_injected} "
                f"upload_len={srv.peer.upload_len} upload_sha={srv.peer.upload_sha256} "
                f"echo_len={srv.peer.echo_len} echo_sha={srv.peer.echo_sha256}",
                flush=True,
            )

            expected = (
                f"UDRV_NET_STRESS_PASS rx_bytes={RX_LEN} tx_bytes={TX_LEN} echo_bytes={ECHO_LEN} "
                f"rx_sha256={dl_sha} echo_sha256={echo_expected_sha}"
            )
            if expected not in output:
                raise AssertionError(f"Missing pass marker:\n  expected: {expected}")
            assert srv.peer.upload_len == TX_LEN, f"upload len mismatch: {srv.peer.upload_len}"
            assert srv.peer.upload_sha256 == ul_expected_sha, "upload SHA-256 mismatch!"
            assert srv.peer.echo_len == ECHO_LEN, f"echo len mismatch: {srv.peer.echo_len}"
            assert srv.peer.echo_sha256 == echo_expected_sha, "peer echo SHA-256 mismatch!"
            assert srv.hostile_injected >= 240, f"Expected >=240 hostile frames, got {srv.hostile_injected}"
            print(f"PASS: Ethernet ({args.device}) 2MiB RX + 2MiB TX + 512KiB full-duplex echo survived {srv.hostile_injected} hostile frames!", flush=True)
    finally:
        srv.stop_event.set()
        srv_sock.close()


if __name__ == "__main__":
    main()
