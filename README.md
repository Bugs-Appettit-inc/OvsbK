# OvsbOS-ORRA — o sistema operacional

**Versão:** `0.1.0` (arquivo `VERSION`, igual ao `Cargo.toml`)

Sistema operacional completo: kernel Rust + userland em Ring 3, com
X11 real (Xfbdev 1.19.6 + Openbox + st), BusyBox, emulador Game Boy
e wallpaper PNG. Boot via GRUB (Multiboot2). Testado no QEMU
(`-vga virtio`).

> **Estado:** Fases 1–5 concluídas e validadas no QEMU. Fase 6 em
> andamento (X11 real + Openbox + st rodando; display/screendump
> com TRANSFER travado após o Pclose — ver `PROGRESS.md`). Fase 7
> (aceleração virgl + DRM + Mesa) em andamento. Ver `PROGRESS.md`
> (diário) e `Reboot.md` (roadmap e contratos).

## Baixar a ISO pronta

A ISO **não** é versionada no git (35 MB). Ela é gerada pelo
GitHub Actions:

1. Abra a aba **Actions** → **Build ISO** → **Run workflow**.
2. Quando o run terminar, baixe o artefato
   `ovsbos-orra-iso-vX.Y.Z` na página do run — ou, se foi um
   lançamento com tag, baixe a ISO na **Release** da tag.
3. Rode no QEMU: `qemu-system-x86_64 -cdrom ovsbos-orra.iso -serial stdio -m 1024 -vga virtio`

## Build local

```sh
# Dependências do host (Ubuntu): nasm, qemu-system-x86, grub-pc-bin,
# xorriso, mtools. Rust via rustup (target x86_64-unknown-none).
make            # kernel + userland + ISO (build/ovsbos-orra.iso)
make run        # QEMU (serial no stdio)
# Desktop: no prompt `ovsb#`, digite `xstart` (X + openbox + st)
# Testes QMP: python3 tests/dbg-xstart.py / tests/dbg-desktop.py
```

## Lançar uma versão

```sh
# 1. Atualize VERSION e a versão no Cargo.toml
# 2. Commit e push
git tag v0.1.0 && git push origin v0.1.0   # o run da tag cria a Release com a ISO
```

## Árvore

```
.
├── Cargo.toml / Cargo.lock / build.rs   # kernel Rust (no-std, x86_64-unknown-none)
├── Makefile                             # kernel + userland + ISO
├── VERSION                              # versão atual (ex.: 0.1.0)
├── .github/workflows/build-iso.yml      # CI: compila a ISO no GitHub (Run workflow)
├── PROGRESS.md                          # diário do projeto (marcos e bloqueadores)
├── Reboot.md                            # roadmap, contratos e decisões
├── src/
│   ├── boot/        # boot.asm (Multiboot2), linker.ld
│   ├── kernel/      # main.rs, process.rs, syscall.rs, idt.rs, paging.rs,
│   │                # tmpfs.rs, tty.rs, epoll.rs, socket.rs, pty.rs, ...
│   ├── compat/linux/ # compatibilidade Linux (§8): syscalls, ELF, execve
│   └── drivers/     # virtio_gpu.rs, vesa.rs, pic.rs, pci.rs, ps2_mouse.rs
├── userland/
│   ├── shell/       # shell `ovsb` (Ring 3) — comandos xfbdev/xstart/gb/...
│   ├── build/       # binários embutidos no initramfs (vendored):
│   │                # Xfbdev, xkbcomp, openbox, st, busybox + *.elf
│   ├── x11/         # servidor X11 mínimo nativo (interino/teste)
│   ├── gb/          # emulador Game Boy (Peanut-GB) + dmg-acid2
│   ├── wallpaper/   # wallpaper PNG (stb_image)
│   ├── fonts/misc/  # fontes PCF do X11 (embutidas no initramfs)
│   └── xkb/         # dados xkeyboard-config (sem extensão: dados, não código)
├── tests/           # harnesses QMP (dbg-xstart.py, dbg-desktop.py, ...)
├── docs/            # documentação por módulo
└── prints/          # prints por fase (boot, fase3-5, gameboy, x11, xfbdev, ...)
```

> **Arquivos sem extensão:** só dados (xkeyboard-config em
> `userland/xkb/`, binários vendored em `userland/build/`) — não há
> arquivo de código sem extensão/tipo. `build/`/`target/` não são
> versionados (ver `.gitignore`).

## Repositórios

- **OvsbOs** (este): o sistema operacional completo.
- **OvsbK**: só o kernel — ver `README-kernel.md`.
- Branches das versões antigas: `c` (versão C / Wayland) no OvsbOs,
  `zig` (versão Zig) no OvsbK.
