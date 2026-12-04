# OvsbK — kernel em Rust puro

**Versão:** `0.1.0` (arquivo `VERSION`, igual ao `Cargo.toml`)

Kernel **Rust puro** (`#![no_std]`, sem Zig e sem C no kernel),
migração do OvsbK Zig. Boot via GRUB (Multiboot2), syscalls
`int 0x80` e modo Linux (`syscall` via STAR/LSTAR), processos
Ring 3, paginação, drivers virtio-gpu/VESA (`/dev/fb0`),
PS/2, PCI e compatibilidade Linux (§8: ELF, `execve`, `epoll`,
`pty`, sockets).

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

## Build local (só o kernel + ISO)

```sh
# Dependências do host (Ubuntu): nasm, qemu-system-x86, grub-pc-bin,
# xorriso, mtools. Rust via rustup (target x86_64-unknown-none).
make            # kernel + userland + ISO (build/ovsbos-orra.iso)
make run        # QEMU (serial no stdio)
```

## Lançar uma versão

```sh
# 1. Atualize VERSION e a versão no Cargo.toml
# 2. Commit e push
git tag v0.1.0 && git push origin v0.1.0   # o run da tag cria a Release com a ISO
```

## Árvore (kernel)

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
└── docs/            # documentação por módulo
```

O userland (shell, X11, Game Boy, BusyBox) vive no repositório
**OvsbOs** — ver `README-os.md`.

## Repositórios

- **OvsbK** (este): só o kernel, em Rust.
- **OvsbOs**: o sistema operacional completo.
- Branches das versões antigas: `zig` (versão Zig) no OvsbK,
  `c` (versão C / Wayland) no OvsbOs.
