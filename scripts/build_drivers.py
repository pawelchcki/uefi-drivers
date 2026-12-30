#!/usr/bin/env python3
"""Declarative parallel builder and R_X86_64_RELATIVE purity auditor for uefi-drivers (.udrv)."""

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
import time


REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_MANIFEST = REPO_ROOT / "sdk" / "drivers.json"
SDK_DIR = REPO_ROOT / "sdk"
ABI_DIR = REPO_ROOT / "abi"

BASE_CFLAGS = [
    "-std=gnu11",
    "-O2",
    "-ffreestanding",
    "-fPIC",
    "-fno-plt",
    "-fvisibility=hidden",
    "-mno-red-zone",
    "-mno-mmx",
    "-mno-sse",
    "-mno-sse2",
    "-fno-stack-protector",
    "-fno-builtin",
    "-fno-asynchronous-unwind-tables",
    "-fno-unwind-tables",
    "-Wno-unused-parameter",
    "-Wno-sign-compare",
    "-Wno-missing-field-initializers",
    "-Wno-pointer-arith",
    "-Wno-unused-function",
    "-Wno-switch",
    "-D__KERNEL__",
]

GCC_EXTRA_CFLAGS = [
    "-Wno-discarded-qualifiers",
    "-Wno-pointer-sign",
    "-Wno-address-of-packed-member",
]

CLANG_EXTRA_CFLAGS = [
    "-Wno-incompatible-pointer-types-discards-qualifiers",
    "-Wno-pointer-sign",
    "-Wno-address-of-packed-member",
    "-Wno-initializer-overrides",
    "-Wno-gnu-variable-sized-type-not-at-end",
]

LDFLAGS = [
    "-nostdlib",
    "-Wl,-shared",
    "-Wl,-Bsymbolic",
    "-Wl,--no-undefined",
    "-Wl,-z,max-page-size=4096",
    "-Wl,-e,dde_module_entry",
    "-Wl,--export-dynamic-symbol=dde_module_entry",
]


@dataclass
class BuildResult:
    name: str
    category: str
    license: str
    pci_ids: str
    description: str
    ok: bool
    size_bytes: int
    reloc_total: int
    reloc_relative: int
    bad_relocs: list
    elapsed_s: float
    error: str = ""
    out_path: str = ""


def detect_clang(cc: str) -> bool:
    proc = subprocess.run([cc, "--version"], capture_output=True, text=True)
    return "clang" in (proc.stdout + proc.stderr).lower()


def stage_upstream_headers(manifest: dict, linux_src: pathlib.Path, out_dir: pathlib.Path) -> None:
    hdr_dir = out_dir / "upstream_hdrs"
    hdr_dir.mkdir(parents=True, exist_ok=True)
    for rel in manifest["upstream_spec_headers"]:
        src = linux_src / rel
        if not src.is_file():
            raise FileNotFoundError(f"Missing upstream Linux header: {src}")
        shutil.copyfile(src, hdr_dir / src.name)
    virtio_linux_dir = hdr_dir / "linux"
    virtio_linux_dir.mkdir(parents=True, exist_ok=True)
    for rel in manifest.get("upstream_virtio_linux_headers", []):
        src = linux_src / rel
        if not src.is_file():
            raise FileNotFoundError(f"Missing upstream Linux virtio header: {src}")
        shutil.copyfile(src, virtio_linux_dir / src.name)
    for rel in manifest.get("upstream_fs_linux_headers", []):
        src = linux_src / rel
        if not src.is_file():
            raise FileNotFoundError(f"Missing upstream Linux fs header: {src}")
        shutil.copyfile(src, virtio_linux_dir / src.name)
    virtio_uapi_dir = hdr_dir / "uapi" / "linux"
    virtio_uapi_dir.mkdir(parents=True, exist_ok=True)
    for rel in manifest.get("upstream_virtio_uapi_headers", []):
        src = linux_src / rel
        if not src.is_file():
            raise FileNotFoundError(f"Missing upstream Linux uapi virtio header: {src}")
        shutil.copyfile(src, virtio_uapi_dir / src.name)
    for rel in manifest.get("upstream_fs_uapi_headers", []):
        src = linux_src / rel
        if not src.is_file():
            raise FileNotFoundError(f"Missing upstream Linux uapi fs header: {src}")
        shutil.copyfile(src, virtio_uapi_dir / src.name)


def audit_relocations(readelf: str, udrv_path: pathlib.Path) -> tuple[int, int, list[str]]:
    proc = subprocess.run([readelf, "-r", str(udrv_path)], capture_output=True, text=True, check=True)
    relocs = []
    for line in proc.stdout.splitlines():
        if "R_X86_64_" in line:
            parts = line.split()
            if len(parts) >= 3:
                relocs.append(parts[2])
    relative = sum(1 for r in relocs if r == "R_X86_64_RELATIVE")
    bad = sorted(set(r for r in relocs if r != "R_X86_64_RELATIVE"))
    return len(relocs), relative, bad


