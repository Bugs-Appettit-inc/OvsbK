/* x86-64 context switch para OvsbOS Redondo (Fase 2, corrigido na Fase 3)
 *
 * Chamada System V AMD64 (via `call`, a partir de process.scheduler):
 *   rdi = PCB do processo ATUAL (ponteiro para o campo `regs`)
 *   rsi = PCB do próximo processo (ponteiro para o campo `regs`)
 *
 * Semântica de RETORNO (corrige o vazamento de pilha da Fase 2):
 *   - Salva `rip` = endereço de retorno do `call` (em [rsp]) e
 *     `rsp` = rsp+8 (acima do slot de retorno) no PCB atual.
 *   - Restaura o próximo PCB e faz push do `rip` salvo + `ret`:
 *     o processo próximo "retorna" do context_switch para o epílogo
 *     do scheduler, exatamente como se o `call` tivesse voltado.
 *   - Processos recém-criados têm `rip`=entrada e `rsp`=topo: o
 *     push+ret entra na thread com rsp=topo (igual ao `jmp` antigo
 *     na primeira vez), mas sem vazar pilha nos ciclos seguintes.
 *   - Antes: `jmp *rip` com `rip` sempre = entrada da thread e
 *     `rsp` salvo no meio do loop → cada ciclo empilhava um novo
 *     prólogo sobre o rsp salvo (~72B/ciclo) até estourar (#DF).
 *
 * Offsets (extern struct Regs):
 *   rax 0, rbx 8, rcx 16, rdx 24, rdi 32, rsi 40, rbp 48, rsp 56,
 *   r8 64, r9 72, r10 80, r11 88, r12 96, r13 104, r14 112, r15 120,
 *   rip 128, rflags 136, cs 144, ss 152, ds 160, es 168, fs 176, gs 184
 */
    .text
    .globl  context_switch

context_switch:
    /* Salva o rbx REAL do chamador antes de usa-lo como base do
     * proximo PCB (rbx e callee-saved: o scheduler/thread contam
     * com ele preservado — sem isso, o `i` da thread virava um
     * ponteiro de heap apos o primeiro switch). */
    movq    %rbx, 8(%rdi)
    /* Salva ptr do proximo PCB em rbx (preservado ate o fim) */
    movq    %rsi, %rbx

    /* --- Salva estado atual no PCB cur (rdi) --- */
    movq    %rax, 0(%rdi)
    movq    %rcx, 16(%rdi)
    movq    %rdx, 24(%rdi)
    movq    %rdi, 32(%rdi)
    movq    %rsi, 40(%rdi)
    movq    %rbp, 48(%rdi)
    movq    (%rsp), %rax       /* endereco de retorno do `call` */
    movq    %rax, 128(%rdi)    /* cur.rip = ponto de retomada */
    leaq    8(%rsp), %rax
    movq    %rax, 56(%rdi)     /* cur.rsp (acima do slot de retorno) */
    movq    %r8, 64(%rdi)
    movq    %r9, 72(%rdi)
    movq    %r10, 80(%rdi)
    movq    %r11, 88(%rdi)
    movq    %r12, 96(%rdi)
    movq    %r13, 104(%rdi)
    movq    %r14, 112(%rdi)
    movq    %r15, 120(%rdi)
    pushfq
    popq    136(%rdi)

    /* --- Restaura estado do proximo PCB (rbx = ptr regs) --- */
    /* Carrega rip/rsp em r10/r11 (registradores temporários, não restaurados
     * do PCB para preservar os valores carregados) */
    movq    128(%rbx), %r10     /* rip */
    movq    56(%rbx), %r11      /* rsp */

    /* Restaura registros (r10/r11/rbx preservados) */
    movq    0(%rbx), %rax
    movq    16(%rbx), %rcx
    movq    24(%rbx), %rdx
    movq    32(%rbx), %rdi
    movq    40(%rbx), %rsi
    movq    48(%rbx), %rbp
    movq    64(%rbx), %r8
    movq    72(%rbx), %r9
    /* r10 at 80: SKIP (holds rip) */
    /* r11 at 88: SKIP (holds rsp) */
    /* Restaura rflags via pushq/popfq (usa r15 como temporário:
     * ANTES de restaurar r12-r15, senao clobbera o r15 salvo).
     * Limpa o bit IF (0x200): sem suporte a IRQ ate a Fase 4, IF=1
     * entregaria IRQs de hardware pendentes em gates 32+ zerados. */
    movq    136(%rbx), %r15
    andq    $0xfffffffffffffbff, %r15
    pushq   %r15
    popfq

    movq    96(%rbx), %r12
    movq    104(%rbx), %r13
    movq    112(%rbx), %r14
    movq    120(%rbx), %r15

    /* Restaura rbx do proximo processo */
    movq    8(%rbx), %rbx

    /* Troca stack e "retorna" do context_switch no proximo processo:
     * push do rip salvo + ret => rsp final = rsp salvo (como se o
     * `call` tivesse voltado normalmente). */
    movq    %r11, %rsp
    pushq   %r10
    ret

/* --- Entrada no Ring 3 (Fase 3) ---
 * enter_userland(regs: *Regs) — regs.rsp aponta para um frame de
 * iretq já montado por process.create_user_process():
 *   [rsp+0]=RIP  [rsp+8]=CS(0x1B)  [rsp+16]=RFLAGS  [rsp+24]=RSP  [rsp+32]=SS(0x23)
 * O iretq derruba o privilégio (CPL 3) e carrega SS:RSP do frame.
 * Nunca retorna.
 */
    .globl  enter_userland_asm
enter_userland_asm:
    movq    56(%rdi), %rsp      /* rsp = regs.rsp (frame de iretq) */
    iretq
