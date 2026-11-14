# TSS — Task State Segment

**Caminho do Código:** `[src/kernel/tss.zig]`
**Linguagem:** Zig 0.17 (freestanding)
**Depende de:** [boot.asm](../boot/boot.asm.md) (slot `gdt_tss_slot` na GDT)
**É dependência de:** [main.zig](main.zig.md) (chama `tss.init`), [idt.zig](idt.zig.md) (stack switch do vetor 0x80)

## 📌 Responsabilidade
- Definir a TSS e carregá-la via `ltr 0x28`, para que interrupções vindas do **Ring 3** (`int 0x80`) troquem para a stack de kernel (`rsp0`).

## ⚙️ Detalhes de Implementação
- `Tss` é **`packed struct`** (layout idêntico ao `tss.c` do OvsbMk): `reserved0: u32 (0) | rsp0: u64 (4) | rsp1 (12) | rsp2 (20) | reserved1 (28) | ist1..ist7 (36) | ... | iomap_base`.
- **Por que `rsp0` no offset 4 (não 0):** o QEMU 6.2 lê o RSP da TSS em `tr.base + 8*level + 4` (`get_rsp_from_tss` em `target/i386/tcg/seg_helper.c`). Com `rsp0` no offset 0, ele lia a metade alta (zero) → `esp=0` → push da syscall caía em `CR2=-8` (#PF→#DF). Com o layout packed de cabeçalho u32, `rsp0` fica em +4 e funciona (KVM falhava igual — é o layout que o ambiente espera).
- `init()`: `rsp0 = topo da irq_stack`, `iomap_base = @sizeOf(Tss)`, preenche o **descritor de 16 bytes** no slot `gdt_tss_slot` (0x28): limit `@sizeOf(Tss)-1`, base `&tss`, access `0x89` (present, TSS-64), gran/limit-high, base-high2; depois `ltr 0x28`.
- `gdt_tss_slot` é **`extern var`** (não `const`): com `const`, o Zig trata a memória como imutável e **elimina as escritas do descritor** como dead-store — o `ltr` dava `#GP(0x28)`. Barreira `asm volatile("" ::: .{memory=true})` antes do `ltr` pelo mesmo motivo.
- `irq_stack`: `[8192]u8` dedicada às interrupções vindas do Ring 3 (`rsp0`).

## 🔗 Interligações
- **Conexão com Boot:** o slot 0x28 (`gdt_tss_slot`, 16 bytes zerados) é da GDT de [boot.asm](../boot/boot.asm.md); códigos Ring 3: CS `0x1B`, SS `0x23`.
- **Conexão com Kernel:** [idt.zig](idt.zig.md) usa a TSS implicitamente (stack switch do `int 0x80`); [process.zig](process.zig.md) monta o frame de `iretq` do processo user.
- **Linkagem:** compilado dentro de `main.o` (objeto único do Zig).

## 💡 Notas e Débitos Técnicos
- No caminho 64-bit o QEMU **não lê `ss0`** da TSS (usa `ss = dpl`); o campo foi removido do struct.
- `set_kernel_stack()` existe para um futuro RSP0 por processo (hoje é único/global).
