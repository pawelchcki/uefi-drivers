#!/usr/bin/env python3
"""Generic QEMU OVMF KVM/TCG load-tester for all compiled Wi-Fi .udrv modules.

Dynamically loads each compiled Wi-Fi .udrv inside real QEMU OVMF UEFI firmware,
verifying:
  1. Strict ELF64 PIE loading (100% pure R_X86_64_RELATIVE)
  2. dde_module_entry() succeeds and registers >= 1 PCI driver (drivers=1)
  3. Module advertises is_wifi=1
  4. Upstream PCI ID table cleanly rejects non-matching PCI device 8086:100e (-ENODEV = -19)
  5. Clean module shutdown() without crash or hang
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import time


REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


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


@dataclass
class LoadTestResult:
    name: str
    size_bytes: int
    drivers: int
    ok: bool
    elapsed_s: float
    marker: str
    error: str = ""


def test_one_udrv(
    efi_bin: pathlib.Path,
    udrv_bin: pathlib.Path,
    qemu: str,
    ovmf_code: pathlib.Path,
    ovmf_vars_src: pathlib.Path,
    accel: str,
    timeout_s: int,
) -> LoadTestResult:
    t0 = time.monotonic()
    name = udrv_bin.stem
    udrv_size = udrv_bin.stat().st_size
    marker_re = re.compile(
        rf"UDRV_MT7921E_PASS bytes={udrv_size} drivers=(\d+) is_wifi=1 non_mtk_rc=-19"
    )

    with tempfile.TemporaryDirectory(prefix=f"udrv_wifi_{name}_") as tmp:
        tmp_dir = pathlib.Path(tmp)
        vars_fd = tmp_dir / "OVMF_VARS.fd"
        shutil.copyfile(ovmf_vars_src, vars_fd)
        vars_fd.chmod(0o644)

        esp_dir = tmp_dir / "esp"
        (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
        (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
        shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
        shutil.copyfile(udrv_bin, esp_dir / "EFI" / "UEFIDRV" / "MT7921E.UDRV")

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
            "-netdev", "user,id=net0",
            "-device", "e1000,netdev=net0,romfile=",
        ]
        try:
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout_s)
            output = proc.stdout + "\n" + proc.stderr
        except subprocess.TimeoutExpired as exc:
            return LoadTestResult(
                name=name,
                size_bytes=udrv_size,
                drivers=0,
                ok=False,
                elapsed_s=time.monotonic() - t0,
                marker="",
                error=f"QEMU timed out after {timeout_s}s: {exc}",
            )

        elapsed = time.monotonic() - t0
        m = marker_re.search(output)
        if m and int(m.group(1)) >= 1:
            return LoadTestResult(
                name=name,
                size_bytes=udrv_size,
                drivers=int(m.group(1)),
                ok=True,
                elapsed_s=elapsed,
                marker=m.group(0),
            )

        fail_lines = [l for l in output.splitlines() if "UDRV_" in l or "dde:" in l or "FAIL" in l]
        tail = "\n".join(fail_lines[-10:]) if fail_lines else output[-600:]
        return LoadTestResult(
            name=name,
            size_bytes=udrv_size,
            drivers=0,
            ok=False,
            elapsed_s=elapsed,
            marker="",
            error=f"Missing pass marker ({marker_re.pattern})\n{tail}",
        )


def main() -> int:
    ap = argparse.ArgumentParser(description="QEMU OVMF load-test for compiled Wi-Fi .udrv modules")
    ap.add_argument("efi", type=pathlib.Path, help="Path to mt7921e-load-demo.efi")
    ap.add_argument("udrvs", nargs="*", type=pathlib.Path, help="One or more Wi-Fi .udrv files")
    ap.add_argument("--manifest", type=pathlib.Path, help="Read hardware Wi-Fi drivers from sdk/drivers.json")
    ap.add_argument("--build-dir", type=pathlib.Path, default=REPO_ROOT / "sdk/build", help="Directory containing .udrv files when using --manifest")
    ap.add_argument("--jobs", "-j", type=int, default=min(4, os.cpu_count() or 2), help="Parallel QEMU instances")
    ap.add_argument("--timeout", type=int, default=90, help="Per-VM timeout in seconds")
    ap.add_argument("--report", type=pathlib.Path, help="Write Markdown QEMU load-test summary")
    args = ap.parse_args()

    targets = list(args.udrvs)
    if args.manifest:
        manifest = json.loads(args.manifest.read_text())
        for d in manifest["drivers"]:
            if d["category"] == "wifi" and d.get("qemu_device") is None:
                p = args.build_dir / f"{d['name']}.udrv"
                if p.is_file():
                    targets.append(p)
                else:
                    raise FileNotFoundError(f"Expected built Wi-Fi module missing: {p}")

    if not targets:
        ap.error("Specify one or more .udrv paths or --manifest sdk/drivers.json")

    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found in PATH")
    ovmf_code, ovmf_vars_src = find_ovmf()
    accel = os.environ.get("QEMU_ACCEL", "kvm" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "tcg")

    print(
        f"Running QEMU OVMF ({accel}) load test on {len(targets)} Wi-Fi .udrv module(s) with {args.jobs} worker(s)...",
        flush=True,
    )
    t0 = time.monotonic()
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        results = list(
            pool.map(
                lambda p: test_one_udrv(args.efi, p, qemu, ovmf_code, ovmf_vars_src, accel, args.timeout),
                targets,
            )
        )
    elapsed_total = time.monotonic() - t0

    failed = []
    for r in results:
        if r.ok:
            print(f"  PASS {r.name:16s} ({r.size_bytes:9d} B, drivers={r.drivers}, is_wifi=1, non_match=-19, {r.elapsed_s:.2f}s)", flush=True)
        else:
            failed.append(r)
            print(f"  FAIL {r.name:16s} ({r.elapsed_s:.2f}s)\n{r.error}", flush=True)

    if args.report:
        lines = [
            f"### QEMU OVMF (`{accel}`) Wi-Fi Driver Load Verification",
            "",
            f"**Result:** {len(results) - len(failed)}/{len(results)} Wi-Fi `.udrv` modules loaded, verified (`drivers>=1`, `is_wifi=1`, `probe(8086:100e)=-ENODEV`), and shut down cleanly inside UEFI.",
            "",
            "| Wi-Fi Module | Size | QEMU OVMF Load Test | Time |",
            "|--------------|-----:|---------------------|-----:|",
        ]
        for r in results:
            status = f"PASS (`drivers={r.drivers}, is_wifi=1, -ENODEV`)" if r.ok else "FAIL"
            lines.append(f"| `{r.name}.udrv` | {r.size_bytes / 1024:.1f} KiB | {status} | {r.elapsed_s:.2f}s |")
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text("\n".join(lines) + "\n")

    print(
        f"\nQEMU Wi-Fi Load Summary: {len(results) - len(failed)}/{len(results)} passed in {elapsed_total:.2f}s.",
        flush=True,
    )
    return 0 if not failed else 1


if __name__ == "__main__":
    raise SystemExit(main())
