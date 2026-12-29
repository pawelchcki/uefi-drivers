/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Self-relocating UEFI x86_64 CRT0 (zero GNU-EFI).
 *
 * OVMF enters _start in MS x64 ABI (rcx=ImageHandle, rdx=SystemTable, rsp%16==8).
 * We preserve MS callee-saved registers, zero .bss, invoke _relocate(ImageBase, _DYNAMIC)
 * in SysV ABI to apply R_X86_64_RELATIVE relocations, then call efi_main in MS ABI.
 */
.text
.align 4
.globl _start
.type _start, @function
_start:
    /* Save MS x64 callee-saved registers we clobber (4 pushes + 8B -> rsp%16 == 0). */
    pushq %rdi
    pushq %rsi
    pushq %r12
    pushq %r13
    subq  $8, %rsp

    movq  %rcx, %r12        /* ImageHandle */
    movq  %rdx, %r13        /* SystemTable */

    /* Zero BSS region [_bss, _bss_end). */
    leaq  _bss(%rip), %rdi
    leaq  _bss_end(%rip), %rcx
    subq  %rdi, %rcx
    jbe   .Lbss_done
    xorl  %eax, %eax
    rep stosb
.Lbss_done:

    /* Apply self-relocations: _relocate(ImageBase, &_DYNAMIC) in SysV ABI. */
    leaq  ImageBase(%rip), %rdi
    leaq  _DYNAMIC(%rip), %rsi
    call  _relocate
    testq %rax, %rax
    jnz   .Lexit

    /* Call EFI_STATUS EFIAPI efi_main(EFI_HANDLE, EFI_SYSTEM_TABLE *) in MS ABI. */
    subq  $32, %rsp         /* 32-byte MS x64 shadow space; rsp remains 16-byte aligned */
    movq  %r12, %rcx
    movq  %r13, %rdx
    call  efi_main
    addq  $32, %rsp

.Lexit:
    addq  $8, %rsp
    popq  %r13
    popq  %r12
    popq  %rsi
    popq  %rdi
    ret
.size _start, . - _start

/* Dummy PE32+ base relocation section so OVMF accepts the image as relocatable. */
.section .reloc, "a"
.align 4
.Ldummy_reloc:
    .long 0     /* Page RVA */
    .long 12    /* Block Size (header 8B + two 2B absolute entries) */
    .word 0     /* IMAGE_REL_BASED_ABSOLUTE */
    .word 0     /* IMAGE_REL_BASED_ABSOLUTE (padding) */

.section .note.GNU-stack,"",@progbits
