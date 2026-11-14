# Kernel Build (`build.zig` + Makefile) — Referencia multi-objeto e GRUB

## Arquitetura da Build (Zig 0.17)

O kernel é composto por múltiplos objetos Zig, cada um compilado separadamente e linkado juntos:

| Objeto | Arquivo | Responsabilidade |
|--------|---------|-------------------|
| `kernel_core` | `src/kernel/kmain.zig` | `kmain()`, entrada, alocação de memória |
| `process` | `src/kernel/process.zig` | PCB, escalonador, switch de contexto |
| `memory` | `src/kernel/memory.zig` | Alocador de memória |
| `idt` | `src/kernel/idt.zig` | Tabela de Interrupções |
| `tss` | `src/kernel/tss.zig` | TSS (Task State Segment) |
| `syscall` | `src/kernel/syscall.zig` | Syscalls (int 0x80) |
| `drivers` | `src/kernel/drivers.zig` | Inicialização de drivers |
| `mouse` | `src/kernel/mouse.zig` | Driver de mouse PS/2 |
| `keyboard` | `src/kernel/keyboard.zig` | Driver de teclado PS/2 |
| `virtio_gpu` | `src/kernel/virtio_gpu.c` | Driver virtio-gpu (C) |
| `serial` | `src/kernel/serial.c` | Driver serial (C) |
| `boot` | `src/boot/boot.asm` | Bootloader multiboot2 |
| `isr_entry` | `src/kernel/isr_entry.S` | ISR entry assembly |
| `context_switch` | `src/kernel/context_switch.S` | Switch de contexto assembly |

## Comandos de Compilação

```bash
# Compilar o kernel.elf
make

# Ou diretamente com zig
zig build -Doptimize=ReleaseFast

# Executar no QEMU (sem GRUB - kernel direto)
make run

# Executar com GRUB (ISO)
qemu-system-x86_64 -cdrom redondo-fase6.iso -boot d -vga virtio -serial stdio -m 256M
```

## Geração do ISO (grub-mkrescue)

O ISO `redondo-fase6.iso` é gerado com a estrutura:
```
redondo-fase6.iso
└── boot/
    ├── grub/
    │   └── grub.cfg          # entry multiboot2 /boot/kernel.elf
    └── kernel.elf            # kernel multiboot2
```

Verificar ISO:
```bash
grub-file --is-x86-multiboot2 redondo-fase6.iso
# Saída: Yes
```

## Arquitetura de Segurança (Hard Constraints)

- **Kernel como motor:** o kernel só acessa hardware puro (mmap framebuffer, PCI/virtio-gpu).
- **Userland como carroceria:** compositor e shell rodam em Ring 3, usam `read`, `write`, `mmap`.
- **Sem compositor/Wayland/desenho no kernel:** o kernel não conhece o compositor.

## Teste Serial

O kernel imprime no serial:
1. `[VG] modern virtio-gpu` — detecta e inicializa virtio-gpu
2. `[VG] init OK!` — kernel inicializado
3. `[compositor] ready` — compositor iniciado
4. `Ovsb Shell - Redondo` — shell disponível

## Teste do Mouse/Cursor

Com `-monitor stdio` no QEMU, injetar `mouse_move X Y` para ver logs `MOVE_CURSOR` no serial, confirmando que o virtio-gpu está funcionando com cursor por hardware.
