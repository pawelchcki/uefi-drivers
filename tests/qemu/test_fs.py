#!/usr/bin/env python3
"""QEMU OVMF KVM verification for read-only Linux filesystem (.udrv) drivers inside UEFI.

Builds a real formatted disk image (exfat, squashfs, ext4, ntfs3, btrfs, xfs)
populated with /hello.txt, /subdir/payload.bin (64 KiB deterministic payload),
and (on POSIX filesystems) /link.txt -> subdir/payload.bin, attaches it to QEMU
as a second virtio-blk drive, boots OVMF with c-fs-demo.efi + <fs>.udrv, and
verifies SHA-256 of the payload read via BOTH udrv_fs_* and UEFI's standard
EFI_SIMPLE_FILE_SYSTEM_PROTOCOL.
"""

import hashlib
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile


HELLO_BYTES = b"hello from linux fs inside uefi\n"


def build_payload() -> bytes:
    out = bytearray(65536)
    for i in range(len(out)):
        out[i] = ((i * 73) ^ (i >> 5) ^ 0xA5) & 0xFF
    return bytes(out)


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


def populate_tree(root: pathlib.Path, payload: bytes, with_symlink: bool) -> None:
    (root / "hello.txt").write_bytes(HELLO_BYTES)
    sub = root / "subdir"
    sub.mkdir()
    (sub / "payload.bin").write_bytes(payload)
    if with_symlink:
        os.symlink("subdir/payload.bin", root / "link.txt")


def build_exfat_image(img: pathlib.Path, payload: bytes) -> None:
    # Create 4 MiB exFAT image formatted with mkfs.exfat, then populate via
    # exfatprogs or Python? Wait: mkfs.exfat doesn't have -d; let's check mtools or debugfs or
    # fuse/guestfish/exfat! Actually we can check if mtools / exfat or python exfat writer is needed.
    # Let's check: mkfs.exfat on Linux doesn't take -d, so we'll populate cleanly with python
    # or check available userspace tools!
    img.write_bytes(b"\x00" * (4 * 1024 * 1024))
    subprocess.run(["mkfs.exfat", "-L", "UEFITEST", str(img)], check=True, capture_output=True)
    _inject_exfat_files(img, payload)


def _exfat_entry_checksum(entries: bytearray) -> int:
    s = 0
    for i, b in enumerate(entries):
        if i in (2, 3):
            continue
        s = (((s & 1) << 15) | (s >> 1)) + b
        s &= 0xFFFF
    return s


def _exfat_name_hash(name: str) -> int:
    raw = name.upper().encode("utf-16le")
    h = 0
    for b in raw:
        h = (((h & 1) << 15) | (h >> 1)) + b
        h &= 0xFFFF
    return h


def _make_exfat_entry_set(name: str, is_dir: bool, first_clu: int, data_len: int) -> bytes:
    u16 = name.encode("utf-16le")
    nchars = len(u16) // 2
    name_entries = (nchars + 14) // 15
    sec_count = 1 + name_entries
    buf = bytearray(32 * (1 + sec_count))
    # File Directory Entry (0x85)
    buf[0] = 0x85
    buf[1] = sec_count
    attr = 0x0010 if is_dir else 0x0020
    buf[4:6] = attr.to_bytes(2, "little")
    # Stream Extension Entry (0xC0)
    s = 32
    buf[s + 0] = 0xC0
    buf[s + 1] = 0x03  # AllocationPossible | NoFatChain (contiguous!)
    buf[s + 3] = nchars
    buf[s + 4:s + 6] = _exfat_name_hash(name).to_bytes(2, "little")
    buf[s + 8:s + 16] = data_len.to_bytes(8, "little")
    buf[s + 20:s + 24] = first_clu.to_bytes(4, "little")
    buf[s + 24:s + 32] = data_len.to_bytes(8, "little")
    # File Name Entries (0xC1)
    for idx in range(name_entries):
        o = 64 + idx * 32
        buf[o + 0] = 0xC1
        buf[o + 1] = 0x00
        chunk = u16[idx * 30 : (idx + 1) * 30]
        buf[o + 2 : o + 2 + len(chunk)] = chunk
    csum = _exfat_entry_checksum(buf)
    buf[2:4] = csum.to_bytes(2, "little")
    return bytes(buf)


