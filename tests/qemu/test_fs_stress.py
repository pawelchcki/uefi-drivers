#!/usr/bin/env python3
"""QEMU OVMF adversarial filesystem torture + RW-immutability + corrupt-disk stress test.

Attaches 3 hostile/corrupt virtio-blk disks (all-zeros, random garbage, and a
superblock-corrupted copy of the real FS) BEFORE the valid torture disk (attached
WRITABLE readonly=off!). Verifies:
  1. udrv_fs_open_auto cleanly skips all 3 corrupt disks without crash/hang.
  2. 2 MiB irregular unaligned reads, random seeks, zero-byte file, UINT64_MAX offsets.
  3. Sparse file holes, 8-level deep path, 220-entry paginated directory, symlink loops (-ELOOP),
     dangling symlinks, chained symlinks, traversal clamping.
  4. Hostile EFI_FILE_PROTOCOL RW attempts (Open WRITE/CREATE, Write, Delete, SetInfo, Flush),
     unpaired UTF-16 surrogates, overlong paths, EFI_BUFFER_TOO_SMALL dir retry, -EBUSY UAF guard.
  5. Raw disk image SHA-256 is BIT-FOR-BIT IDENTICAL after QEMU exits (proving zero writes even
     when attached RW!).
"""

import hashlib
import os
import pathlib
import random
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_fs import find_ovmf, _make_exfat_entry_set


DEEP_BYTES = b"deep-nested-uefi-torture-payload\n"
BIG_SIZE = 2 * 1024 * 1024
SPARSE_SIZE = 256 * 1024
COMPRESS_SIZE = 512 * 1024


def build_big_payload() -> bytes:
    out = bytearray(BIG_SIZE)
    for i in range(BIG_SIZE):
        out[i] = ((i * 73) ^ (i >> 5) ^ 0xA5) & 0xFF
    return bytes(out)


def build_compressible_payload() -> bytes:
    """512 KiB (> 64-slot folio cache) highly compressible non-zero payload for Btrfs zstd/zlib/lzo."""
    chunk = b"BTRFS_ZSTD_COMPRESS_NONZERO_BLOCK_0123456789ABCDEF\n" * 64
    out = bytearray()
    blk = 0
    while len(out) < COMPRESS_SIZE:
        out.extend(f"[BLK:{blk:04d}]".encode())
        out.extend(chunk)
        blk += 1
    return bytes(out[:COMPRESS_SIZE])


def create_sparse_file(path: pathlib.Path) -> bytes:
    """Create a real OS sparse file with holes at 0..64K, 68K..192K, 196K..252K."""
    with path.open("wb") as f:
        f.truncate(SPARSE_SIZE)
        f.seek(64 * 1024)
        f.write(b"ISLAND_A_0123456789" * 200)
        f.seek(192 * 1024)
        f.write(b"ISLAND_B_FEDCBA9876" * 200)
        f.seek(SPARSE_SIZE - 512)
        f.write(b"TAIL_MARKER_END!" * 32)
    return path.read_bytes()


def populate_torture_tree(root: pathlib.Path, big: bytes, comp: bytes) -> bytes:
    (root / "empty.bin").write_bytes(b"")
    (root / "big_2m.bin").write_bytes(big)
    (root / "compress_test.bin").write_bytes(comp)
    sparse_bytes = create_sparse_file(root / "sparse.bin")

    deep = root / "a" / "b" / "c" / "d" / "e" / "f" / "g" / "h"
    deep.mkdir(parents=True)
    (deep / "deep.txt").write_bytes(DEEP_BYTES)

    many = root / "many"
    many.mkdir()
    for i in range(220):
        (many / f"f{i:03d}.txt").write_bytes(f"file-{i:03d}\n".encode())

    # POSIX symlink traps
    os.symlink("loop_b", root / "loop_a")
    os.symlink("loop_a", root / "loop_b")
    os.symlink("/does/not/exist", root / "dangling")
    os.symlink("a/b/c/d/e/f/g/h/deep.txt", root / "chain_1")
    os.symlink("chain_1", root / "chain_2")
    os.symlink("chain_2", root / "chain_3")
    return sparse_bytes


def build_corrupt_copy(src: pathlib.Path, dst: pathlib.Path, fs_type: str) -> None:
    """Create a superblock-corrupted image that MUST be cleanly rejected by mount."""
    data = bytearray(src.read_bytes()[: min(src.stat().st_size, 4 * 1024 * 1024)])
    # Corrupt primary superblock / header regions depending on filesystem
    for off in (0, 512, 1024, 2048, 4096, 65536):
        if off + 64 <= len(data):
            for k in range(64):
                data[off + k] ^= 0xFF
    dst.write_bytes(bytes(data))


