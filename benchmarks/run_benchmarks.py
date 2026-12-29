#!/usr/bin/env python3
"""QEMU OVMF KVM Wire-Speed & Latency Benchmark Suite for uefi-drivers.

Measures and compares:
  1. Native Linux host-to-host socket ceiling (`udrv_bench_peer --self-test`)
  2. Native OVMF firmware `VirtioNetDxe` (`EFI_SIMPLE_NETWORK_PROTOCOL`)
  3. Unmodified Linux 6.18.x `.udrv` drivers inside UEFI (`virtio_net`,
     `vmxnet3`, `e1000e`, `e1000`, `igb`, `8139cp`, `pcnet32`, `ne2k_pci`)

Each run measures:
  - Cold driver load + probe + link-up time (ms)
  - 1,000x 64-byte L2 ping-pong RTT (min / p50 / p99 in microseconds)
  - 24.6 MB (16,384 x 1500B) bulk L2 TX & RX throughput (MB/s & Gbps)
"""

import argparse
from dataclasses import dataclass
import os
import pathlib
import re
import shutil
import subprocess
import tempfile
import time


DEFAULT_DRIVERS = [
    ("virtio_net", "virtio-net-pci"),
    ("vmxnet3", "vmxnet3"),
    ("e1000e", "e1000e"),
    ("e1000", "e1000"),
    ("igb", "igb"),
    ("8139cp", "rtl8139"),
    ("pcnet32", "pcnet"),
]

PASS_RE = re.compile(
    r"UDRV_BENCH_PASS mode=(\S+) init_ms=(\d+) "
    r"rtt_min_us=(\d+) rtt_p50_us=(\d+) rtt_p99_us=(\d+) "
    r"tx_frames=(\d+) tx_us=(\d+) tx_mbs=([\d.]+) "
    r"rx_frames=(\d+) rx_us=(\d+) rx_mbs=([\d.]+)"
)


@dataclass
class BenchRow:
    label: str
    mode: str
    init_ms: int
    rtt_min_us: int
    rtt_p50_us: int
    rtt_p99_us: int
    tx_frames: int
    tx_mbs: float
    rx_frames: int
    rx_mbs: float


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


def parse_row(label: str, output: str) -> BenchRow:
    m = PASS_RE.search(output)
    if not m:
        raise RuntimeError(f"Benchmark failed for {label}:\n{output[-1200:]}")
    return BenchRow(
        label=label,
        mode=m.group(1),
        init_ms=int(m.group(2)),
        rtt_min_us=int(m.group(3)),
        rtt_p50_us=int(m.group(4)),
        rtt_p99_us=int(m.group(5)),
        tx_frames=int(m.group(6)),
        tx_mbs=float(m.group(8)),
        rx_frames=int(m.group(9)),
        rx_mbs=float(m.group(11)),
    )


def run_host_ceiling(peer_bin: pathlib.Path) -> BenchRow:
    proc = subprocess.run([str(peer_bin), "--self-test"], capture_output=True, text=True, check=True)
    return parse_row("Host Linux loopback (QEMU wire ceiling)", proc.stdout)


