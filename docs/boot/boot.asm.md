# Boot — Bootstrap em Assembly Multiboot2 + Long Mode

**Caminho do Código:** `[src/boot/boot.asm]`
**Linguagem:** NASM Assembly (32-bit -> 64-bit)
**Depende de:** [main.zig](../kernel/main.zig.md) (chamada `kmain`), [linker.ld](linker.ld.md) (`ENTRY(_start)`)
**É dependência de:** [main.zig](../kernel/main.zig.md) (fornece `kmain`)

## 📌 Responsabilidade
- Entregar o kernel ao GRUB2 via **Multiboot2**: cabeçalho (magic, flags, checksum) e tags (framebuffer + fim).
- Configurar o **stack** e salvar `magic` + ponteiro `mb_info` antes de entrar no modo 64-bit.
- Ativar o **Long Mode**: `cr4` (PAE/OSFXSR/OSXMMEXCPT), `cr3` (PML4), `EFER.LME` (rdmsr/wrmsr), `CR0.PG|PE`.
- Carregar o **GDT** e executar um `far jump` para `_start64`.
- Entrar em modo 64-bit: segmentos, limpeza `.bss`, chamada de `kmain` (Zig) com `rdi = magic`, `rsi = mb_info`.
- Manter o kernel vivo se `kmain` retornar (`cli; hlt`).

## ⚙️ Detalhes de Implementação
- `_start` (bits 32): stack -> `saved_magic`/`saved_mbinfo` -> `cr4` -> `cr3` (PML4) -> `EFER.LME` -> `CR0.PG|PE` -> `lgdt` -> `jmp 0x08:_start64`.
- `_start64` (bits 64): segmentos `ax=0x10` -> limpeza de `.bss` via `rep stosb` -> `call kmain` -> `cli; hlt`.
- Tabela GDT: `gdt64` (`null`, code64 ring0, data64 ring0 com limite `0xFFFFF`, code64 ring3, data64 ring3 com limite `0xFFFFF`) + slot TSS (`0x28`, preenchido por [tss.zig](../kernel/tss.zig.md) — `ltr 0x28`).
- Tabela de paginação 4 níveis: `pml4_table` -> `pdp_table` -> `pd_table` (2MB pages, flags `0x87` = Present|R/W|User|PS, identity `0x00000000..0x3FFFFFFF`) — o bit **User** permite o acesso do Ring 3 (Fase 3); kernel e userland compartilham o mesmo mapeamento identidade.
- `.bss`: `stack_bottom`/`stack_top` (16 KB) para o stack do bootstrap.

## 🔗 Interligações
- **Conexão com Kernel:** chama `kmain` (Zig) com `rdi = saved_magic`, `rsi = saved_mbinfo`; `main.zig` exporta `kmain`.
- **Conexão com Userland:** nenhuma — é só bootstrap (Fase 1).
- **Linkagem:** `ENTRY(_start)` (linker.ld) aponta para `_start` (Assembly).

## 💡 Notas e Débitos Técnicos
- A `kmain` em `main.zig` recebe `(magic, mb_info)`; o boot.asm carrega `edi`/`esi` e faz `call kmain` — está consistente.
- O slot TSS (`gdt_tss_slot`) está zero; não é usado no bootstrap (deveria ser preenchido em Fase 3).
- O linker.ld define `ENTRY(_start)`; `boot.asm` define `_start` como `global`.
