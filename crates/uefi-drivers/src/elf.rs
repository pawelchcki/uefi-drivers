//! Minimal, strict `#![no_std]` ELF64 PIE (`ET_DYN`) loader for LP64 Linux driver modules.

use core::ptr::{self, NonNull};
use uefi::boot::{self, AllocateType, MemoryType};

const PT_LOAD: u32 = 1;
const PT_DYNAMIC: u32 = 2;
const DT_NULL: i64 = 0;
const DT_RELA: i64 = 7;
const DT_RELASZ: i64 = 8;
const DT_RELAENT: i64 = 9;
const R_X86_64_RELATIVE: u32 = 8;
const PAGE_SIZE: usize = 4096;

#[repr(C)]
#[derive(Clone, Copy)]
struct Elf64Ehdr {
    e_ident: [u8; 16],
    e_type: u16,
    e_machine: u16,
    e_version: u32,
    e_entry: u64,
    e_phoff: u64,
    e_shoff: u64,
    e_flags: u32,
    e_ehsize: u16,
    e_phentsize: u16,
    e_phnum: u16,
    e_shentsize: u16,
    e_shnum: u16,
    e_shstrndx: u16,
}

#[repr(C)]
#[derive(Clone, Copy)]
struct Elf64Phdr {
    p_type: u32,
    p_flags: u32,
    p_offset: u64,
    p_vaddr: u64,
    p_paddr: u64,
    p_filesz: u64,
    p_memsz: u64,
    p_align: u64,
}

#[repr(C)]
#[derive(Clone, Copy)]
struct Elf64Dyn {
    d_tag: i64,
    d_val: u64,
}

#[repr(C)]
#[derive(Clone, Copy)]
struct Elf64Rela {
    r_offset: u64,
    r_info: u64,
    r_addend: i64,
}

/// An ELF64 PIE driver module mapped into UEFI `LOADER_CODE` pages.
pub struct LoadedElf {
    base: NonNull<u8>,
    num_pages: usize,
    entry_addr: usize,
}

impl LoadedElf {
    /// Virtual (= physical in UEFI) address of the module's entry point.
    pub fn entry_addr(&self) -> usize {
        self.entry_addr
    }

    /// Parse, map, and relocate a freestanding `x86_64` `ET_DYN` ELF64 module.
    ///
    /// Only `R_X86_64_RELATIVE` relocations are accepted.
    pub fn load(bytes: &[u8]) -> Result<Self, &'static str> {
        if bytes.len() < core::mem::size_of::<Elf64Ehdr>() {
            return Err("elf too small");
        }
        let ehdr = unsafe { ptr::read_unaligned(bytes.as_ptr().cast::<Elf64Ehdr>()) };
        if &ehdr.e_ident[0..4] != b"\x7fELF"
            || ehdr.e_ident[4] != 2 // ELFCLASS64
            || ehdr.e_ident[5] != 1 // ELFDATA2LSB
            || ehdr.e_type != 3 // ET_DYN
            || ehdr.e_machine != 62
        // EM_X86_64
        {
            return Err("unsupported elf header");
        }
        if ehdr.e_phentsize as usize != core::mem::size_of::<Elf64Phdr>() || ehdr.e_phnum == 0 {
            return Err("invalid program header table");
        }
        let ph_off = ehdr.e_phoff as usize;
        let ph_bytes = (ehdr.e_phnum as usize)
            .checked_mul(core::mem::size_of::<Elf64Phdr>())
            .ok_or("phdr overflow")?;
        if ph_off
            .checked_add(ph_bytes)
            .is_none_or(|end| end > bytes.len())
        {
            return Err("phdr out of bounds");
        }

        let mut min_vaddr = u64::MAX;
        let mut max_vaddr = 0u64;
        let mut dyn_vaddr: Option<(u64, u64)> = None;

        for i in 0..ehdr.e_phnum as usize {
            let ph = unsafe {
                ptr::read_unaligned(
                    bytes
                        .as_ptr()
                        .add(ph_off + i * core::mem::size_of::<Elf64Phdr>())
                        .cast::<Elf64Phdr>(),
                )
            };
            if ph.p_type == PT_LOAD {
                if ph.p_filesz > ph.p_memsz {
                    return Err("PT_LOAD filesz > memsz");
                }
                let f_end = ph
                    .p_offset
                    .checked_add(ph.p_filesz)
                    .ok_or("PT_LOAD offset overflow")?;
                if f_end as usize > bytes.len() {
                    return Err("PT_LOAD out of bounds");
                }
                let seg_end = ph
                    .p_vaddr
                    .checked_add(ph.p_memsz)
                    .ok_or("PT_LOAD vaddr overflow")?;
                if ph.p_vaddr < min_vaddr {
                    min_vaddr = ph.p_vaddr;
                }
                if seg_end > max_vaddr {
                    max_vaddr = seg_end;
                }
            } else if ph.p_type == PT_DYNAMIC {
                dyn_vaddr = Some((ph.p_vaddr, ph.p_memsz));
            }
        }

