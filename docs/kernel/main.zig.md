# Kernel entry (`main.zig`) — Implementação do kernel em Zig (Fase 1–5)

**Caminho do Código:** `src/kernel/kmain.zig`  
**Linguagem:** Zig 0.17 (freestanding)  
**Estrutura:** O kernel é composto por múltiplos módulos independentes, cada um compilado como um objeto separado e linkado. Nenhum dos módulos contém código de compositor, Wayland ou desenho de tela. O compositor (userland) é quem lê o framebuffer, calcula os pixels e desenha.

## Estrutura dos módulos

| Arquivo | Responsabilidade | Exports |
|---|---|---|
| `kmain.zig` | `kmain()`, entradas do escalonador, criação de processos userland | `kmain`, `init_thread`, `child_thread` |
| `process.zig` | PCB, gerenciador de processos, escalonador round-robin, switch de contexto | `process_init`, `create_process`, `create_user_process`, `scheduler`, `enter_userland` |
| `memory.zig` | Alocador de memória (free-list com coalescência) | `alloc_init`, `malloc`, `free`, `realloc` |
| `idt.zig` | Tabela de Interrupções (IDT) | `init` |
| `tss.zig` | TSS (Task State Segment) para IRQ/virtio-gpu | `init` |
| `syscall.zig` | Syscalls nativas (int 0x80, Ring 3) | `syscall_dispatch`, `isr_default` |
| `drivers.zig` | Inicialização de drivers (mouse, teclado, virtio-gpu) | `init_drivers` |

## Arquitetura

- **Kernel como motor:** o kernel não desenha tela, não gerencia framebuffer via ioctl (syscalls 5/6 foram removidas). Ele expõe apenas acesso bruto ao hardware via `mmap` (framebuffer) e `memfd_create` + `mmap` para memória compartilhada (shm).
- **Userland como carroceria:** o compositor (servidor Wayland no socket) e o shell rodam em Ring 3, usam syscalls genéricas (`read`, `write`, `mmap`, `socket`, `memfd_create`) e desenham diretamente no framebuffer.
- **Separação de pastas:** `userland/` contém o compositor e o shell como programas independentes. O kernel não conhece o compositor.

## Ordem de boot no log serial

`A` → `P` → `I` → `T` → `D` → `U` → `M` (`m` = mouse ausente) → `G` (`g` = GPU inativo).

## Madeiras de compilação

- `make` — gera `build/kernel.elf` com `-O ReleaseFast`.
- `make run` — roda no QEMU com `-vga virtio`.

## Notas

- O scheduler ainda é cooperativo; polling contínuo do mouse exigirá um gancho no timer ou uma syscall dedicada.
- Um handler de `init_thread`/`child_thread` roda em loop cooperativo.
