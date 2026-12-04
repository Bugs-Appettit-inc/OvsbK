# Desktop X11 + Openbox — Avaliação e caminho mínimo

**Status:** avaliação atualizada 2026-12-04 00:35 com a **CORREÇÃO DE VERSÃO** do caminho limpo.
**Decisão (2026-12-03 21:11, CAMINHO LIMPO, corrigida 2026-12-04 00:35):** compilar o **xorg-server 1.19.6 com musl estático** — **o 1.20.x NÃO contém o Xfbdev** (verificado: `hw/kdrive/` do 1.20.14 só tem `ephyr`+`src`; a última série com Xfbdev é a **1.19.x**, e o 1.19.6 tem `hw/kdrive/fbdev/` + `--enable-xfbdev`). **Não baixar o Xfbdev.tcz do Tiny Core.** Compilar fora, como foi feito com o BusyBox 1.35.0 — sem depender do carregador dinâmico glibc, que ainda não foi testado no ORRA. Depois: Xfbdev sobre `/dev/fb0` → Openbox real 3.6.1 (musl estático) → xterm/st. Fallback FLWM só se o Openbox travar na pilha pango+cairo.
**Decisão (2026-12-03 20:46, substitui a anterior):** **X11 REAL portado, com Xorg real e Openbox real** — ou um WM mais leve, como o do Tiny Core (**FLWM**). O **servidor X11 mínimo nativo** (`userland/x11/`, subconjunto do protocolo X11 sobre socket Unix do kernel) passa a ser só **interino/teste**, não o alvo final. O interino foi concluído e validado no QEMU em 2026-12-04 00:18 (servidor + WM + terminal + taskbar com botão da janela + teclado; ver PROGRESS.md §6).
**Decisão anterior (2026-12-03):** desktop X11 com WM leve como Openbox (não XFCE, não dwm/i3). O antigo compositor Wayland está **pausado** (arquivos mantidos, sem avançar).
**Fonte:** `Reboot.md` §1, §2.7, §5, §6 (Fase 6) e §7.

## 📌 Por que X11 + Openbox, e não as outras opções

| Opção | Veredito |
| --- | --- |
| **XFCE 4.20** | Descartado. DE completo: glib, GTK3, atk, cairo, pango, gdk-pixbuf, dbus (+dbus-glib), libxfce4util, xfconf, libxfce4ui, exo, garcon, thunar, xfwm4, xfce4-panel, xfce4-session, xfdesktop, ~15 componentes em ordem estrita. Precisa de D-Bus (que exige `SO_PEERCRED`/`SCM_CREDENTIALS` sobre AF_UNIX), sessão XSMP (ICE/SM), fontes, ícones, temas e 512 MB+ de RAM. É o último passo, não o primeiro. |
| **dwm 6.8 / i3** | Descartados pelo usuário (decisão 2026-12-03). Tecnicamente seriam os mais leves (dwm: só libX11 + libXft + libXinerama, ~26 KB de fonte; i3: libxcb + libev + yajl + pcre + libxkbcommon). |
| **Openbox 3.6.1** | **Escolhido (alvo real).** WM leve e flutuante, padrão de facto em desktops leves. Mas atenção: "leve" não é "sem dependências" — ver abaixo. |
| **FLWM (Tiny Core)** | **Fallback real, só se o Openbox travar na pilha pango+cairo.** WM do Tiny Core Linux, baseado em FLTK, bem mais leve que o Openbox, sem glib/pango (só libX11 + FLTK). Não trocar em silêncio: documentar o motivo em PROGRESS.md e Reboot.md. |
| **Fluxbox** | Fallback antigo (descartado 2026-12-03 20:46 em favor do FLWM, que é o WM do Tiny Core e mais leve). WM leve em C++, sem glib/pango: só libX11, libXext, libXft, libXrender, freetype, fontconfig (+ imlib2 opcional). |

## 📌 Servidor X: xorg-server 1.19.6 com musl estático (CAMINHO LIMPO, decisão 2026-12-03 21:11, corrigida 2026-12-04 00:35)

