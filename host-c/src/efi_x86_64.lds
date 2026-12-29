/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Linker script for self-relocating UEFI x86_64 PE32+ applications built
 * with plain GCC + ld + objcopy (zero GNU-EFI).
 */
OUTPUT_FORMAT("elf64-x86-64", "elf64-x86-64", "elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)
ENTRY(_start)

SECTIONS
{
    . = 0;
    ImageBase = .;

    .hash : { *(.hash) *(.gnu.hash) }
    . = ALIGN(4096);

    .text :
    {
        _text = .;
        *(.text.head)
        *(.text)
        *(.text.*)
        *(.gnu.linkonce.t.*)
        . = ALIGN(16);
    }
    _etext = .;

    . = ALIGN(4096);
    .rodata :
    {
        *(.rodata)
        *(.rodata.*)
        *(.srodata)
        *(.srodata.*)
        . = ALIGN(16);
    }

    . = ALIGN(4096);
    .reloc :
    {
        *(.reloc)
    }

    . = ALIGN(4096);
    .data :
    {
        _data = .;
        *(.got.plt)
        *(.got)
        *(.data.rel.ro)
        *(.data.rel.ro.*)
        *(.data.rel)
        *(.data.rel.*)
        *(.data)
        *(.data.*)
        *(.sdata)
        *(.sdata.*)
        . = ALIGN(16);
        _bss = .;
        *(.sbss)
        *(.sbss.*)
        *(.scommon)
        *(.dynbss)
        *(.bss)
        *(.bss.*)
        *(COMMON)
        . = ALIGN(16);
        _bss_end = .;
        /* Ensure section raw data covers BSS in PE conversion */
        BYTE(0)
    }

    . = ALIGN(4096);
    .dynamic : { *(.dynamic) }

    . = ALIGN(4096);
    .rela :
    {
        *(.rela.init_array)
        *(.rela.data*)
        *(.rela.got)
        *(.rela.stab)
        *(.rela.dyn)
    }
    _edata = .;

    . = ALIGN(4096);
    .dynsym : { *(.dynsym) }
    . = ALIGN(4096);
    .dynstr : { *(.dynstr) }

    /DISCARD/ :
    {
        *(.rela.reloc)
        *(.eh_frame)
        *(.eh_frame_hdr)
        *(.note.GNU-stack)
        *(.note.*)
        *(.comment)
    }
}
