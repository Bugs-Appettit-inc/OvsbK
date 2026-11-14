# ISR entry — Stubs de interrupção em Assembly

**Caminho do Código:** `[src/kernel/isr_entry.S]`
**Linguagem:** GAS (GNU Assembly, via `gcc -c`)
**Depende de:** [idt.zig](idt.zig.md) (aponta os gates para cá), [syscall.zig](syscall.zig.md) (`syscall_dispatch`, `isr_default`)
**É dependência de:** [idt.zig](idt.zig.md), [main.zig](main.zig.md)

## 📌 Responsabilidade
- Ser a porta de entrada de todas as interrupções/exceções: salvar registradores, chamar o handler Zig e retornar com `iretq`.

## ⚙️ Detalhes de Implementação
- Macros `ISR n` (vetor sem código de erro) e `ISR_ERR n` (vetor com código de erro da CPU: 8, 10–14, 17) geram `isr_stub_0..31`; cada stub empurra o nº do vetor e salta para o caminho comum.
- `isr_syscall_stub`: empurra `0x80` e cai no caminho comum (que despacha por `frame.vector == 0x80`).
- Caminho comum: salva `rax,rcx,rdx,rbx,rbp,rsi,rdi,r8-r15`, passa `rsp` em `rdi` para `syscall_dispatch` (0x80) ou `isr_default` (demais) — ou `isr_common_err` (que descarta também o código de erro da CPU antes do `iretq`).
- **Layout do frame** (a partir do `rsp`, crescente): `r15,r14,r13,r12,r11,r10,r9,r8,rdi,rsi,rbp,rbx,rdx,rcx,rax,vector` — espelhado em `syscall.Frame`. A CPU empurra (acima) `RIP/CS/RFLAGS/[SS/RSP]`, consumidos pelo `iretq`.
- `isr_default` loga `EXC vec=N` e para em `hlt` (exceção não tratada = halt, sem triple-fault em loop).

## 🔗 Interligações
- **Conexão com Kernel:** [idt.zig](idt.zig.md) registra os endereços dos stubs nos gates; [syscall.zig](syscall.zig.md) recebe o frame.
- **Conexão com Boot:** roda em Ring 0 com a stack da [TSS](tss.zig.md) quando a interrupção vem do Ring 3.
- **Linkagem:** `gcc -c` no Makefile (`isr_entry.o`).

## 💡 Notas e Débitos Técnicos
- Sem suporte a vetores 32+ (IRQ de hardware) — chega na Fase 4 (PIC/PIT).
- Sem IST por vetor (byte IST=0 em todos os gates).
