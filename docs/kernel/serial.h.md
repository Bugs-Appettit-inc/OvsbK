# Cabeçalho serial (`serial.h`) — Declaração de `serial_putchar`

**Caminho do Código:** `[src/kernel/serial.h]`
**Linguagem:** C
**Depende de:** (nenhum)
**É dependência de:** [serial.c](serial.c.md)

## 📌 Responsabilidade
- Prototipar `serial_putchar(char c)` para o módulo serial COM1.

## ⚙️ Detalhes de Implementação
- Guarda-hierarquia `SERIAL_H` / `#define SERIAL_H` / `#endif`.
- Declaração: `void serial_putchar(char c);`.

## 🔗 Interligações
- **Conexão com Kernel:** incluído por `serial.c`; `kmain` (Zig) apenas "reserva" via `src/kernel/serial.c` para Fase 4/5.

## 💡 Notas e Débitos Técnicos
- Não expõe constantes de portas (0x3F8 está embutido em `serial.c`).
