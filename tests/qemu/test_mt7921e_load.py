#!/usr/bin/env python3
"""Standalone QEMU OVMF verification for dynamically loading upstream Linux mt7921e.udrv inside UEFI."""

import os
import pathlib
import shutil
import subprocess
import sys
import tempfile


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
        raise SystemExit(f"usage: {sys.argv[0]} <mt7921e-load-demo.efi> <mt7921e.udrv>")

    efi_bin = pathlib.Path(sys.argv[1])
    udrv_bin = pathlib.Path(sys.argv[2])
    udrv_size = udrv_bin.stat().st_size
    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found in PATH")
    ovmf_code, ovmf_vars_src = find_ovmf()

    with tempfile.TemporaryDirectory(prefix="udrv_mt7921e_") as tmp:
        tmp_dir = pathlib.Path(tmp)
        vars_fd = tmp_dir / "OVMF_VARS.fd"
        shutil.copyfile(ovmf_vars_src, vars_fd)
        vars_fd.chmod(0o644)

        esp_dir = tmp_dir / "esp"
        (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
        (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
        shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
        shutil.copyfile(udrv_bin, esp_dir / "EFI" / "UEFIDRV" / "MT7921E.UDRV")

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
            "-netdev", "user,id=net0",
            "-device", "e1000,netdev=net0,romfile=",
        ]
        print("Launching QEMU:", " ".join(cmd), flush=True)
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=90)
        output = proc.stdout + "\n" + proc.stderr
        print("=== QEMU SERIAL OUTPUT ===", flush=True)
        print(output, flush=True)

        expected = f"UDRV_MT7921E_PASS bytes={udrv_size} drivers=1 is_wifi=1 non_mtk_rc=-19"
        if expected not in output:
            raise AssertionError(f"Missing pass marker:\n  expected: {expected}")
        print("PASS: Upstream Linux mt7921e.udrv loaded & verified inside UEFI!", flush=True)


if __name__ == "__main__":
    main()
