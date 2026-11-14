# Userland de teste — processo Ring 3 em Assembly

**Caminho do Código:** `[src/kernel/userland_test.S]`
**Linguagem:** GAS (GNU Assembly, via `gcc -c`)
**Depende de:** [syscall.zig](syscall.zig.md) (ABI `int 0x80`), [process.zig](process.zig.md) (`create_user_process`)
**É dependência de:** [main.zig](main.zig.md) (cria o processo com esta entrada)

## 📌 Responsabilidade
- Provar ponta a ponta o caminho Ring 3 + syscalls: `write(1,"ring3 ok\n")` e `exit(42)` via `int $0x80`, sem libc (ABI crua).

## ⚙️ Detalhes de Implementação
- `userland_test_entry`: 
  1. `rax=2, rdi=1, rsi=&user_msg, rdx=9; int $0x80` → `write` (vai para a serial via `do_write`);
  2. `rax=1, rdi=42; int $0x80` → `exit(42)` (o scheduler troca para o próximo RUNNING; nunca retorna);
  3. `hlt` inalcançável (se alcançado, #GP no CPL3 — sinal de regressão).
- `user_msg` em `.rodata` (`"ring3 ok\n"`).
- O código roda em CPL 3 sobre a identidade mapeada como **user** ([boot.asm](../boot/boot.asm.md), flags `0x87`); a stack é a stack do próprio PCB ([process.zig](process.zig.md)).

## 🔗 Interligações
- **Conexão com Kernel:** [syscall.zig](syscall.zig.md) (`SYS_WRITE=2`, `SYS_EXIT=1`); [idt.zig](idt.zig.md) (vetor 0x80, DPL=3); [tss.zig](tss.zig.md) (RSP0 para o stack switch).
- **Conexão com Userland:** é o primeiro "programa" do userland — prova mínima antes de shell/compositor (Fase 5).
- **Linkagem:** `gcc -c` no Makefile (`userland_test.o`).

## 💡 Notas e Débitos Técnicos
- Marcadores de verificação no boot: `SC2 ring3 ok` (write) e `SC1 exit pid=3 code=42 found` (exit), seguidos das threads `C2/I1` do kernel retomando.
- Sem ELF loader ainda: o binário userland está embutido no kernel (Fase 5+ deve carregar ELF do disco).
