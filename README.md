# OvsbMk (OvsbK) — Kernel Puro

Kernel x86-64 monolítico do projeto **OvsbOS**, isolado **sem nenhum código de
userland** (compositor, shell, apps). Boot Multiboot2 → Long Mode, processos em
Ring 3, syscalls via `int 0x80` e drivers de vídeo modernos (virtio-gpu + VESA
framebuffer).

Este repo é um **espelho limpo** do kernel do repositório principal
[`Ovsb.Os-redondo`](https://github.com/Bugs-Appettit-inc/OvsbOs) — o
desenvolvimento acontece lá; após cada alteração validada no QEMU o kernel é
sincronizado para cá (ver §7 do `docs/Reboot.md` do repo principal).

## Recursos

- **Boot:** GRUB/Multiboot2 → Protected Mode → Long Mode (`src/boot/boot.asm`),
  kernel linkado em `0x08000000`, identity map de 1GB com páginas de 2MB.
- **Memória:** alocador free-list com coalescência (`src/kernel/memory.zig`).
- **Processos:** PCB + escalonador round-robin cooperativo com context switch
  real (`process.zig` + `context_switch.S`), threads kernel `init`/`child`.
- **Ring 3 + Syscalls:** IDT com gate `int 0x80` (DPL=3), TSS, processo
  userland com frame de `iretq`, retorno via `regs` do PCB.
- **Drivers:**
  - Serial COM1 (`serial.c`) — saída de debug/registro.
  - virtio-gpu (`virtio_gpu.c`) — scanout 2D, cursor por hardware, fences.
  - VESA framebuffer (`src/drivers/vesa.c`) — expõe o scanout do virtio-gpu
    como `/dev/fb0` (mmap + flush).
  - Teclado PS/2 (`keyboard.zig`) e mouse PS/2 (`mouse.zig`).

## Syscalls (ABI nativa: `int 0x80`, args em `rdi/rsi/rdx/r10/r8/r9`)

| # | Nome | Descrição |
|---|------|-----------|
| 1 | `exit` | termina o processo |
| 2 | `write` | escreve em fd (stdout/serial, fb) |
| 3 | `read` | lê de fd (stdin/teclado — bloqueia até yield) |
| 4 | `open` | abre caminho (ex.: `/dev/fb0`) |
| 5 | `mmap` | mapeia framebuffer/recurso |
| 6 | `ioctl` | controle de fd (ex.: `FB_FLUSH`) |
| 7 | `close` | fecha fd |
| 8–11 | `socket/bind/listen/accept` | sockets (stub) |
| 15 | `unlink` | remove caminho |
| 17 | `yield` | cede a CPU ao escalonador |

## Estrutura

```
OvsbK/
├── docs/                   # 1 arquivo .md por arquivo de código
│   ├── kernel/             #   kmain, process, memory, syscall, idt, tss...
│   ├── drivers/            #   virtio_gpu, vesa, keyboard, mouse
│   └── boot/               #   boot.asm, linker.ld
├── src/
│   ├── boot/               # Assembly Multiboot2 + linker.ld (0x08000000)
│   ├── kernel/             # Núcleo em Zig (kmain, process, memory, idt,
│   │                       #   tss, syscall, drivers, mouse, keyboard)
│   ├── drivers/            # vesa.c (framebuffer sobre virtio-gpu)
│   ├── main.zig            # Root module Zig (exporta kmain)
│   └── userland_stub.c     # stubs de ovsb_compositor_entry/ovsb_shell_entry
├── build.zig               # Zig 0.17 — um único module graph + objetos C/ASM
└── Makefile                # kernel.elf + ISO (grub-mkrescue) + QEMU
```

> **Sem userland:** o `kmain.zig` cria processos Ring 3 apontando para
> `ovsb_compositor_entry`/`ovsb_shell_entry`. Aqui eles vêm de
> `src/userland_stub.c` e só fazem `yield` — o build fecha e o kernel roda
> isolado. No repo principal esses símbolos são o compositor/shell reais.

## Pré-requisitos

- Zig 0.17.1 (`zig`, também usado como `zig cc` para o C)
- `nasm`, `binutils` (`as`)
- `grub-mkrescue` + `xorriso` (geração do ISO)
- `qemu-system-x86_64`

## Build e execução

```bash
make            # compila → build/kernel.elf
make run        # gera build/ovsbk.iso (grub-mkrescue) e boota no QEMU
```

`make run` sobe o QEMU com `-vga virtio -serial stdio -display none -m 256`.
Saída esperada na serial:

```
12A34PI56T78DU9[VG] modern virtio-gpu
...
[VG] init OK!
b[VESA] fb 1024x768 buf=4096000
VR
```

Sem Page Fault, sem spam de logs. `make clean` remove `build/` e `zig-out/`.

## Documentação

Cada arquivo de código tem seu `.md` em `docs/` (padrão do projeto — ver
`docs/Reboot.md` §4 do repo principal). Comece por
`docs/kernel/build.md` (arquitetura da build) e `docs/kernel/main.zig.md` (fluxo
do boot).

## Repositórios

| Repo | Conteúdo |
|------|----------|
| [`Ovsb.Os-redondo`](https://github.com/Bugs-Appettit-inc/OvsbOs) | Desenvolvimento principal: kernel **+** userland |
| **OvsbK (este)** | Kernel puro (OvsbMk), espelho sincronizado |

Sync: após alterar `src/kernel/`, `src/drivers/` ou `src/boot/` no repo
principal e validar no QEMU → `rsync` para esta pasta → `git commit` + `git
push`. Não sobrescrever aqui `Makefile`, `build.zig` e `src/userland_stub.c`
(são variantes adaptadas para build kernel-only).
