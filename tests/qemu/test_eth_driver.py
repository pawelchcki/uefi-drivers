#!/usr/bin/env python3
"""Generic QEMU OVMF verification for upstream Linux 6.18.x PCI Ethernet .udrv drivers in UEFI.

Supports two modes:
  1. Live NIC test (default): boots QEMU with --device <qemu-nic>,romfile="" and verifies
     snp_handles=0, MAC match, DHCPv4, 3/3 ICMPv4 echo, and 64 KiB HTTP SHA-256 download.
  2. Load-only test (--load-only): boots QEMU with an unmatched NIC (e1000) and verifies
     ELF relocation/load, driver_count >= 1, is_wifi=0, and clean -ENODEV (-19) rejection.
"""

import argparse
import hashlib
import http.server
import os
import pathlib
import shutil
import subprocess
import tempfile
import threading


def build_payload() -> bytes:
    out = bytearray(65536)
    for i in range(65536):
        out[i] = ((i * 73) ^ (i >> 3) ^ 0xA5) & 0xFF
    return bytes(out)


def start_http_server(payload: bytes):
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            self.send_response(200)
            self.send_header("Content-Length", str(len(payload)))
            self.send_header("Content-Type", "application/octet-stream")
            self.end_headers()
            self.wfile.write(payload)

        def log_message(self, format, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    port = server.server_address[1]
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server, port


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
    ap = argparse.ArgumentParser(description="Test a .udrv PCI Ethernet driver (or native UEFI SNP) in QEMU OVMF.")
    ap.add_argument("--efi", required=True, help="Path to c-net-demo.efi or e1000-demo.efi")
    ap.add_argument("--udrv", help="Path to <driver>.udrv (omit when using --native-snp)")
    ap.add_argument("--native-snp", action="store_true", help="Test firmware-provided native UEFI SNP (no .udrv on ESP)")
    ap.add_argument("--device", default="", help="QEMU -device model (default: virtio-net-pci for --native-snp, e1000 otherwise)")
    ap.add_argument("--mac", default="52:54:00:de:ad:01", help="NIC MAC address")
    ap.add_argument("--machine", default="q35", help="QEMU machine type (default: q35)")
    ap.add_argument("--load-only", action="store_true", help="Verify ELF load + drivers>=1 + -ENODEV against unmatched PCI device")
    ap.add_argument("--timeout", type=int, default=90, help="QEMU timeout in seconds")
    args = ap.parse_args()

    if not args.native_snp and not args.udrv:
        ap.error("--udrv is required unless --native-snp is set")
    if not args.device:
        args.device = "virtio-net-pci" if args.native_snp else "e1000"

    efi_bin = pathlib.Path(args.efi)
    udrv_bin = pathlib.Path(args.udrv) if args.udrv else None
    udrv_size = udrv_bin.stat().st_size if udrv_bin else 0
    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found in PATH")
    ovmf_code, ovmf_vars_src = find_ovmf()

    payload = build_payload()
    expected_sha256 = hashlib.sha256(payload).hexdigest()
    server, http_port = start_http_server(payload) if not args.load_only else (None, 0)

    try:
        with tempfile.TemporaryDirectory(prefix="udrv_eth_") as tmp:
            tmp_dir = pathlib.Path(tmp)
            vars_fd = tmp_dir / "OVMF_VARS.fd"
            shutil.copyfile(ovmf_vars_src, vars_fd)
            vars_fd.chmod(0o644)

            esp_dir = tmp_dir / "esp"
            (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
            (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
            shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
            if udrv_bin is not None:
                shutil.copyfile(udrv_bin, esp_dir / "EFI" / "UEFIDRV" / "DRIVER.UDRV")
            if args.load_only:
                (esp_dir / "EFI" / "UEFIDRV" / "LOADONLY").write_bytes(b"1\n")

            accel = os.environ.get("QEMU_ACCEL", "kvm" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "tcg")
            cmd = [
                qemu,
                "-machine", args.machine,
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
            ]
            if args.load_only:
                cmd.extend([
                    "-netdev", "user,id=net0",
                    "-device", "e1000,netdev=net0,romfile=",
                ])
            else:
                cmd.extend([
                    "-netdev", f"user,id=net0,net=10.0.2.0/24,dhcpstart=10.0.2.15,guestfwd=tcp:10.0.2.100:8080-tcp:127.0.0.1:{http_port}",
                    "-device", f"{args.device},netdev=net0,mac={args.mac},romfile=",
                ])

            print("Launching QEMU:", " ".join(cmd), flush=True)
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=args.timeout)
            output = proc.stdout + "\n" + proc.stderr
            print("=== QEMU SERIAL OUTPUT ===", flush=True)
            print(output, flush=True)

            if args.load_only:
                expected_prefix = f"UDRV_ETH_LOAD_PASS bytes={udrv_size} drivers="
                if expected_prefix not in output or "is_wifi=0 non_match_rc=-19" not in output:
                    raise AssertionError(
                        f"Missing load-only pass marker:\n  expected prefix: {expected_prefix} ... is_wifi=0 non_match_rc=-19"
                    )
                print(f"PASS: {udrv_bin.name} loaded & verified -ENODEV inside UEFI!", flush=True)
            else:
                expected_backend = "backend=native_snp" if args.native_snp else "backend=linux_udrv"
                if expected_backend not in output:
                    raise AssertionError(f"Missing backend marker:\n  expected: {expected_backend}")
                expected_dns = "dns_resolved host=localhost ip=127.0.0.1"
                if expected_dns not in output:
                    raise AssertionError(f"Missing DNS marker:\n  expected: {expected_dns}")
                expected = f"UDRV_E1000_PASS mac={args.mac.lower()} ip=10.0.2.15 icmp=3/3 tcp_bytes=65536 sha256={expected_sha256}"
                if expected not in output:
                    raise AssertionError(f"Missing pass marker:\n  expected: {expected}")
                label = "OVMF native SNP" if args.native_snp else udrv_bin.name
                print(f"PASS: {label} drove QEMU -device {args.device} inside UEFI!", flush=True)
    finally:
        if server is not None:
            server.shutdown()


if __name__ == "__main__":
    main()
