use std::env;
use std::path::{Path, PathBuf};
use std::process::Command;

fn find_in_path(name: &str) -> Option<PathBuf> {
    let path_var = env::var_os("PATH")?;
    for dir in env::split_paths(&path_var) {
        let cand = dir.join(name);
        if cand.is_file() {
            return Some(cand);
        }
    }
    None
}

enum CoffCompiler {
    Clang(PathBuf),
    Mingw(PathBuf),
    Zig(PathBuf),
}

fn detect_compiler() -> CoffCompiler {
    for var in ["UEFI_DRIVERS_COFF_CC", "CC_x86_64_unknown_uefi"] {
        if let Ok(val) = env::var(var) {
            if !val.trim().is_empty() {
                let p = PathBuf::from(val.trim());
                let name = p
                    .file_name()
                    .and_then(|s| s.to_str())
                    .unwrap_or("")
                    .to_ascii_lowercase();
                if name.contains("mingw") || name.contains("gcc") {
                    return CoffCompiler::Mingw(p);
                }
                if name == "zig" {
                    return CoffCompiler::Zig(p);
                }
                return CoffCompiler::Clang(p);
            }
        }
    }

    if let Some(p) = find_in_path("clang") {
        return CoffCompiler::Clang(p);
    }
    if let Some(p) = find_in_path("x86_64-w64-mingw32-gcc") {
        return CoffCompiler::Mingw(p);
    }
    if let Some(p) = find_in_path("zig") {
        return CoffCompiler::Zig(p);
    }

    panic!(
        "No COFF-capable C compiler found for x86_64-unknown-uefi.\n\
         Install `clang` (recommended) or `x86_64-w64-mingw32-gcc`, or set \
         CC_x86_64_unknown_uefi=/path/to/clang."
    );
}

fn detect_archiver(compiler: &CoffCompiler) -> PathBuf {
    for var in ["UEFI_DRIVERS_AR", "AR_x86_64_unknown_uefi"] {
        if let Ok(val) = env::var(var) {
            if !val.trim().is_empty() {
                return PathBuf::from(val.trim());
            }
        }
    }
    // Check sibling llvm-ar next to clang first
    if let CoffCompiler::Clang(ref clang_path) = *compiler {
        if let Some(dir) = clang_path.parent() {
            let sibling = dir.join("llvm-ar");
            if sibling.is_file() {
                return sibling;
            }
        }
    }
    for cand in ["llvm-ar", "x86_64-w64-mingw32-ar", "ar"] {
        if let Some(p) = find_in_path(cand) {
            return p;
        }
    }
    panic!("No archiver (llvm-ar or ar) found in PATH");
}

fn compile_coff(
    compiler: &CoffCompiler,
    src: &Path,
    obj: &Path,
    inc_host: &Path,
    inc_abi: &Path,
) {
    let mut cmd = match compiler {
        CoffCompiler::Clang(cc) => {
            let mut c = Command::new(cc);
            c.arg("--target=x86_64-unknown-windows-msvc");
            c
        }
        CoffCompiler::Mingw(cc) => Command::new(cc),
        CoffCompiler::Zig(zig) => {
            let mut c = Command::new(zig);
            c.args(["cc", "--target=x86_64-windows-msvc"]);
            c
        }
    };

    cmd.args([
        "-std=c11",
        "-O2",
        "-ffreestanding",
        "-fno-stack-protector",
        "-mno-stack-arg-probe",
        "-mno-red-zone",
        "-mno-mmx",
        "-mno-sse",
        "-mno-sse2",
        "-fno-builtin",
        "-Wall",
        "-Wextra",
    ])
    .arg(format!("-I{}", inc_host.display()))
    .arg(format!("-I{}", inc_abi.display()))
    .arg("-c")
    .arg(src)
    .arg("-o")
    .arg(obj);

    let status = cmd
        .status()
        .unwrap_or_else(|e| panic!("failed to invoke C compiler for {}: {e}", src.display()));
    if !status.success() {
        panic!("C compiler failed on {} (status: {status})", src.display());
    }
}

fn main() {
    println!("cargo:rerun-if-env-changed=UEFI_DRIVERS_COFF_CC");
    println!("cargo:rerun-if-env-changed=CC_x86_64_unknown_uefi");
    println!("cargo:rerun-if-env-changed=UEFI_DRIVERS_AR");
    println!("cargo:rerun-if-env-changed=AR_x86_64_unknown_uefi");

    let target_os = env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();
    if target_os != "uefi" {
        return;
    }

    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let repo_root = manifest_dir.parent().unwrap().parent().unwrap();
    let host_c_dir = repo_root.join("host-c");
    let inc_host = host_c_dir.join("include");
    let inc_abi = repo_root.join("abi");
    let out_dir = PathBuf::from(env::var("OUT_DIR").unwrap());

    let headers = [
        inc_host.join("uefi_min.h"),
        inc_host.join("uefi_drivers.h"),
        host_c_dir.join("src/elf_internal.h"),
        inc_abi.join("uefi_drivers_abi.h"),
    ];
    for h in &headers {
        println!("cargo:rerun-if-changed={}", h.display());
    }

    let compiler = detect_compiler();
    let ar = detect_archiver(&compiler);

    // Note: mem.c is intentionally excluded because Rust's compiler_builtins
    // provides memcpy/memset/memcmp/memmove on x86_64-unknown-uefi.
    let sources = ["elf.c", "pci.c", "block.c", "fs_sfs.c", "host.c"];
    let mut objs = Vec::with_capacity(sources.len());
    for name in &sources {
        let src = host_c_dir.join("src").join(name);
        println!("cargo:rerun-if-changed={}", src.display());
        let obj = out_dir.join(format!("{name}.obj"));
        compile_coff(&compiler, &src, &obj, &inc_host, &inc_abi);
        objs.push(obj);
    }

    let lib_path = out_dir.join("libuefi_drivers_host_ffi.a");
    let _ = std::fs::remove_file(&lib_path);
    let mut ar_cmd = Command::new(&ar);
    ar_cmd.arg("crs").arg(&lib_path);
    for obj in &objs {
        ar_cmd.arg(obj);
    }
    let status = ar_cmd
        .status()
        .unwrap_or_else(|e| panic!("failed to invoke archiver {}: {e}", ar.display()));
    if !status.success() {
        panic!("archiver failed (status: {status})");
    }

    println!("cargo:rustc-link-search=native={}", out_dir.display());
    println!("cargo:rustc-link-lib=static=uefi_drivers_host_ffi");
}