- **Alvo declarado: Xorg real, via Xfbdev do xorg-server 1.19.6.** Versão fixada em **1.19.6** — **CORREÇÃO: o 1.20.x NÃO contém o Xfbdev** (verificado no tarball 1.20.14: `hw/kdrive/` só tem `ephyr`+`src`, sem `--enable-xfbdev`; no pkgsrc, ao atualizar p/ 1.20.0 as opções `--disable-xfbdev`/`--disable-xfake` foram removidas). A última série com KDrive/Xfbdev é a **1.19.x**; o 1.19.6 tem `hw/kdrive/fbdev/` (`fbdev.c`, `fbinit.c`) e `--enable-xfbdev` no configure. Compilar fora, com **musl estático**, como foi feito com o BusyBox 1.35.0 — sem depender do carregador dinâmico glibc, que ainda não foi testado no ORRA. **Não baixar o Xfbdev.tcz do Tiny Core** (decisão 2026-12-03 21:11).
- **Xfbdev (KDrive/TinyX)** é um servidor X real, feito para framebuffer. Sem config, auto-contido, fontes bitmap (PCF/BDF) embutidas, ~700 KB de texto com RENDER (dados de embedded: Xfbdev ~1,2 MB, libX11 ~920 KB, libxcb ~300 KB, pixman ~130 KB). Roda em 16 MB de RAM. Precisa só de `/dev/fb0` + teclado/mouse + sockets Unix — exatamente o que o ORRA vai ter.
- **Xorg completo:** precisa de KMS/DRM (não existe no ORRA) ou do driver `xf86-video-fbdev` (legado, sem manutenção), além de enumeração PCI, `udev`/`logind` e VT switching. É o caminho mais longo — tentar depois do Xfbdev, se o Xfbdev funcionar. O pacote Alpine `xorg-server` 21.1.14 **não inclui o Xfbdev** (só o Xorg completo + `modesetting` + `libfbdevhw`) e é dinâmico musl com ~20 dependências (`libudev`, `libdrm`, `libgbm`, ...), o que o torna inviável sem udev/DRM — mais um motivo para o caminho limpo (1.20.x estático).
- **Xvfb** (sem saída de vídeo) serve só para testar clientes sem GPU.
- Escrever um servidor X do zero está fora de questão (protocolo X11 + extensões RENDER/SHAPE/RANDR/XKB é enorme). **O servidor X11 mínimo nativo (`userland/x11/`) é só interino/teste** — concluído e validado em 2026-12-04 00:18, não é o alvo final (decisão 2026-12-03 20:46).

## 📌 O que o Xorg precisa e o que falta no kernel (gap analysis, 2026-12-03 20:46)

