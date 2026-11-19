# Ovsb Userland - Fase 5

Esta pasta contém os programas Ring 3 do OvsbOS Redondo.

## Estrutura

- `apps/ovsb_shell/` — shell inicial usando as syscalls nativas do kernel Redondo (`exit`, `write`, `read`).
- `compositor/` — compositor Wayland/desktop (planejado; precisa do scanout/framebuffer e input do kernel expostos ao userland).

## Shell

`ovsb_shell/main.c` compila como binário ELF64 estático sem libc:

```bash
gcc -ffreestanding -nostdlib -static -m64 -O2 -Wall -Wextra \
  -DOVS_BARE_SHELL_STANDALONE \
  -o ovsb-shell userland/apps/ovsb_shell/main.c
```

Este passo é uma base de shell e também compila como objeto de kernel em
`build/ovsb_shell.o` (o entry point é `ovsb_shell_entry`, diferente do `_start`
do ELF estático).

## Boot / integração

O compositor e a shell são compilados como `ovsb_compositor.o` e
`ovsb_shell.o` e linkados em `build/kernel.elf`. O kernel cria os dois
processos Ring 3 no boot (`main.zig`).

O compositor desenha o fundo/header no scanout e cede via `SYS_YIELD`; a shell
lê comandos de stdin e desenha/responde no scanout e no serial.

## Próximos passos para Wayland real

1. Portar a camada de protocolo do compositor de referência
   (`OvsbMk/tests/compositor/wayland_compositor_lib.c`) para esse contrato,
   trocando o framebuffer mmap/evdev por `SYS_FB_INFO`, `SYS_FB_FLUSH` e
   `SYS_read` (stdin).
2. Remover o compositor mínimo (revisto acima) quando o barebones for
   substituído por um servidor Wayland funcional.
3. Adicionar `/dev/input` e eventos de mouse/teclado como parte do userland.