def build_driver(
    drv: dict,
    manifest: dict,
    linux_src: pathlib.Path,
    out_dir: pathlib.Path,
    cc: str,
    is_clang: bool,
    readelf: str,
) -> BuildResult:
    t0 = time.monotonic()
    name = drv["name"]
    out_path = out_dir / f"{name}.udrv"

    cflags = list(BASE_CFLAGS)
    cflags.extend(CLANG_EXTRA_CFLAGS if is_clang else GCC_EXTRA_CFLAGS)
    cflags.extend([
        f"-I{SDK_DIR / 'include'}",
        f"-I{ABI_DIR}",
        f"-I{out_dir}",
        f'-DKBUILD_MODNAME="{name}"',
    ])
    for inc in drv.get("include_dirs", []):
        cflags.append(f"-I{linux_src / inc}")
    for flag in drv.get("extra_cflags", []):
        if is_clang and flag == "-Wno-override-init":
            cflags.append("-Wno-initializer-overrides")
        else:
            cflags.append(flag)

    sources = [str(SDK_DIR / s) for s in manifest["core_sources"]]
    if drv.get("is_wifi"):
        sources.extend(str(SDK_DIR / s) for s in manifest["wifi_core_sources"])
    if drv.get("is_fs"):
        cflags.extend(["-DDDE_VFS_MODULE", "-fshort-wchar"])
        sources.extend(str(SDK_DIR / s) for s in manifest.get("fs_core_sources", []))
    sources.extend(str(SDK_DIR / s) for s in drv.get("stubs", []))
    sources.extend(str(linux_src / s) for s in drv.get("linux_sources", []))

    cmd = [cc] + cflags + sources + LDFLAGS + ["-o", str(out_path)]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    elapsed = time.monotonic() - t0
    if proc.returncode != 0:
        err_lines = [l for l in proc.stderr.splitlines() if "error:" in l or "undefined reference" in l]
        snippet = "\n".join(err_lines[:20]) if err_lines else proc.stderr[-1500:]
        return BuildResult(
            name=name,
            category=drv["category"],
            license=drv["license"],
            pci_ids=drv["pci_ids"],
            description=drv["description"],
            ok=False,
            size_bytes=0,
            reloc_total=0,
            reloc_relative=0,
            bad_relocs=[],
            elapsed_s=elapsed,
            error=snippet,
            out_path=str(out_path),
        )

    total_r, rel_r, bad = audit_relocations(readelf, out_path)
    sz = out_path.stat().st_size
    ok = len(bad) == 0
    err = "" if ok else f"Non-RELATIVE relocations found: {', '.join(bad)}"
    return BuildResult(
        name=name,
        category=drv["category"],
        license=drv["license"],
        pci_ids=drv["pci_ids"],
        description=drv["description"],
        ok=ok,
        size_bytes=sz,
        reloc_total=total_r,
        reloc_relative=rel_r,
        bad_relocs=bad,
        elapsed_s=elapsed,
        error=err,
        out_path=str(out_path),
    )


def format_markdown_report(results: list[BuildResult], cc: str, linux_version: str) -> str:
    passed = sum(1 for r in results if r.ok)
    lines = [
        f"### UEFI Driver Build Matrix (`{cc}`, Linux `{linux_version}`)",
        "",
        f"**Result:** {passed}/{len(results)} drivers built with 100% pure `R_X86_64_RELATIVE` relocations.",
        "",
        "| Driver | Category | License | PCI IDs | Size | Relocations | Status |",
        "|--------|----------|---------|---------|-----:|------------:|--------|",
    ]
    for r in results:
        size_str = f"{r.size_bytes / 1024:.1f} KiB" if r.size_bytes else "-"
        rel_str = (
            f"{r.reloc_relative}/{r.reloc_total} `R_X86_64_RELATIVE`"
            if r.ok
            else f"{r.reloc_relative}/{r.reloc_total} (bad: {','.join(r.bad_relocs)})"
            if r.bad_relocs
            else "build error"
        )
        status = "PASS" if r.ok else "FAIL"
        lines.append(
            f"| `{r.name}.udrv` | {r.category} | {r.license} | {r.pci_ids} | {size_str} | {rel_str} | {status} |"
        )
    return "\n".join(lines) + "\n"