        if min_vaddr >= max_vaddr {
            return Err("no PT_LOAD segments");
        }
        let base_vaddr = min_vaddr & !((PAGE_SIZE as u64) - 1);
        let span = (max_vaddr - base_vaddr) as usize;
        let num_pages = span.div_ceil(PAGE_SIZE);
        let mapped_len = num_pages * PAGE_SIZE;

        let base = boot::allocate_pages(AllocateType::AnyPages, MemoryType::LOADER_CODE, num_pages)
            .map_err(|_| "uefi allocate_pages failed")?;
        unsafe {
            ptr::write_bytes(base.as_ptr(), 0, mapped_len);
        }
        let load_bias = (base.as_ptr() as usize).wrapping_sub(base_vaddr as usize);

        for i in 0..ehdr.e_phnum as usize {
            let ph = unsafe {
                ptr::read_unaligned(
                    bytes
                        .as_ptr()
                        .add(ph_off + i * core::mem::size_of::<Elf64Phdr>())
                        .cast::<Elf64Phdr>(),
                )
            };
            if ph.p_type == PT_LOAD && ph.p_filesz > 0 {
                let dst_off = (ph.p_vaddr - base_vaddr) as usize;
                let src_off = ph.p_offset as usize;
                let len = ph.p_filesz as usize;
                unsafe {
                    ptr::copy_nonoverlapping(
                        bytes.as_ptr().add(src_off),
                        base.as_ptr().add(dst_off),
                        len,
                    );
                }
            }
        }

        if let Some((dvaddr, dmemsz)) = dyn_vaddr {
            let mut rela_vaddr: Option<u64> = None;
            let mut rela_sz: u64 = 0;
            let mut rela_ent: u64 = core::mem::size_of::<Elf64Rela>() as u64;

            let dyn_off = (dvaddr
                .checked_sub(base_vaddr)
                .ok_or("dyn vaddr underflow")?) as usize;
            let count = (dmemsz as usize) / core::mem::size_of::<Elf64Dyn>();
            for i in 0..count {
                let off = dyn_off + i * core::mem::size_of::<Elf64Dyn>();
                if off + core::mem::size_of::<Elf64Dyn>() > mapped_len {
                    unsafe {
                        let _ = boot::free_pages(base, num_pages);
                    }
                    return Err("PT_DYNAMIC out of bounds");
                }
                let d = unsafe { ptr::read_unaligned(base.as_ptr().add(off).cast::<Elf64Dyn>()) };
                match d.d_tag {
                    DT_NULL => break,
                    DT_RELA => rela_vaddr = Some(d.d_val),
                    DT_RELASZ => rela_sz = d.d_val,
                    DT_RELAENT => rela_ent = d.d_val,
                    _ => {}
                }
            }

            if let Some(rvaddr) = rela_vaddr {
                if rela_ent as usize != core::mem::size_of::<Elf64Rela>() {
                    unsafe {
                        let _ = boot::free_pages(base, num_pages);
                    }
                    return Err("unexpected DT_RELAENT");
                }
                let r_off = rvaddr.checked_sub(base_vaddr).ok_or("rela underflow")? as usize;
                let nrel = (rela_sz as usize) / core::mem::size_of::<Elf64Rela>();
                for i in 0..nrel {
                    let ent_off = r_off + i * core::mem::size_of::<Elf64Rela>();
                    if ent_off + core::mem::size_of::<Elf64Rela>() > mapped_len {
                        unsafe {
                            let _ = boot::free_pages(base, num_pages);
                        }
                        return Err("RELA table out of bounds");
                    }
                    let rel = unsafe {
                        ptr::read_unaligned(base.as_ptr().add(ent_off).cast::<Elf64Rela>())
                    };
                    let rtype = (rel.r_info & 0xffff_ffff) as u32;
                    if rtype != R_X86_64_RELATIVE {
                        unsafe {
                            let _ = boot::free_pages(base, num_pages);
                        }
                        return Err("unsupported ELF relocation type");
                    }
                    let target_off =
                        rel.r_offset
                            .checked_sub(base_vaddr)
                            .ok_or("reloc target underflow")? as usize;
                    if target_off + 8 > mapped_len {
                        unsafe {
                            let _ = boot::free_pages(base, num_pages);
                        }
                        return Err("reloc target out of bounds");
                    }
                    let val = (load_bias as isize).wrapping_add(rel.r_addend as isize) as u64;
                    unsafe {
                        ptr::write_unaligned(base.as_ptr().add(target_off).cast::<u64>(), val);
                    }
                }
            }
        }

        if ehdr.e_entry < base_vaddr || ehdr.e_entry >= max_vaddr {
            unsafe {
                let _ = boot::free_pages(base, num_pages);
            }
            return Err("entry point outside PT_LOAD");
        }
        let entry_addr = load_bias.wrapping_add(ehdr.e_entry as usize);
        Ok(Self {
            base,
            num_pages,
            entry_addr,
        })
    }
}

impl Drop for LoadedElf {
    fn drop(&mut self) {
        unsafe {
            let _ = boot::free_pages(self.base, self.num_pages);
        }
    }
}
