# Linker script — Layout de memória do kernel

**Caminho do Código:** `[src/boot/linker.ld]`
**Linguagem:** Script GNU ld
**Depende de:** [boot.asm](boot.asm.md) (fornece `ENTRY(_start)`)
**É dependência de:** [boot.asm](boot.asm.md) (busca o símbolo `_start`)

## 📌 Responsabilidade
- Definir o **endereço de carregamento** `0x08000000` e o layout das seções do kernel.
- Fixar `ENTRY(_start)` como ponto de entrada.

## ⚙️ Detalhes de Implementação
- `ENTRY(_start)` -> bootstrap em Assembly.
- `.multiboot`: preserva a tag Multiboot2.
- `.text`, `.rodata`, `.data`: código e dados iniciais.
- `.paging`: tabelas de paginação (pml4, pdp, pd).
- `.heap`: heap de 64 KiB, apontada por `__heap_start`/`__heap_end`.
- `.bss`: `.bss` + `.bss.*` (stack, `process_list`, etc.).

## 🔗 Interligações
- **Conexão com Boot:** `boot.asm` define `_start` que o ld usa como entry.
- **Linkagem:** `-T src/boot/linker.ld` no Makefile.

## 💡 Notas e Débitos Técnicos
- A seção `.heap` não contém definição de dados no código-fonte; o array `heap` em `memory.zig` fica em `.bss` (o linker reserva a faixa `__heap_start`..`__heap_end`). Verificar se o tamanho 64 KiB está realmente mapeado.