def build_exfat_torture_image(img: pathlib.Path, big: bytes) -> None:
    img.write_bytes(b"\x00" * (8 * 1024 * 1024))
    subprocess.run(["mkfs.exfat", "-L", "TORTURE", str(img)], check=True, capture_output=True)
    data = bytearray(img.read_bytes())
    sec_shift = data[108]
    spc_shift = data[109]
    sec_size = 1 << sec_shift
    clu_size = 1 << (sec_shift + spc_shift)
    fat_off = int.from_bytes(data[80:84], "little") * sec_size
    heap_off = int.from_bytes(data[88:92], "little") * sec_size
    root_clu = int.from_bytes(data[96:100], "little")

    def clu_off(c: int) -> int:
        return heap_off + (c - 2) * clu_size

    root_pos = clu_off(root_clu)
    bitmap_clu = 2
    ins = 0
    while ins < clu_size and data[root_pos + ins] != 0:
        if data[root_pos + ins] == 0x81:
            bitmap_clu = int.from_bytes(data[root_pos + ins + 20 : root_pos + ins + 24], "little")
        ins += 32
    bitmap_pos = clu_off(bitmap_clu)
    next_clu = root_clu + 1

    def alloc_clusters(nbytes: int) -> int:
        nonlocal next_clu
        if nbytes == 0:
            return 0
        nclu = (nbytes + clu_size - 1) // clu_size
        start = next_clu
        next_clu += nclu
        for i in range(nclu):
            c = start + i
            val = (c + 1) if (i + 1 < nclu) else 0xFFFFFFFF
            data[fat_off + c * 4 : fat_off + c * 4 + 4] = val.to_bytes(4, "little")
            bit = c - 2
            data[bitmap_pos + (bit // 8)] |= 1 << (bit % 8)
        return start

    # /empty.bin (0 bytes)
    e_empty = _make_exfat_entry_set("empty.bin", False, 0, 0)
    data[root_pos + ins : root_pos + ins + len(e_empty)] = e_empty
    ins += len(e_empty)

    # /big_2m.bin (2 MiB)
    big_clu = alloc_clusters(len(big))
    data[clu_off(big_clu) : clu_off(big_clu) + len(big)] = big
    e_big = _make_exfat_entry_set("big_2m.bin", False, big_clu, len(big))
    data[root_pos + ins : root_pos + ins + len(e_big)] = e_big
    ins += len(e_big)
    img.write_bytes(bytes(data))


def build_torture_image(fs_type: str, tmp_dir: pathlib.Path, big: bytes, comp: bytes):
    img = tmp_dir / f"torture_{fs_type}.img"
    src_dir = tmp_dir / f"src_{fs_type}"
    src_dir.mkdir()

    if fs_type == "exfat":
        build_exfat_torture_image(img, big)
        return img, None, None, False, False, False

    if fs_type == "ntfs3":
        img.write_bytes(b"\x00" * (16 * 1024 * 1024))
        subprocess.run(["mkntfs", "-F", "-q", "-L", "TORTURE", str(img)], check=True, capture_output=True)
        empty_f = tmp_dir / "empty.bin"
        big_f = tmp_dir / "big_2m.bin"
        empty_f.write_bytes(b"")
        big_f.write_bytes(big)
        subprocess.run(["ntfscp", "-f", str(img), str(empty_f), "/empty.bin"], check=True, capture_output=True)
        subprocess.run(["ntfscp", "-f", str(img), str(big_f), "/big_2m.bin"], check=True, capture_output=True)
        return img, None, None, False, False, False

    sparse_bytes = populate_torture_tree(src_dir, big, comp)
    if fs_type == "squashfs":
        subprocess.run(
            ["mksquashfs", str(src_dir), str(img), "-comp", "gzip", "-noappend", "-quiet"],
            check=True,
        )
        sz = img.stat().st_size
        pad = (4096 - (sz % 4096)) % 4096
        if pad:
            with img.open("ab") as f:
                f.write(b"\x00" * pad)
        return img, sparse_bytes, comp, True, True, True

    if fs_type == "ext4":
        img.write_bytes(b"\x00" * (32 * 1024 * 1024))
        subprocess.run(
            ["mkfs.ext4", "-q", "-F", "-d", str(src_dir), "-L", "TORTURE", str(img)],
            check=True,
        )
        return img, sparse_bytes, comp, True, True, True

    if fs_type == "btrfs":
        img.write_bytes(b"\x00" * (160 * 1024 * 1024))
        help_res = subprocess.run(
            ["mkfs.btrfs", "--help"], capture_output=True, text=True, check=False
        )
        cmd = ["mkfs.btrfs", "-q", "-f"]
        if "--compress" in (help_res.stdout + help_res.stderr):
            cmd += ["--compress", "zstd"]
        cmd += ["-r", str(src_dir), "-L", "TORTURE", str(img)]
        subprocess.run(cmd, check=True)
        return img, sparse_bytes, comp, True, True, True

    if fs_type == "xfs":
        with img.open("wb") as f:
            f.truncate(320 * 1024 * 1024)
        proto_lines = [
            "/",
            "0 0",
            "d--755 0 0",
            f"empty.bin ---644 0 0 {src_dir / 'empty.bin'}",
            f"big_2m.bin ---644 0 0 {src_dir / 'big_2m.bin'}",
            f"compress_test.bin ---644 0 0 {src_dir / 'compress_test.bin'}",
            f"sparse.bin ---644 0 0 {src_dir / 'sparse.bin'}",
            "a d--755 0 0",
            "b d--755 0 0",
            "c d--755 0 0",
            "d d--755 0 0",
            "e d--755 0 0",
            "f d--755 0 0",
            "g d--755 0 0",
            "h d--755 0 0",
            f"deep.txt ---644 0 0 {src_dir / 'a/b/c/d/e/f/g/h/deep.txt'}",
            "$", "$", "$", "$", "$", "$", "$", "$",
            "many d--755 0 0",
        ]
        for i in range(220):
            proto_lines.append(f"f{i:03d}.txt ---644 0 0 {src_dir / 'many' / f'f{i:03d}.txt'}")
        proto_lines.extend([
            "$",
            "loop_a l--777 0 0 loop_b",
            "loop_b l--777 0 0 loop_a",
            "dangling l--777 0 0 /does/not/exist",
            "chain_1 l--777 0 0 a/b/c/d/e/f/g/h/deep.txt",
            "chain_2 l--777 0 0 chain_1",
            "chain_3 l--777 0 0 chain_2",
            "$",
        ])
        proto = tmp_dir / "xfs_torture.proto"
        proto.write_text("\n".join(proto_lines) + "\n")
        subprocess.run(
            ["mkfs.xfs", "-q", "-f", "-p", str(proto), "-L", "TORTURE", str(img)],
            check=True,
        )
        return img, sparse_bytes, comp, True, True, True

    raise ValueError(f"Unsupported fs_type: {fs_type}")


def sha256_file(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(1024 * 1024)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def main():
    if len(sys.argv) != 4:
        raise SystemExit(f"usage: {sys.argv[0]} <fs_type> <c-fs-stress-demo.efi> <driver.udrv>")

    fs_type = sys.argv[1]
    efi_bin = pathlib.Path(sys.argv[2])
    udrv_bin = pathlib.Path(sys.argv[3])
    qemu = shutil.which(os.environ.get("QEMU", "qemu-system-x86_64"))
    if not qemu:
        raise FileNotFoundError("qemu-system-x86_64 not found")
    ovmf_code, ovmf_vars_src = find_ovmf()

    big = build_big_payload()
    big_sha = hashlib.sha256(big).hexdigest()
    comp = build_compressible_payload()

    with tempfile.TemporaryDirectory(prefix=f"udrv_fs_stress_{fs_type}_") as tmp:
        tmp_dir = pathlib.Path(tmp)
        vars_fd = tmp_dir / "OVMF_VARS.fd"
        shutil.copyfile(ovmf_vars_src, vars_fd)
        vars_fd.chmod(0o644)

        disk_img, sparse_bytes, comp_bytes, exp_deep, exp_many, exp_sym = build_torture_image(
            fs_type, tmp_dir, big, comp
        )
        sparse_sha = hashlib.sha256(sparse_bytes).hexdigest() if sparse_bytes is not None else None
        comp_sha = hashlib.sha256(comp_bytes).hexdigest() if comp_bytes is not None else None

        # 3 hostile/corrupt disks placed BEFORE the valid disk!
        zero_img = tmp_dir / "corrupt_zeros.img"
        zero_img.write_bytes(b"\x00" * (1024 * 1024))

        rand_img = tmp_dir / "corrupt_random.img"
        rng = random.Random(0x5EED1234)
        rand_img.write_bytes(rng.randbytes(1024 * 1024))

        mangled_img = tmp_dir / "corrupt_superblock.img"
        build_corrupt_copy(disk_img, mangled_img, fs_type)

        extra_hostile_drives = []
        if fs_type == "ext4":
            # Blocksize > PAGE_SIZE (8192) MUST be cleanly rejected by sb_set_blocksize() without crash!
            bigblk_img = tmp_dir / "corrupt_ext4_8k.img"
            bigblk_img.write_bytes(b"\x00" * (8 * 1024 * 1024))
            subprocess.run(
                ["mkfs.ext4", "-q", "-F", "-b", "8192", "-L", "BIGBLK", str(bigblk_img)],
                check=True,
            )
            extra_hostile_drives.extend(["-drive", f"if=virtio,format=raw,readonly=on,file={bigblk_img}"])

        # Record exact disk SHA-256 BEFORE attaching WRITABLE (readonly=off) to QEMU!
        disk_sha_before = sha256_file(disk_img)

        esp_dir = tmp_dir / "esp"
        (esp_dir / "EFI" / "BOOT").mkdir(parents=True)
        (esp_dir / "EFI" / "UEFIDRV").mkdir(parents=True)
        shutil.copyfile(efi_bin, esp_dir / "EFI" / "BOOT" / "BOOTX64.EFI")
        shutil.copyfile(udrv_bin, esp_dir / "EFI" / "UEFIDRV" / "FS.UDRV")

        accel = os.environ.get("QEMU_ACCEL", "kvm" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "tcg")
        cmd = [
            qemu, "-machine", "q35", "-accel", accel, "-m", "512", "-smp", "1",
            "-nodefaults", "-no-reboot", "-display", "none", "-serial", "stdio",
            "-drive", f"if=pflash,format=raw,readonly=on,file={ovmf_code}",
            "-drive", f"if=pflash,format=raw,file={vars_fd}",
            "-drive", f"if=virtio,format=raw,readonly=on,file=fat:ro:{esp_dir}",
            "-drive", f"if=virtio,format=raw,readonly=on,file={zero_img}",
            "-drive", f"if=virtio,format=raw,readonly=on,file={rand_img}",
            "-drive", f"if=virtio,format=raw,readonly=on,file={mangled_img}",
            *extra_hostile_drives,
            "-drive", f"if=virtio,format=raw,readonly=off,file={disk_img}",
        ]
        print(f"Launching QEMU adversarial FS torture ({fs_type}):", " ".join(cmd), flush=True)
        proc = subprocess.run(cmd, capture_output=True, timeout=120)
        raw_out = proc.stdout + b"\n" + proc.stderr
        output = raw_out.decode("utf-8", errors="replace")
        print("=== QEMU SERIAL OUTPUT ===", flush=True)
        print(output, flush=True)
        if "\ufffd" in output:
            raise AssertionError("Corrupt non-UTF-8 garbage detected in serial output (vsnprintf/format bug?)")

        # Verify raw disk image was NOT mutated by a single bit despite readonly=off!
        disk_sha_after = sha256_file(disk_img)
        if disk_sha_after != disk_sha_before:
            raise AssertionError(
                f"DISK CORRUPTION! {fs_type} mutated raw writable disk image!\n"
                f"  before={disk_sha_before}\n  after ={disk_sha_after}"
            )

        expected = f"UDRV_FS_STRESS_PASS fs={fs_type} big_sha256={big_sha} sfs_sha256={big_sha}"
        if expected not in output:
            raise AssertionError(f"Missing pass marker:\n  expected: {expected}")
        if sparse_sha and f"sparse_ok=1 sparse_sha256={sparse_sha}" not in output:
            raise AssertionError(f"Sparse file verification failed (expected {sparse_sha})")
        if comp_sha and f"compress_ok=1 compress_sha256={comp_sha}" not in output:
            raise AssertionError(f"Compressed file verification failed (expected {comp_sha})")
        if exp_deep and "deep_ok=1" not in output:
            raise AssertionError("Expected deep_ok=1")
        if exp_many and "many_ok=1" not in output:
            raise AssertionError("Expected many_ok=1")
        if exp_sym and "symlink_torture_ok=1" not in output:
            raise AssertionError("Expected symlink_torture_ok=1")
        print(f"PASS: Adversarial FS torture ({fs_type}) + 3 corrupt disks skipped + RW immutability verified!", flush=True)


if __name__ == "__main__":
    main()
