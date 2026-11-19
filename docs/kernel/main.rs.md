# main.rs - Entry point do kernel Rust (base ORRA)

**Caminho do Código:** `src/kernel/main.rs`
**Linguagem:** Rust (`#![no_std]`, `#![no_main]`)
**Depende de:** [boot.asm](../boot/boot.asm.md) (chama `kmain` e `serial_putchar`), [linker.ld](../boot/linker.ld.md), [build.rs](../build.rs.md), [memory.rs](memory.rs.md), [paging.rs](paging.rs.md), [mouse.rs](mouse.rs.md)
**É dependência de:** GRUB (Multiboot2), `build/kernel.elf` via `Makefile`

## 📌 Responsabilidade
- Definir o crate `#![no_std]`/`#![no_main]` do kernel ORRA.
- Ser o entry point em Rust chamado pel bootstrap após o Long Mode.
- Imprimir o **Hello World** na UART COM1 e validar a Fase 2 (paginação + heap).
- Exportar `serial_putchar` para os markers 'B'/'K' do `boot.asm`.

## ⚙️ Detalhes de Implementação
- **`serial_init()`**: COM1 em 38400 8N1, FIFO ligado, polling (sem IRQ).
- **`serial_write_str`/`serial_write_byte`**: `out`/`in` via `core::arch::asm`,
  conversão `\n` → `\r\n`.
- **`serial_write_hex`/`serial_write_num`/`serial_write_i32`**: impressão de
  endereços e estados sem alocar.
- **`kmain(magic: u32, mb_info: u32) -> !`** com `#[no_mangle] extern "C"`:
  assinatura do `call kmain` do `boot.asm` (System V: `edi`=magic,
  `esi`=ponteiro da info). Nesta fase os argumentos são ignorados.
- **Fase 2 no boot**: `paging::verify_page_tables()` confere a cadeia do
  bootstrap, `paging::range_is_mapped()` garante o heap, e um `Box::new(42)`
  prova o alocador. Por fim `mouse::MOUSE.selftest()` exercita o decodificador.
- **`serial_putchar(c: u8)`**: `#[no_mangle] extern "C"`, só `outb(0x3F8, c)` —
  funciona também na chamada em modo 32-bit do boot.
- **`#[panic_handler]`**: melhor esforço no serial + `cli; hlt` eterno.

## 🔗 Interligações
- **Boot:** `src/boot/boot.asm` monta o header Multiboot2, sobe ao Long Mode,
  zera `.bss`, chama `serial_putchar` ('B','K') e faz `call kmain`.
- **Memória/paginação:** [memory.rs](memory.rs.md) e [paging.rs](paging.rs.md)
  são inicializados/verificados no `kmain`.
- **Build:** `build.rs` monta o `boot.asm`; `.cargo/config.toml` aplica
  `src/boot/linker.ld`; `Makefile` gera a ISO em `build/`.

## 💡 Notas e Débitos Técnicos
- O símbolo `_start` pertence ao `boot.asm` (não pode ser duplicado); o entry
  Rust é `kmain`.
- O `CR3` não é recarregado no Rust: a tabela de identidade do bootstrap é o
  caminho correto para o heap.
- Saída serial esperada da Fase 2:
  `Hello World - OvsbOS ORRA (Rust kernel)`,
  `Fase 2 - paginas: OK, heap mapeado: OK`,
  `Fase 2 OK - heap OK (Box::new(42) @ 0x...)`, e as linhas do `Mouse:`.
