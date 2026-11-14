# Porta serial COM1 (`serial.c`) — Saída baixo-nível

**Caminho do Código:** `[src/kernel/serial.c]`
**Linguagem:** C (freestanding, inline asm)
**Depende de:** [serial.h](serial.h.md)
**É dependência de:** [main.zig](../kernel/main.zig.md) (reserva a serial para Fase 4/5)

## 📌 Responsabilidade
- Escrever um byte para a **série COM1** no port 0x3F8 via `outb` inline, para depuração e rotinas futuras.

## ⚙️ Detalhes de Implementação
- `outb(port, data)`: `asm volatile("outb %0, %1" : : "a"(data), "d"(port))` — o byte vai no registrador `a`, a porta em `d`.
- `serial_putchar(c)`: converte `\n` → `\r\n`, escreve em 0x3F8.

## 🔗 Interligações
- **Conexão com Kernel:** declarado em `serial.h`; intencionalmente **não chamado** em `kmain` (débito Fase 4/5).
- **Linkagem:** compilado como `serial.o` no Makefile.

## 💡 Notas e Débitos Técnicos
- `kmain` não chama `serial_putchar()` ainda (ver filosofia do reboot — serial reservada para Fase 4/5).
- Se `serial.c` for usado com Zig, a vinculação `extern "C"` do Zig não é suportada para freestanding; manter em C/ASM.