| # | O que o Xorg/Xfbdev precisa | Estado no ORRA hoje |
| --- | --- | --- |
| 1 | **Driver de vídeo: `xf86-video-fbdev` sobre `/dev/fb0`** (escolha: fbdev, não modesetting/KMS — não há KMS/DRM no ORRA; o modesetting exigiria um driver DRM, que é um projeto à parte) | ✅ `/dev/fb0` existe (virtio-gpu 1280x800 + VBE/DISPI 1024x768, `mmap` + `ioctl(FB_INFO/FB_FLUSH)`, Fase 4) |
| 2 | **Input: teclado/mouse via `/dev/input/event*` (evdev) ou PS/2 direto** (o KDrive lê `/dev/input/event0` e `/dev/input/mice`; o Xorg usa o driver `evdev` ou `kbd`/`mouse` legado) | ✅ `/dev/input/event0` (teclado, scancodes crus) e `/dev/input/mice` (pacotes PS/2 de 3 bytes) existem (Fase 4); falta o formato evdev (`struct input_event`, 24 bytes, com `EV_KEY`/`EV_REL`/`EV_SYN`) se o Xorg exigir evdev — o KDrive aceita PS/2 direto |
| 3 | **Sockets Unix (AF_UNIX stream)** — servidor X escuta em `/tmp/.X11-unix/X0`, clientes conectam | ✅ Implementado (`src/kernel/socket.rs`: bind/listen/accept/connect, ring 4 KB, 16 endpoints) e **validado pelo interino** (2026-12-04 00:18: WM/term conectam, setup reply chega, eventos fluem). O bug do handshake foi **resolvido** (escalonador round-robin de verdade em `src/kernel/process.rs` + `rid_base` único por cliente + foco só p/ janela não-override-redirect — ver PROGRESS.md §6). |
| 4 | **`poll`/`epoll`** — loop de eventos do servidor X e dos clientes | ✅ `poll` nativo (13) e `epoll` Linux (213/232/233/291) implementados e validados (Fase 6, `epoll OK`) |
| 5 | **`memfd_create` + `mmap` MAP_SHARED + `SCM_RIGHTS`** — SHM zero-copy (MIT-SHM) | ✅ `memfd_create` (14) + `mmap` anônimo/fb0/memfd; ⚠️ `SCM_RIGHTS` (passar fd por socket Unix) **não** implementado — o MIT-SHM do Xorg usa `shmget`/`shmat` (SysV) ou `memfd` + `SCM_RIGHTS`; sem isso o Xorg cai para o transporte por socket (mais lento, mas funciona) |
| 6 | **`brk` + `mmap` anônimo** — `malloc` do userland | ✅ `brk` (19) + `mmap` anônimo (arena 0x05000000, 32 MB) |
| 7 | **`fork`/`execve`/`waitpid` + carregador ELF + initramfs** — lançar Xorg, Openbox e apps como processos separados | ✅ Implementados e validados (Fase 5: shell + BusyBox) |
| 8 | **Sinais (reais)** — Xorg e clientes usam sinais (`SIGCHLD`, `SIGTERM`, `SIGUSR1`, etc.) | ⚠️ Parcial: `rt_sigaction`/`rt_sigprocmask` aceitos (retornam 0) mas **sem entrega de sinal**; `kill`/`tgkill` só aceitam o próprio pid. O Xorg precisa de `SIGCHLD` para reap de filhos e `SIGTERM`/`SIGUSR1` para controle — sem entrega, o Xorg pode travar esperando um sinal que nunca chega |
| 9 | **`clock_gettime`/`nanosleep`/`gettimeofday`** — timers do Xorg | ⚠️ Retornam 0 (sem relógio real); `nanosleep` retorna 0 imediatamente (sem dormir). O Xorg usa timers para timeouts e animação — com relógio parado, timeouts disparam imediatamente ou nunca; precisa de um relógio real (RTC/HPET/TSC) para ser correto |
| 10 | **VFS/dispositivos** — `/dev/fb0`, `/dev/input/*`, `/dev/tty*`, `/dev/null`, `/proc`, `/sys`, `/tmp/.X11-unix/` | ⚠️ Parcial: `/dev/fb0`, `/dev/input/mice`, `/dev/input/event0`, `/dev/null` existem (VFS sobre initramfs, só leitura); **faltam** `/dev/tty*` (o Xorg abre `/dev/tty0` e faz VT switching via `ioctl`), `/proc` (só `/proc/self/exe`), `/sys`, e o diretório `/tmp/.X11-unix/` (o `bind` do kernel usa o caminho como chave, sem precisar existir no VFS — funciona, mas o Xorg pode esperar o diretório existir) |
| 11 | **`udev`/`logind`/VT switching** — o Xorg completo enumera dispositivos via udev e faz VT switching via logind | ❌ Não existem. **Substituto mínimo:** o Xorg pode rodar sem udev/logind se (a) usar o driver `fbdev` (não precisa de KMS/DRM nem de enumeração PCI via udev) e (b) rodar como root sem VT switching (o `xf86-video-fbdev` não troca de VT; o Xorg com `-novtswitch` ou sem logind não faz VT switch). O Xfbdev (KDrive) não precisa de udev/logind/VT switching — é o motivo de ser o caminho preferido |
| 12 | **Linker dinâmico / glibc ou musl dinâmico** — Xorg e Openbox são binários dinâmicos (precisam de `ld.so` + `.so`) | ⚠️ **Decisão 2026-12-03 21:11 (CAMINHO LIMPO): musl ESTÁTICO** — Xfbdev 1.20.x, Openbox 3.6.1, xterm/st todos estáticos, sem linker dinâmico (como o BusyBox 1.35.0). O carregador ELF suporta `PT_INTERP` e, desde 2026-12-04, **ET_DYN/PIE com base de carga** (`src/compat/linux/elf.rs`: programa 0x10000000, interpretador 0x20000000) — o suporte a binário dinâmico existe no loader, mas **ainda não foi testado no QEMU** (teste `dynhello` musl dinâmico + `ld-musl`/`libc.musl` no initramfs, pendente de restaurar qemu/grub após restart da VM). Se um dia for preciso um binário dinâmico, o caminho é `ld-musl` no initramfs. |
| 13 | **Fontes** — o Xorg precisa de fontes (PCF/BDF para o KDrive, ou fontconfig/freetype para clientes) | ❌ Não há fontes no initramfs ainda; o Xfbdev embute fontes bitmap PCF, mas os clientes (xterm, Openbox) precisam de fontes via fontconfig — empacotar fontes (ex.: DejaVu, Terminus) no initramfs |