def _inject_exfat_files(img_path: pathlib.Path, payload: bytes) -> None:
    """Populate a freshly mkfs.exfat-formatted image without root/mount."""
    data = bytearray(img_path.read_bytes())
    sec_shift = data[108]
    spc_shift = data[109]
    sec_size = 1 << sec_shift
    clu_size = 1 << (sec_shift + spc_shift)
    fat_off = int.from_bytes(data[80:84], "little") * sec_size
    heap_off = int.from_bytes(data[88:92], "little") * sec_size
    root_clu = int.from_bytes(data[96:100], "little")

    def clu_off(c: int) -> int:
        return heap_off + (c - 2) * clu_size

    # Locate allocation bitmap cluster (entry type 0x81 in root directory)
    root_pos = clu_off(root_clu)
    bitmap_clu = 2
    ins = 0
    while ins < clu_size and data[root_pos + ins] != 0:
        if data[root_pos + ins] == 0x81:
            bitmap_clu = int.from_bytes(data[root_pos + ins + 20 : root_pos + ins + 24], "little")
        ins += 32
    bitmap_pos = clu_off(bitmap_clu)

    # Allocate contiguous clusters right after root_clu
    next_clu = root_clu + 1

    def alloc_clusters(nbytes: int) -> int:
        nonlocal next_clu
        nclu = max(1, (nbytes + clu_size - 1) // clu_size)
        start = next_clu
        next_clu += nclu
        for i in range(nclu):
            c = start + i
            val = (c + 1) if (i + 1 < nclu) else 0xFFFFFFFF
            data[fat_off + c * 4 : fat_off + c * 4 + 4] = val.to_bytes(4, "little")
            bit = c - 2
            data[bitmap_pos + (bit // 8)] |= 1 << (bit % 8)
        return start

    # 1) /hello.txt
    hello_clu = alloc_clusters(len(HELLO_BYTES))
    data[clu_off(hello_clu) : clu_off(hello_clu) + len(HELLO_BYTES)] = HELLO_BYTES
    e_hello = _make_exfat_entry_set("hello.txt", False, hello_clu, len(HELLO_BYTES))
    data[root_pos + ins : root_pos + ins + len(e_hello)] = e_hello
    ins += len(e_hello)

    # 2) /subdir + /subdir/payload.bin
    subdir_clu = alloc_clusters(clu_size)
    payload_clu = alloc_clusters(len(payload))
    data[clu_off(payload_clu) : clu_off(payload_clu) + len(payload)] = payload

    e_payload = _make_exfat_entry_set("payload.bin", False, payload_clu, len(payload))
    data[clu_off(subdir_clu) : clu_off(subdir_clu) + len(e_payload)] = e_payload

    e_subdir = _make_exfat_entry_set("subdir", True, subdir_clu, clu_size)
    data[root_pos + ins : root_pos + ins + len(e_subdir)] = e_subdir
    img_path.write_bytes(bytes(data))


def build_fs_image(fs_type: str, tmp_dir: pathlib.Path, payload: bytes) -> tuple[pathlib.Path, bool]:
    img = tmp_dir / f"disk_{fs_type}.img"
    src_dir = tmp_dir / f"src_{fs_type}"
    src_dir.mkdir()

    if fs_type == "exfat":
        build_exfat_image(img, payload)
        return img, False

    if fs_type == "ntfs3":
        img.write_bytes(b"\x00" * (8 * 1024 * 1024))
        subprocess.run(["mkntfs", "-F", "-q", "-L", "UEFITEST", str(img)], check=True, capture_output=True)
        hello_file = tmp_dir / "hello.txt"
        payload_file = tmp_dir / "payload.bin"
        hello_file.write_bytes(HELLO_BYTES)
        payload_file.write_bytes(payload)
        subprocess.run(["ntfscp", "-f", str(img), str(hello_file), "/hello.txt"], check=True, capture_output=True)
        subprocess.run(["ntfscp", "-f", str(img), str(payload_file), "/payload.bin"], check=True, capture_output=True)
        return img, False

    populate_tree(src_dir, payload, with_symlink=True)
    if fs_type == "squashfs":
        subprocess.run(
            ["mksquashfs", str(src_dir), str(img), "-comp", "gzip", "-noappend", "-quiet"],
            check=True,
        )
        # Pad to 4 KiB multiple for virtio-blk
        sz = img.stat().st_size
        pad = (4096 - (sz % 4096)) % 4096
        if pad:
            with img.open("ab") as f:
                f.write(b"\x00" * pad)
        return img, True

    if fs_type == "ext4":
        img.write_bytes(b"\x00" * (16 * 1024 * 1024))
        subprocess.run(
            ["mkfs.ext4", "-q", "-F", "-d", str(src_dir), "-L", "UEFITEST", str(img)],
            check=True,
        )
        return img, True

    if fs_type == "btrfs":
        img.write_bytes(b"\x00" * (128 * 1024 * 1024))
        subprocess.run(
            ["mkfs.btrfs", "-q", "-f", "-r", str(src_dir), "-L", "UEFITEST", str(img)],
            check=True,
        )
        return img, True

    if fs_type == "xfs":
        with img.open("wb") as f:
            f.truncate(320 * 1024 * 1024)
        proto = tmp_dir / "xfs.proto"
        proto.write_text(
            "/\n"
            "0 0\n"
            "d--755 0 0\n"
            f"hello.txt ---644 0 0 {src_dir / 'hello.txt'}\n"
            "subdir d--755 0 0\n"
            f"payload.bin ---644 0 0 {src_dir / 'subdir' / 'payload.bin'}\n"
            "$\n"
            "link.txt l--777 0 0 subdir/payload.bin\n"
            "$\n"
        )
        subprocess.run(
            ["mkfs.xfs", "-q", "-f", "-p", str(proto), "-L", "UEFITEST", str(img)],
            check=True,
        )
        return img, True

    raise ValueError(f"Unsupported filesystem type: {fs_type}")


def main():
    if len(sys.argv) != 4:
        raise SystemExit(f"usage: {sys.argv[0]} <fs_type> <c-fs-demo.efi> <driver.udrv>")

    fs_type = sys.argv[1]
    efi_bin = pathlib.Path(sys.argv[2])
    udrv_bin = pathlib.Path(sys.argv[3])
    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found in PATH")
    ovmf_code, ovmf_vars_src = find_ovmf()

    payload = build_payload()
    expected_sha256 = hashlib.sha256(payload).hexdigest()

    with tempfile.TemporaryDirectory(prefix=f"udrv_fs_{fs_type}_") as tmp:
        tmp_dir = pathlib.Path(tmp)
        vars_fd = tmp_dir / "OVMF_VARS.fd"
        shutil.copyfile(ovmf_vars_src, vars_fd)
        vars_fd.chmod(0o644)

        disk_img, has_symlink = build_fs_image(fs_type, tmp_dir, payload)

        esp_dir = tmp_dir / "esp"
        (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
        (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
        shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
        shutil.copyfile(udrv_bin, esp_dir / "EFI" / "UEFIDRV" / "FS.UDRV")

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
            "-drive", f"if=virtio,format=raw,readonly=on,file={disk_img}",
        ]
        print("Launching QEMU FS test:", " ".join(cmd), flush=True)
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
        output = proc.stdout + "\n" + proc.stderr
        print("=== QEMU SERIAL OUTPUT ===", flush=True)
        print(output, flush=True)

        expected = (
            f"UDRV_FS_PASS fs={fs_type} hello_ok=1 payload_bytes={len(payload)} "
            f"sha256={expected_sha256} sfs_sha256={expected_sha256}"
        )
        if expected not in output:
            raise AssertionError(f"Missing pass marker:\n  expected: {expected}")
        if has_symlink and "symlink_ok=1" not in output:
            raise AssertionError("Expected symlink_ok=1 for POSIX filesystem")
        print(f"PASS: Linux {fs_type}.udrv mounted & verified via udrv_fs + EFI_SIMPLE_FILE_SYSTEM_PROTOCOL!", flush=True)


if __name__ == "__main__":
    main()
