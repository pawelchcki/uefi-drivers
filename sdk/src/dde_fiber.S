/* Cooperative stackful fiber context switch (SysV AMD64 ABI, no SSE). */
.text
.globl dde_fiber_switch
.type dde_fiber_switch, @function
/* void dde_fiber_switch(void **from_sp, void *to_sp)
 * rdi = from_sp, rsi = to_sp
 */
dde_fiber_switch:
    pushq %rbp
    pushq %rbx
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, (%rdi)
    movq %rsi, %rsp
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rbx
    popq %rbp
    ret
.size dde_fiber_switch, .-dde_fiber_switch

.globl dde_fiber_trampoline
.type dde_fiber_trampoline, @function
/* Expects entry fn in r12, arg in r13, exit helper in r14. */
dde_fiber_trampoline:
    movq %r13, %rdi
    call *%r12
    movq %rax, %rdi
    call *%r14
1:  hlt
    jmp 1b
.size dde_fiber_trampoline, .-dde_fiber_trampoline

.section .note.GNU-stack,"",@progbits