## 📌 O que o Openbox precisa (cadeia de dependências)

```
Openbox 3.6.1
├── libX11, libXext, libXcursor, libXrandr, libXinerama, libXau (X libs)
├── libXt, libICE, libSM (sessão X, Xt)
├── glib-2.0, libxml2 (configuração, temas)
├── pango + cairo + fontconfig + freetype + harfbuzz (texto — o grosso)
├── librsvg, gdk-pixbuf, imlib2 (ícones/temas, opcional em parte)
└── startup-notification (opcional)
```

O grosso do trabalho **não** é o Openbox em si: é a pilha de texto
(pango+cairo+fontconfig+freetype+harfbuzz) e o libX11. O `wl-build` do
Redondo já tem **pixman** (reutilizável — o X também usa pixman) e
**harfbuzz** (parcialmente). O resto (libX11, libxcb, fontconfig, freetype,
glib, pango, cairo, libxml2) é novo e precisa ser portado/empacotado como
estático.

## 📌 O que falta no kernel/userland ORRA (caminho mínimo, em ordem)

Pré-requisitos já em curso: **boot GRUB validado + Fases 1-2** (heap,
paging, mouse puro) e **Fase 3** (IDT, TSS, context switch, syscalls
nativas 1–11, 15, 17 com validação `EFAULT`).

| # | Item | Por que o X/Openbox precisa | Estado hoje |
| --- | --- | --- | --- |
| 1 | **VESA/virtio-gpu → `/dev/fb0` mmap** (Fase 4) | Xfbdev desenha no framebuffer via `mmap` | Não existe no ORRA; `mmap` da Fase 3 só aceita fb0 quando `vesa_mmap` existir |
| 2 | **Input PS/2** (teclado Fase 3, mouse i8042 Fase 4) + interface `/dev/input` | Xfbdev lê teclado/mouse (drivers kbd/mouse do KDrive) | Teclado portado na Fase 3; mouse só lógica pura; sem `/dev/input` ainda |
| 3 | **`poll`/`select`** | Loop de eventos do servidor X e dos clientes (dormir sem eventos) | Não está na tabela nativa (só `SYS_POLL 13` no compositor antigo, sem implementação) |
| 4 | **`memfd_create` + `mmap` MAP_SHARED + `SCM_RIGHTS`** | SHM zero-copy (MIT-SHM) — nunca mandar imagem por socket | Não existe; o desenho zero-copy do Wayland (memfd+mmap) é o modelo a reutilizar |
| 5 | **`brk` + `mmap` anônimo** | `malloc` do userland (todo cliente X aloca) | `mmap` da Fase 3 é só fb0; sem brk |
| 6 | **`fork`/`execve`/`waitpid` + loader ELF + initramfs** | Lançar servidor X, Openbox e apps como processos separados | Não existe; hoje o userland é entry points linkados no kernel |
| 7 | **Camada Linux-compat ou libc nativa (musl, estático)** | Compilar libX11/Openbox sem reescrever: eles esperam syscalls POSIX | Não existe; userland atual é freestanding (`-nostdlib -static`, syscalls cruas). O kernel completo do OvsbOs já tinha essa camada (números Linux, epoll, memfd, socketpair, `fork_real`, FAT32/ext2) — é a referência |
| 8 | **Sinais + `clock_gettime`/`nanosleep`** | Xorg e clientes usam sinais e timers | Não existe na tabela nativa |
| 9 | **Filesystem (initramfs no mínimo)** | Fontes PCF, configs, sockets em `/tmp`, binários | Não existe no ORRA (o OvsbOs completo tinha FAT32/ext2/initramfs) |

## 📌 Ordem de construção (atualizada 2026-12-04 00:35 — CAMINHO LIMPO, xorg-server 1.19.6 estático)

