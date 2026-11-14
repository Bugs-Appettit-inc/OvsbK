# IDT — Tabela de descritores de interrupção

**Caminho do Código:** `[src/kernel/idt.zig]`
**Linguagem:** Zig 0.17 (freestanding)
**Depende de:** [isr_entry.S](isr_entry.S.md) (stubs de entrada)
**É dependência de:** [main.zig](main.zig.md) (chama `idt.init`), [syscall.zig](syscall.zig.md) (vetor 0x80)

## 📌 Responsabilidade
- Preencher a IDT de 256 entradas de 16 bytes: vetores 0..31 (exceções da CPU) → stubs default; vetor **0x80** (`int 0x80`) → stub da syscall com **DPL=3**.
- Carregar a IDT com `lidt`.

## ⚙️ Detalhes de Implementação
- `IdtEntry` (extern): `offset_low: u16 | selector: u16 | ist: u8 | flags: u8 | offset_mid: u16 | offset_high: u32 | reserved: u32` (**16 bytes** — `offset_low: u32` quebra o gate).
- `make_entry(handler, dpl)`: `flags = 0x80 (present) | dpl<<5 | 0x0F (trap gate 64-bit)`, seletor `0x08` (code64 ring0).
- Vetor 0x80: `make_entry(isr_syscall_stub, 3)` → flags `0xEF`, IST=0 (usa RSP0 da TSS).
- `Idtr` é **`packed struct`** (`limit: u16 | base: u64`, base no offset 2) — com `extern struct` o Zig alinharia `base` no offset 8 e o `lidt` carregaria base lixo.
- `init()`: `@memset` das 256 entradas, preenche stubs (extern de `isr_entry.S`), gate 0x80, `lidt` via asm `.{.memory=true}` (clobbers do Zig 0.17).

## 🔗 Interligações
- **Conexão com Kernel:** os stubs em `isr_entry.S` chamam `syscall_dispatch` (vetor 0x80) ou `isr_default` (exceções) de [syscall.zig](syscall.zig.md).
- **Conexão com Boot:** seletor `0x08` = code64 ring0 da GDT de [boot.asm](../boot/boot.asm.md).
- **Linkagem:** todo o Zig é compilado como **um único objeto** via `main.o` (ver [main.zig](main.zig.md)) — compilar cada `.zig` separado duplicaria os globais.

## 💡 Notas e Débitos Técnicos
- Vetores 32..255 (exceto 0x80) ficam zerados (sem IRQ por ora — Fase 4/5).
- `make_entry_ist` existe para gates com IST≠0 (não usado; o caminho RSP0 é o padrão).
