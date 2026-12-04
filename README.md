# OvsbOS-ORRA

Kernel **Rust puro** (migração do OvsbK Zig) + userland, com X11 real
(Xfbdev 1.19.6 + Openbox + st), BusyBox e emulador Game Boy.
Boot via GRUB (Multiboot2). Testado no QEMU (`-vga virtio`).

> **Estado:** Fases 1–5 concluídas e validadas no QEMU. Fase 6 em
> andamento (X11 real + Openbox + st rodando; display/screendump
> com TRANSFER travado após o Pclose — ver `PROGRESS.md`). Fase 7
> (aceleração virgl + DRM + Mesa) registrada, começa após o
> commit/push das fases atuais. Ver `PROGRESS.md` (diário) e
> `Reboot.md` (roadmap e contratos).

## Build e teste

```sh
# Dependências do host (Ubuntu): nasm, qemu-system-x86, grub-pc-bin,
# xorriso. Rust via rustup (target x86_64-unknown-none).
make            # kernel + userland + ISO (build/ovsbos-orra.iso)
make run        # QEMU (serial no stdio)
# Desktop: no prompt `ovsb#`, digite `xstart` (X + openbox + st)
# Testes QMP: python3 tests/dbg-xstart.py / tests/dbg-desktop.py
```

## Árvore

```
.
├── Cargo.toml / Cargo.lock / build.rs   # kernel Rust (no-std, x86_64-unknown-none)
├── Makefile                             # kernel + userland + ISO
├── PROGRESS.md                          # diário do projeto (marcos e bloqueadores)
├── Reboot.md                            # roadmap, contratos e decisões
├── src/
│   ├── boot/        # boot.asm (Multiboot2), linker.ld, t_multiboot.asm (exemplo)
│   ├── kernel/      # main.rs, process.rs (scheduler), syscall.rs, idt.rs,
│   │                # paging.rs, tmpfs.rs, tty.rs, epoll.rs, socket.rs,
│   │                # anon.rs, pty.rs, keyboard.rs, mouse.rs, initramfs.rs
│   ├── compat/linux/ # compatibilidade Linux (§8): syscalls, ELF, execve
│   └── drivers/     # virtio_gpu.rs, vesa.rs, pic.rs, pci.rs, ps2_mouse.rs
├── userland/
│   ├── shell/       # shell `ovsb` (Ring 3) — comandos xfbdev/xstart/gb/...
│   ├── build/       # binários embutidos no initramfs (vendored):
│   │                # Xfbdev, xkbcomp, openbox, st, busybox + *.elf
│   │                # gerados por `make -C userland` (não versionar *.elf)
│   ├── x11/         # servidor X11 mínimo nativo (interino/teste)
│   ├── gb/          # emulador Game Boy (Peanut-GB) + dmg-acid2
│   ├── wallpaper/   # wallpaper PNG (stb_image)
│   ├── fonts/misc/  # fontes PCF do X11 (embutidas no initramfs)
│   └── xkb/         # dados xkeyboard-config (sem extensão: dados, não código)
├── xorg-build/      # fontes e build do xorg-server 1.19.6, openbox 3.6.1,
│                    # st 0.9.2, pango/cairo/harfbuzz, sysroot musl
├── tests/           # harnesses QMP (dbg-xstart.py, dbg-desktop.py,
│                    # dbg-vq.py, dbg-fb.py — não apagar)
├── docs/            # documentação por módulo (LLM-readable)
└── prints/          # prints por fase (boot, fase3-5, gameboy, x11, xfbdev, ...)
```

> **Arquivos sem extensão:** só dados (xkeyboard-config em
> `userland/xkb/`, binários vendored em `userland/build/`) — não há
> arquivo de código sem extensão/tipo. `tmp-dl/` (downloads) e
> `build/`/`target/` não são versionados (ver `.gitignore`).
