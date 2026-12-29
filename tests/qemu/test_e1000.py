#!/usr/bin/env python3
"""Standalone QEMU OVMF verification for upstream Linux 6.18.x e1000 running inside UEFI."""

import hashlib
import http.server
import os
import pathlib
import shutil
import subprocess
import sys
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
    if len(sys.argv) != 3:
        raise SystemExit(f"usage: {sys.argv[0]} <e1000-demo.efi> <e1000.udrv>")

    efi_bin = pathlib.Path(sys.argv[1])
    udrv_bin = pathlib.Path(sys.argv[2])
    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found in PATH")
    ovmf_code, ovmf_vars_src = find_ovmf()

    payload = build_payload()
    expected_sha256 = hashlib.sha256(payload).hexdigest()
    server, http_port = start_http_server(payload)

    try:
        with tempfile.TemporaryDirectory(prefix="udrv_e1000_") as tmp:
            tmp_dir = pathlib.Path(tmp)
            vars_fd = tmp_dir / "OVMF_VARS.fd"
            shutil.copyfile(ovmf_vars_src, vars_fd)
            vars_fd.chmod(0o644)

            esp_dir = tmp_dir / "esp"
            (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
            (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
            shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
            shutil.copyfile(udrv_bin, esp_dir / "EFI" / "UEFIDRV" / "E1000.UDRV")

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
                "-netdev", f"user,id=net0,net=10.0.2.0/24,dhcpstart=10.0.2.15,guestfwd=tcp:10.0.2.100:8080-tcp:127.0.0.1:{http_port}",
                "-device", "e1000,netdev=net0,mac=52:54:00:de:ad:01,romfile=",
            ]
            print("Launching QEMU:", " ".join(cmd), flush=True)
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=90)
            output = proc.stdout + "\n" + proc.stderr
            print("=== QEMU SERIAL OUTPUT ===", flush=True)
            print(output, flush=True)

            expected = f"UDRV_E1000_PASS mac=52:54:00:de:ad:01 ip=10.0.2.15 icmp=3/3 tcp_bytes=65536 sha256={expected_sha256}"
            if expected not in output:
                raise AssertionError(f"Missing pass marker:\n  expected: {expected}")
            print("PASS: Unmodified upstream Linux e1000 drove QEMU PCI NIC inside UEFI!", flush=True)
    finally:
        server.shutdown()


if __name__ == "__main__":
    main()