def run_qemu_bench(
    label: str,
    peer_bin: pathlib.Path,
    efi_bin: pathlib.Path,
    qemu: str,
    ovmf_code: pathlib.Path,
    ovmf_vars_src: pathlib.Path,
    accel: str,
    device: str,
    udrv_path: pathlib.Path | None,
    snp_mode: bool = False,
) -> BenchRow:
    with tempfile.TemporaryDirectory(prefix="udrv_bench_") as tmp:
        tmp_dir = pathlib.Path(tmp)
        port_file = tmp_dir / "port"
        peer = subprocess.Popen([str(peer_bin), "--port-file", str(port_file)])
        try:
            port = None
            for _ in range(200):
                if port_file.is_file() and port_file.stat().st_size > 0:
                    port = int(port_file.read_text().strip())
                    break
                time.sleep(0.01)
            if port is None:
                raise RuntimeError("udrv_bench_peer failed to write port file")

            vars_fd = tmp_dir / "OVMF_VARS.fd"
            shutil.copyfile(ovmf_vars_src, vars_fd)
            vars_fd.chmod(0o644)

            esp_dir = tmp_dir / "esp"
            (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
            (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
            shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
            if snp_mode:
                (esp_dir / "EFI" / "UEFIDRV" / "MODE_SNP").write_bytes(b"1\n")
            else:
                assert udrv_path is not None
                shutil.copyfile(udrv_path, esp_dir / "EFI" / "UEFIDRV" / "DRIVER.UDRV")

            cmd = [
                qemu,
                "-machine", "q35",
                "-accel", accel,
                "-cpu", "host" if accel == "kvm" else "max",
                "-m", "512",
                "-smp", "1",
                "-nodefaults",
                "-no-reboot",
                "-display", "none",
                "-serial", "stdio",
                "-drive", f"if=pflash,format=raw,readonly=on,file={ovmf_code}",
                "-drive", f"if=pflash,format=raw,file={vars_fd}",
                "-drive", f"if=virtio,format=raw,readonly=on,file=fat:ro:{esp_dir}",
                "-netdev", f"socket,id=net0,connect=127.0.0.1:{port}",
                "-device", f"{device},netdev=net0,mac=52:54:00:be:4c:02,romfile=",
            ]
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
            output = proc.stdout + "\n" + proc.stderr
            return parse_row(label, output)
        finally:
            peer.terminate()
            try:
                peer.wait(timeout=3)
            except subprocess.TimeoutExpired:
                peer.kill()


def format_table(rows: list[BenchRow], accel: str) -> str:
    snp = next((r for r in rows if r.mode == "ovmf_native_snp"), None)
    lines = [
        f"### QEMU OVMF (`{accel}`) L2 Wire-Speed & Latency Benchmark (16,384 × 1500B = 24.6 MB, 1,000× RTT)",
        "",
        "| Target | Init | RTT p50 | RTT p99 | TX (MB/s) | RX (MB/s) | RX Gbps | vs OVMF SNP (TX / RX) |",
        "|---|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for r in rows:
        rx_gbps = (r.rx_mbs * 8.0) / 1000.0
        if r.mode == "host_socket_ceiling":
            vs = "host reference"
        elif r.mode == "ovmf_native_snp":
            vs = "1.00× / 1.00×"
        elif snp and snp.rx_mbs > 0 and snp.tx_mbs > 0:
            vs = f"**{r.tx_mbs / snp.tx_mbs:.2f}×** / **{r.rx_mbs / snp.rx_mbs:.2f}×**"
        else:
            vs = "-"
        lines.append(
            f"| {r.label} | {r.init_ms} ms | {r.rtt_p50_us} µs | {r.rtt_p99_us} µs | "
            f"{r.tx_mbs:.1f} | {r.rx_mbs:.1f} | {rx_gbps:.2f} | {vs} |"
        )
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="Run QEMU OVMF L2 wire-speed benchmarks")
    ap.add_argument("--build-dir", type=pathlib.Path, required=True, help="CMake build directory")
    ap.add_argument("--drivers", default="", help="Optional comma-separated subset of drivers")
    ap.add_argument("--report", type=pathlib.Path, help="Optional Markdown report output path")
    args = ap.parse_args()

    peer_bin = args.build_dir / "udrv_bench_peer"
    efi_bin = args.build_dir / "host-c" / "c-bench.efi"
    udrv_dir = args.build_dir / "sdk" / "udrv"

    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found")
    ovmf_code, ovmf_vars_src = find_ovmf()
    accel = os.environ.get("QEMU_ACCEL", "kvm" if pathlib.Path("/dev/kvm").exists() else "tcg")

    selected = list(DEFAULT_DRIVERS)
    if args.drivers:
        wanted = {x.strip() for x in args.drivers.split(",") if x.strip()}
        selected = [(d, dev) for d, dev in DEFAULT_DRIVERS if d in wanted]

    rows: list[BenchRow] = []
    print("Running host Linux socket ceiling...", flush=True)
    host_row = run_host_ceiling(peer_bin)
    rows.append(host_row)
    print(f"  {host_row.label}: RTT p50={host_row.rtt_p50_us}us TX={host_row.tx_mbs:.1f} MB/s RX={host_row.rx_mbs:.1f} MB/s", flush=True)

    print("Running OVMF native VirtioNetDxe (EFI_SIMPLE_NETWORK_PROTOCOL)...", flush=True)
    snp_row = run_qemu_bench(
        "OVMF native `VirtioNetDxe` (SNP)",
        peer_bin, efi_bin, qemu, ovmf_code, ovmf_vars_src, accel,
        "virtio-net-pci", None, snp_mode=True,
    )
    rows.append(snp_row)
    print(f"  {snp_row.label}: init={snp_row.init_ms}ms RTT p50={snp_row.rtt_p50_us}us TX={snp_row.tx_mbs:.1f} MB/s RX={snp_row.rx_mbs:.1f} MB/s", flush=True)

    for drv, dev in selected:
        udrv = udrv_dir / f"{drv}.udrv"
        if not udrv.is_file():
            print(f"  SKIP {drv} (missing {udrv})", flush=True)
            continue
        print(f"Running Linux `{drv}.udrv` (-device {dev})...", flush=True)
        row = run_qemu_bench(
            f"Linux `{drv}.udrv` (`{dev}`)",
            peer_bin, efi_bin, qemu, ovmf_code, ovmf_vars_src, accel,
            dev, udrv, snp_mode=False,
        )
        rows.append(row)
        print(
            f"  {row.label}: init={row.init_ms}ms RTT p50={row.rtt_p50_us}us "
            f"TX={row.tx_mbs:.1f} MB/s ({row.tx_frames}f) RX={row.rx_mbs:.1f} MB/s ({row.rx_frames}f)",
            flush=True,
        )

    md = format_table(rows, accel)
    print("\n" + md, flush=True)
    if args.report:
        args.report.write_text(md)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
