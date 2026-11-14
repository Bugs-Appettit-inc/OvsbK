/* x86-64 userland de teste (Fase 3) — roda em CPL 3.
 *
 * Prova ponta a ponta do Ring 3 + syscalls:
 *   write(1, "ring3 ok\n", 9)  -> serial deve mostrar a linha
 *   exit(42)                  -> kernel loga "exit pid=... code=42" e
 *                                o scheduler volta às threads do kernel.
 *
 * Sem libc de propósito: só o ABI int 0x80 (rax=número, rdi/rsi/rdx=args).
 */
    .text
    .globl userland_test_entry
userland_test_entry:
    /* write(fd=1, buf, count) */
    movq $2, %rax
    movq $1, %rdi
    leaq user_msg(%rip), %rsi
    movq $9, %rdx
    int $0x80

    /* exit(42) */
    movq $1, %rax
    movq $42, %rdi
    int $0x80

    /* não deve chegar aqui (exit nunca retorna) */
    hlt

    .section .rodata
user_msg:
    .ascii "ring3 ok\n"