def scan_linux_tree(linux_src: pathlib.Path, manifest: dict) -> str:
    enabled = {d["name"] for d in manifest["drivers"]}
    pci_re = re.compile(r"MODULE_DEVICE_TABLE\s*\(\s*pci\s*,|pci_register_driver|module_pci_driver")

    sections = [("wifi", linux_src / "drivers/net/wireless"), ("ethernet", linux_src / "drivers/net/ethernet")]
    lines = [
        "### Upstream Linux PCI Network Driver Coverage Scan",
        "",
    ]
    for cat, base in sections:
        if not base.is_dir():
            continue
        found = {}
        for cfile in sorted(base.rglob("*.c")):
            txt = cfile.read_text(errors="ignore")
            if not pci_re.search(txt):
                continue
            rel = cfile.relative_to(base)
            # Group by parent directory or leaf driver stem
            stem = cfile.stem
            key = str(rel.parent) if stem in ("pci", "main", "drv") else f"{rel.parent}/{stem}"
            found[key] = str(rel)
        enabled_cat = sorted(d["name"] for d in manifest["drivers"] if d["category"] == cat and d["name"] != "sim80211")
        lines.append(f"- **{cat.upper()}**: {len(enabled_cat)} enabled in `sdk/drivers.json` vs {len(found)} PCI driver source files found in `drivers/net/{'wireless' if cat == 'wifi' else 'ethernet'}`")
        lines.append(f"  - Enabled: {', '.join(f'`{n}`' for n in enabled_cat)}")
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="Build & audit freestanding uefi-drivers .udrv modules")
    ap.add_argument("--manifest", type=pathlib.Path, default=DEFAULT_MANIFEST, help="Path to drivers.json")
    ap.add_argument("--linux-src", type=pathlib.Path, help="Path to upstream Linux 6.18.x source tree")
    ap.add_argument("--out", type=pathlib.Path, default=SDK_DIR / "build", help="Output directory for .udrv modules")
    ap.add_argument("--cc", default=os.environ.get("CC", "gcc"), help="C compiler (gcc or clang)")
    ap.add_argument("--readelf", default=os.environ.get("READELF", "readelf"), help="readelf binary")
    ap.add_argument("--driver", action="append", default=[], help="Driver name(s) to build (repeatable or comma-separated)")
    ap.add_argument("--category", choices=["wifi", "ethernet", "filesystem"], help="Build all drivers in a category")
    ap.add_argument("--all", action="store_true", help="Build all drivers in manifest")
    ap.add_argument("--jobs", "-j", type=int, default=os.cpu_count() or 4, help="Parallel build jobs")
    ap.add_argument("--report", type=pathlib.Path, help="Write Markdown compatibility matrix report to path")
    ap.add_argument("--scan-linux-tree", action="store_true", help="Scan LINUX_SRC PCI drivers vs sdk/drivers.json")
    ap.add_argument("--list", action="store_true", help="List available drivers in manifest and exit")
    args = ap.parse_args()

    manifest = json.loads(args.manifest.read_text())
    drivers = manifest["drivers"]

    if args.list:
        for d in drivers:
            print(f"{d['name']:16s} {d['category']:8s} {d['license']:24s} {d['description']}")
        return 0

    if not args.linux_src or not (args.linux_src / "drivers/net").is_dir():
        ap.error("--linux-src must point to a valid Linux 6.18.x source tree")

    if args.scan_linux_tree:
        scan_md = scan_linux_tree(args.linux_src, manifest)
        print(scan_md)
        if not (args.all or args.driver or args.category):
            return 0

    selected = []
    if args.all or (not args.driver and not args.category):
        selected = list(drivers)
    else:
        wanted = set()
        for item in args.driver:
            for part in item.split(","):
                if part.strip():
                    wanted.add(part.strip())
        by_name = {d["name"]: d for d in drivers}
        unknown = wanted - set(by_name)
        if unknown:
            ap.error(f"Unknown driver(s): {', '.join(sorted(unknown))}")
        for d in drivers:
            if d["name"] in wanted or (args.category and d["category"] == args.category):
                selected.append(d)

    args.out.mkdir(parents=True, exist_ok=True)
    stage_upstream_headers(manifest, args.linux_src, args.out)
    is_clang = detect_clang(args.cc)
    cc_label = "clang" if is_clang else "gcc"

    print(
        f"Building {len(selected)} driver(s) with {args.cc} ({cc_label}) using {args.jobs} job(s) -> {args.out}",
        flush=True,
    )
    t_start = time.monotonic()
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        results = list(
            pool.map(
                lambda d: build_driver(d, manifest, args.linux_src, args.out, args.cc, is_clang, args.readelf),
                selected,
            )
        )
    total_time = time.monotonic() - t_start

    failed = []
    for r in results:
        if r.ok:
            print(
                f"  OK   {r.name:16s} {r.size_bytes:9d} B  {r.reloc_relative:4d}/{r.reloc_total:<4d} R_X86_64_RELATIVE  ({r.elapsed_s:.2f}s)",
                flush=True,
            )
        else:
            failed.append(r)
            print(f"  FAIL {r.name:16s} ({r.elapsed_s:.2f}s)\n{r.error}", flush=True)

    report_md = format_markdown_report(results, args.cc, manifest.get("linux_version", "6.18.x"))
    if args.scan_linux_tree:
        report_md += "\n" + scan_linux_tree(args.linux_src, manifest)

    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(report_md)
        print(f"Wrote Markdown matrix report to {args.report}", flush=True)

    print(
        f"\nSummary: {len(results) - len(failed)}/{len(results)} passed in {total_time:.2f}s.",
        flush=True,
    )
    return 0 if not failed else 1


if __name__ == "__main__":
    raise SystemExit(main())
