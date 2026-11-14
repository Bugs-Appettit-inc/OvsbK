/* x86-64 ISR stubs para OvsbOS Redondo (Fase 3)
 *
 * Vetores 0..31 (exceções da CPU) -> isr_common -> isr_default (Zig)
 * Vetor 0x80 (int 0x80, syscall)  -> isr_syscall_stub -> syscall_dispatch (Zig)
 *
 * Layout do frame visto pelo Zig (a partir de rsp, crescente):
 *   r15, r14, r13, r12, r11, r10, r9, r8, rdi, rsi, rbp, rbx, rdx, rcx, rax, vector
 * Exceções com código de erro da CPU (8, 10..14, 17) usam isr_common_err,
 * que descarta a palavra de erro antes do iretq.
 *
 * O frame de interrupção da CPU (RIP/CS/RFLAGS/[SS/RSP]) fica acima
 * dos registradores salvos e é consumido pelo iretq.
 */
    .text

/* --- stubs por vetor (0..31) --- */
    .macro ISR n
    .globl isr_stub_\n
isr_stub_\n:
    pushq $\n
    jmp isr_common
    .endm

    .macro ISR_ERR n
    .globl isr_stub_\n
isr_stub_\n:
    pushq $\n
    jmp isr_common_err
    .endm

    ISR 0
    ISR 1
    ISR 2
    ISR 3
    ISR 4
    ISR 5
    ISR 6
    ISR 7
    ISR_ERR 8
    ISR 9
    ISR_ERR 10
    ISR_ERR 11
    ISR_ERR 12
    ISR_ERR 13
    ISR_ERR 14
    ISR 15
    ISR 16
    ISR_ERR 17
    ISR 18
    ISR 19
    ISR 20
    ISR 21
    ISR 22
    ISR 23
    ISR 24
    ISR 25
    ISR 26
    ISR 27
    ISR 28
    ISR 29
    ISR 30
    ISR 31

/* --- stub da syscall (vetor 0x80) --- */
    .globl isr_syscall_stub
isr_syscall_stub:
    pushq $0x80
    /* cai em isr_common, que despacha por frame.vector */
    jmp isr_common

/* --- caminho comum: salva regs, chama o handler Zig, restaura, iretq --- */
    .globl isr_common
isr_common:
    pushq %rax
    pushq %rcx
    pushq %rdx
    pushq %rbx
    pushq %rbp
    pushq %rsi
    pushq %rdi
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movq %rsp, %rdi
    cmpl $0x80, 120(%rsp)        /* frame.vector (offset 15*8) */
    je .Lsyscall
    call isr_default
    jmp .Lrestore
.Lsyscall:
    call syscall_dispatch
.Lrestore:
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rdi
    popq %rsi
    popq %rbp
    popq %rbx
    popq %rdx
    popq %rcx
    popq %rax
    addq $8, %rsp                /* descarta frame.vector */
    iretq

/* --- variante p/ exceções com código de erro da CPU --- */
    .globl isr_common_err
isr_common_err:
    pushq %rax
    pushq %rcx
    pushq %rdx
    pushq %rbx
    pushq %rbp
    pushq %rsi
    pushq %rdi
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movq %rsp, %rdi
    call isr_default
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rdi
    popq %rsi
    popq %rbp
    popq %rbx
    popq %rdx
    popq %rcx
    popq %rax
    addq $8, %rsp                /* descarta frame.vector */
    addq $8, %rsp                /* descarta o código de erro da CPU */
    iretq