1. Boot + Fases 1–5 validadas no QEMU (feito). Fase 6: `epoll` + TTY (feito). **Interino X11 concluído e validado** (2026-12-04 00:18: servidor + WM + terminal + taskbar + teclado; os bugs de socket/escalonador/rid_base foram resolvidos — o caminho socket/poll do kernel está validado para o Xorg real).
2. **Compilar o xorg-server 1.19.6 com musl estático (CAMINHO LIMPO, decisão 2026-12-03 21:11, versão corrigida 2026-12-04 00:35):** fixar a versão em **1.19.6** (última com KDrive/Xfbdev; o 1.20.x não tem Xfbdev); compilar fora com o toolchain musl (como o BusyBox 1.35.0), estático, sem depender do carregador dinâmico. Dependências do Xfbdev: pixman, libXfont, libXau, libXdmcp, xproto/kbproto, fontes PCF/BDF embutidas. **Não baixar o Xfbdev.tcz do Tiny Core.**
3. **Xfbdev no QEMU:** boot via GRUB → `execve /bin/Xfbdev` → screendump (tela do X, cursor). Testar com um cliente simples (ex.: `xterm` ou um `xclock`).
4. **Openbox real 3.6.1** (musl estático) → initramfs → rodar sobre o Xfbdev → screendump (janelas com barra de título, menu).
5. **Terminal xterm (ou st)** sobre o Xfbdev + Openbox → screendump (teclado funcionando).
6. **Só se o Openbox travar na pilha pango+cairo: FLWM** (Tiny Core, FLTK) — documentar o motivo, não trocar em silêncio.
7. **Só depois:** Xorg completo (com `xf86-video-fbdev`, sem KMS/DRM, sem udev/logind — com `-novtswitch`), painel, gerenciador de arquivos, e (bem mais tarde) XFCE.

> Nota: a tabela "O que falta no kernel/userland ORRA (caminho mínimo)" acima está desatualizada (foi escrita antes das Fases 4–5); o estado atual está no **gap analysis** (§ "O que o Xorg precisa...") e no `PROGRESS.md`.

## 💡 Notas e Débitos Técnicos

- O compositor Wayland (`userland/compositor/`) **não foi apagado** e não
  avança mais; o desenho zero-copy dele (memfd+mmap) é a referência para o
  SHM do X. O `pixman` do `wl-build` é reutilizável.
- O Openbox é o alvo, mas se a pilha pango+cairo travar, o fallback é o
  **FLWM** (Tiny Core, FLTK, sem glib/pango) — documentar o motivo na hora, não trocar em
  silêncio. O Fluxbox era o fallback antigo (descartado 2026-12-03 20:46 em favor do FLWM).
- **Servidor X11 mínimo nativo (`userland/x11/`): interino/teste.** Fontes prontas (`server.c`, `libx11.h/.c`, `wm.c`, `term.c`), compilam limpo, `x11.elf`/`wm.elf`/`term.elf` no initramfs, comando `x11` no shell. Estado 2026-12-03 23:47: o servidor sobe no QEMU e desenha o fundo do root, mas WM/term travam no `XOpenDisplay` (o servidor nunca vê a conexão) — bug no caminho socket/poll, em investigação. Não é o alvo final.
- Números de syscall: a tabela nativa do OvsbK (1–11, 15, 17) **não** é a
  tabela Linux. O compositor antigo já usava números 12–18 (`connect`,
  `poll`, `memfd_create`, `munmap`, `fcntl`) que não existem na tabela
  nativa — o X vai precisar da mesma decisão: estender a tabela nativa ou
  adicionar a camada Linux-compat (recomendado: Linux-compat, como o kernel
  completo já fazia).
- Memória: o `make run` usa `-m 1024`. Xfbdev + Openbox cabem nisso;
  **não usar `-m 256`**: os slots ET_DYN começam em 0x10000000 (256 MB)
  e com 256 MB de RAM os segmentos caem fora da RAM (o static-PIE
  "gira" executando zeros — bug 2026-12-04, ver PROGRESS.md);
  XFCE não caberia com folga.
- **Gaps que o Xorg real vai expor (e que o interino não testa):** sinais reais (sem entrega hoje), relógio real (`clock_gettime`/`nanosleep` retornam 0), `SCM_RIGHTS` (sem implementação), `/dev/tty*` + VT switching (não existe), `udev`/`logind` (não existe — contornar com `fbdev` + `-novtswitch`), linker dinâmico (não testado — preferir musl estático), fontes no initramfs (não há). Ver a tabela de gap analysis acima.
