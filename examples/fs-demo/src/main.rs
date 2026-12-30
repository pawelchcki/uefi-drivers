#![no_std]
#![no_main]

extern crate alloc;

#[path = "../../common.rs"]
mod common;

use alloc::{format, string::String, vec, vec::Vec};
use common::{log_line, log_str, read_esp_file, run_and_shutdown};
use sha2::{Digest, Sha256};
use uefi::{
    Status, boot, cstr16, entry,
    proto::media::{
        file::{File, FileAttribute, FileInfo, FileMode},
        fs::SimpleFileSystem,
    },
};
use uefi_drivers::{DDE_FS_TYPE_REG, DdeFs, discover_block_devices};

const EXPECTED_HELLO: &[u8] = b"hello from linux fs inside uefi\n";

fn sha256_hex(data: &[u8]) -> String {
    let digest = Sha256::digest(data);
    let mut s = String::with_capacity(64);
    for b in digest {
        use core::fmt::Write;
        let _ = write!(&mut s, "{b:02x}");
    }
    s
}

fn verify_via_sfs(sfs_handle: uefi::Handle, expected_size: u64) -> Result<String, &'static str> {
    let mut sfs = boot::open_protocol_exclusive::<SimpleFileSystem>(sfs_handle)
        .map_err(|_| "open SimpleFileSystem on mounted handle failed")?;
    let mut root = sfs.open_volume().map_err(|_| "SFS open_volume failed")?;

    let mut dir_entries = 0usize;
    let mut info_buf = vec![0u8; 512];
    loop {
        match root.read_entry(&mut info_buf) {
            Ok(Some(_)) => dir_entries += 1,
            Ok(None) => break,
            Err(_) => return Err("SFS root read_entry failed"),
        }
    }
    if dir_entries < 2 {
        return Err("SFS root returned fewer than 2 entries");
    }

    let handle = root
        .open(cstr16!("\\subdir\\payload.bin"), FileMode::Read, FileAttribute::empty())
        .or_else(|_| root.open(cstr16!("\\payload.bin"), FileMode::Read, FileAttribute::empty()))
        .map_err(|_| "SFS open payload.bin failed")?;
    let mut file = handle.into_regular_file().ok_or("SFS payload is not a regular file")?;

    let info = file
        .get_info::<FileInfo>(&mut info_buf)
        .map_err(|_| "SFS get_info failed")?;
    if info.file_size() != expected_size {
        return Err("SFS payload file_size mismatch");
    }

    let mut data = vec![0u8; expected_size as usize];
    let mut off = 0usize;
    while off < data.len() {
        let n = file.read(&mut data[off..]).map_err(|_| "SFS file read failed")?;
        if n == 0 {
            break;
        }
        off += n;
    }
    if off != data.len() {
        return Err("SFS payload short read");
    }
    Ok(sha256_hex(&data))
}

fn run_demo() -> Result<(), &'static str> {
    log_line("UDRV_FS_START");

    let udrv = read_esp_file(cstr16!("\\EFI\\UEFIDRV\\FS.UDRV"))?;
    log_line(&format!("loaded_fs_udrv_bytes={}", udrv.len()));

    let devs = discover_block_devices();
    log_line(&format!("block_devs={}", devs.len()));
    if devs.is_empty() {
        return Err("no UEFI BlockIo devices found");
    }

    let (mut fs, matched) = DdeFs::open_auto(&udrv, &devs, Some(log_str))?;
    let fs_name = String::from(fs.fs_name());
    log_line(&format!("mounted_fs={fs_name} dev_idx={matched}"));

    let ents = fs.readdir("/", 16, 0).map_err(|_| "readdir(/) failed")?;
    if ents.len() < 2 {
        return Err("readdir(/) returned fewer than 2 entries");
    }
    for e in &ents {
        log_line(&format!("dirent /{} type={} size={}", e.name_str(), e.file_type, e.size));
    }

    let hello = fs.read_to_vec("/hello.txt").map_err(|_| "read(/hello.txt) failed")?;
    let hello_ok = usize::from(hello.as_slice() == EXPECTED_HELLO);
    if hello_ok == 0 {
        return Err("/hello.txt content mismatch");
    }

    let (payload_path, pst) = match fs.stat("/subdir/payload.bin") {
        Ok(st) => ("/subdir/payload.bin", st),
        Err(_) => (
            "/payload.bin",
            fs.stat("/payload.bin").map_err(|_| "stat(payload.bin) failed")?,
        ),
    };
    if pst.file_type != DDE_FS_TYPE_REG || pst.size == 0 {
        return Err("payload.bin invalid type or empty");
    }
    let payload: Vec<u8> = fs
        .read_to_vec(payload_path)
        .map_err(|_| "read(payload.bin) failed")?;
    if payload.len() as u64 != pst.size {
        return Err("payload.bin short read");
    }
    let sha_hex = sha256_hex(&payload);

    let mut symlink_ok = 0usize;
    if let Ok(target) = fs.readlink("/link.txt") {
        log_line(&format!("readlink /link.txt -> {target}"));
        if let Ok(lbuf) = fs.read_to_vec("/link.txt")
            && lbuf == payload
        {
            symlink_ok = 1;
        }
    }

    let sfs_handle = fs.install_sfs(None).map_err(|_| "install_sfs failed")?;
    let sfs_res = verify_via_sfs(sfs_handle, pst.size);
    fs.uninstall_sfs().map_err(|_| "uninstall_sfs failed")?;
    let sfs_hex = sfs_res?;

    log_line(&format!(
        "UDRV_FS_PASS fs={fs_name} hello_ok={hello_ok} payload_bytes={} sha256={sha_hex} sfs_sha256={sfs_hex} symlink_ok={symlink_ok}",
        pst.size
    ));

    fs.close().map_err(|_| "fs.close failed")?;
    Ok(())
}

#[entry]
fn main() -> Status {
    run_and_shutdown("UDRV_FS_FAIL", run_demo)
}
