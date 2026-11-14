# Context switch + entrada no Ring 3 (Assembly)

**Caminho do Código:** `[src/kernel/context_switch.S]`
**Linguagem:** GAS (GNU Assembly, via `gcc -c`)
**Depende de:** [process.zig](process.zig.md) (`Regs`, PCB)
**É dependência de:** [process.zig](process.zig.md) (`scheduler`, `enter_userland`), [main.zig](main.zig.md)

## 📌 Responsabilidade
- Trocar o contexto entre processos do kernel (salvar/restaurar `Regs` e saltar).
- Entrar no Ring 3 via `iretq` (primeira entrada de um processo userland).

## ⚙️ Detalhes de Implementação
- `context_switch(cur, next)`: `rdi=regs` atual, `rsi=regs` próximo (System V). Salva `rip` = endereço de retorno do `call` (em `[rsp]`) e `rsp` = `rsp+8` no PCB atual; restaura o próximo PCB e faz **push do `rip` salvo + `ret`** — o processo próximo "retorna" do `context_switch` para o epílogo do `scheduler`, como se o `call` tivesse voltado. Processos recém-criados têm `rip`=entrada e `rsp`=topo (o push+ret entra na thread com `rsp`=topo, igual ao `jmp` antigo na primeira vez).
  - Semântica de retorno (Fase 3): o `scheduler()` retorna normalmente para a thread chamadora; cada ciclo volta à mesma profundidade de pilha (**sem vazamento**). A versão da Fase 2 fazia `jmp *rip` com `rip` fixo na entrada da thread → vazava ~um frame por ciclo até `#DF` após dezenas de ciclos `I1/C2`.
  - Correções da Fase 2 (ver skill wayland-compositor-kernel-debug): não clobberar `rsi` antes de ler todos os campos do próximo PCB; `rsp` alinhado a 16; `current_pid` atualizado antes do switch (em [process.zig](process.zig.md)).
  - `rbx` (callee-saved) é salvo **antes** de ser usado como base do próximo PCB — sem isso, valores da thread guardados em `rbx` viravam ponteiros de heap após o 1º switch. O restore de `rflags` (pushfq/popfq) usa `r15` como temporário **antes** de restaurar `r12-r15`, senão clobbera o `r15` salvo.
  - O restore de `rflags` **limpa o bit IF** (`andq $~0x200`): sem suporte a IRQ até a Fase 4, `IF=1` entregaria IRQs de hardware pendentes em gates 32+ zerados → `#DF` intermitente no meio do switch.
- `enter_userland_asm(regs)`: `rsp = regs.rsp` (frame de `iretq` montado por `create_user_process`: `[RIP][CS 0x1B][RFLAGS 0x002 (IF=0)][RSP][SS 0x23]`); `iretq` derruba para CPL 3. Nunca retorna.

## 🔗 Interligações
- **Conexão com Kernel:** [process.zig](process.zig.md) (`Regs` deve casar byte a byte com os offsets acima); [tss.zig](tss.zig.md) fornece a stack de IRQ para os `int 0x80` do userland.
- **Linkagem:** `gcc -c` no Makefile (`context_switch.o`).

## 💡 Notas e Débitos Técnicos
- O `scheduler()` agora **retorna** para a thread chamadora (semântica de retorno do `context_switch`); o vazamento de pilha da Fase 2 foi corrigido.
- Sem pré-empresa (sem timer ainda — Fase 4).
