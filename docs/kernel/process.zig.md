# Gerenciador de processos (`process.zig`) — PCB, fork, escalonador

**Caminho do Código:** `[src/kernel/process.zig]`
**Linguagem:** Zig 0.17 (freestanding)
**Depende de:** [memory.zig](memory.zig.md) (usa `malloc` para alocar PCB)
**É dependência de:** [main.zig](main.zig.md) (chama `process_init`, `create_process`, `scheduler`)

## 📌 Responsabilidade
- Manter o estado dos processos: `ProcState`, `Regs`, `PCB`.
- Criar processos (fork) via `create_process()`, remover via `remove_process()`.
- Escalonamento round-robin via `scheduler()`, consulta via `find_pid()`, `queue_len()`.

## ⚙️ Detalhes de Implementação
- `ProcState = enum(u8) { RUNNING, READY, ZOMBIE }`.
- `Regs = extern struct` com os 16 registradores gerais + `rip`, `rflags`, segmentos.
- `PCB` com `pid`, `ppid`, `state`, `is_user`, `regs`, `heap`, `next`, `parent`, `children`, `name` (64), `exit_code`, `stack` (4096). `regs.rflags` inicial `0x002` (**IF=0** — ver nota do `IF=0` em `create_user_process`).
- `process_init()`: zera `current_pid`, `next_pid`, `process_list`, `total_processes`.
- `create_process()`: aloca PCB via `memory.malloc`, inicializa com `PCB.init`, anexa à `process_list`; `regs.rsp` no topo da stack alinhado a 16.
- **`create_user_process(entry, name)` (Fase 3):** como `create_process`, mas marca `is_user=true` e monta na stack do PCB o frame de `iretq` (`RIP=entry, CS=0x1B, RFLAGS=0x002 (IF=0), RSP, SS=0x23`); `enter_userland(pcb)` (asm em [context_switch.S](context_switch.S.md)) faz o `iretq`.
  - **Por que `IF=0` no frame:** com `IF=1`, IRQs de hardware pendentes (PIT/RTC do SeaBIOS/GRUB) disparam no Ring 3 e a entrega cai em gates 32+ zerados → `#DF` intermitente (provado: 10/10 estável com `IF=0`). O `int 0x80` não precisa de IF. IRQ de verdade chega na Fase 4 (PIC/PIT).
- `scheduler()`: round-robin — troca `current_pid` para o próximo `RUNNING` (zumbis são pulados) e chama `context_switch`.
- `remove_process()` (com guard contra `next==null`), `find_pid()`, `queue_len()`.
- `process_list`, `next_pid`, `current_pid` (pub), `total_processes` em `.bss`.

## 🔗 Interligações
- **Conexão com Kernel:** usado por `main.zig` (via `process.*`) e aloca PCB com `memory.*`; `syscall.zig` usa `current_pid`/`find_pid`/`scheduler` para o `exit`.
- **Conexão com Userland:** `create_user_process` + `enter_userland` (vetor 0x80 em [idt.zig](idt.zig.md), stack de IRQ em [tss.zig](tss.zig.md)).
- **Linkagem:** compilado DENTRO de `main.o` (objeto único do Zig) — ver [main.zig](main.zig.md).

## 💡 Notas e Débitos Técnicos
- `create_process` e `scheduler` não são preemptivos (sem timer ainda — Fase 4).
- O vazamento de pilha do switch cooperativo da Fase 2 foi **corrigido** (retorno real do `context_switch` — ver [context_switch.S](context_switch.S.md)).
