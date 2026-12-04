# OvsbOS ORRA — A Bússola do Reboot

## 1. Contexto

O **OvsbOS ORRA** é a reescrita do kernel do OvsbOS, migrando de Zig/C para **Rust**. O ponto de partida é o **OvsbOS Redondo** (kernel Zig + trechos C/ASM): boot, ABI de syscalls, userland e drivers são preservados; o motor do kernel é reescrito em Rust moderno, sem dívida do protótipo anterior.

O projeto tem dois mundos isolados:
1. **Kernel (OvsbK):** Rust puro (`#![no_std]`). Só gerencia memória, processos (Ring 3), interrupções, syscalls (`int 0x80`) e drivers (Virtio-GPU, PS/2). Não sabe o que é compositor, servidor X ou shell.
2. **Userland (OvsbOS-ORRA):** Roda em Ring 3. Composto pelo desktop X11 + shell. Comunica-se com o kernel APENAS via syscalls e memória compartilhada (`mmap`).

**Decisão de 2026-12-03: desktop X11 em vez de Wayland.** O desktop alvo é X11 com um WM leve, como Openbox (não XFCE, que é pesado demais para começar). O antigo compositor Wayland está pausado e não é mais o caminho.

## 2. Regras Fundamentais

1. **Kernel em Rust puro.** Todo o código em `src/kernel/` e `src/drivers/` é Rust com `#![no_std]` e `#![no_main]`. Assembly fica restrito ao bootstrap (`src/boot/boot.asm`) e, se necessário, stubs de baixo nível (ISR, context switch) — nada de Zig nem C no kernel.
2. **Userland continua em Ring 3.** Apps, desktop X11 e shell em `userland/` não mudam de contrato: syscalls, ABIs e nomes de interfaces permanecem os mesmos do Redondo. Mudança de ABI só com quebra de compatibilidade documentada.
3. **Boot via GRUB (Multiboot2) é requisito.** Na época o boot não estava legal; testar o boot e as outras partes é prioridade, antes de avançar na Fase 3.
4. **Documentação viva, um `.md` para cada `.rs`.** Cada arquivo `.rs` do projeto tem um `.md` espelhado em `docs/` (ex: `src/kernel/main.rs` → `docs/kernel/main.rs.md`). O `.md` é atualizado junto com o código.
5. **Raiz limpa.** A raiz contém APENAS código-fonte, configuração e documentação. Binários (`kernel.elf`, `.iso`), staging de ISO, logs e `target/` vão exclusivamente para `build/` (e ficam fora do Git — ver `.gitignore`).
6. **Nada de código datado.** Rust estável (`rustc`/`cargo`), `x86_64-unknown-none`, Multiboot2 + GRUB. Dependências essenciais: `x86_64`, `spin`.
7. **Ultra-estabilidade no userland.** Memória compartilhada zero-copy via `memfd_create` + `mmap` (nunca enviar buffer de imagem via socket); kernel valida TODOS os ponteiros do userland e retorna `EFAULT` em vez de Page Fault (ex.: `buf=1`); shell e desktop são binários estáticos, nada de glibc dinâmica; desktop usa `epoll`/`poll` para dormir sem eventos.

## 3. Arquitetura de Pastas

```
OvsbOS-ORRA/
├── Cargo.toml            # crate do kernel (binário no_std)
├── Makefile              # clean / build / ISO — tudo joga em build/
├── build.rs              # monta boot.asm (nasm) e injeta na linkagem
├── Reboot.md             # este arquivo (bússola)
├── .cargo/config.toml    # target bare-metal + linker.ld
├── src/
│   ├── boot/             # boot.asm, linker.ld (herdados do Redondo)
│   ├── kernel/           # motor Rust: main.rs, memory.rs, process.rs, ...
│   └── drivers/          # mouse.rs, virtio_gpu.rs, serial.rs, ...
├── userland/             # Ring 3: apps/, shell/, x11/ (servidor X + Openbox)
│   ├── shell/            # terminal em C ou Zig (binário estático)
│   ├── x11/              # desktop X11 + WM leve Openbox (não Wayland)
│   └── apps/             # aplicativos futuros
├── docs/                 # documentação espelhada (um .md por arquivo de código)
└── build/                # TUDO que o compilador gera (gitignored)
    ├── kernel.elf
    ├── ovsbos-orra.iso
    └── iso/              # staging do grub-mkrescue
```

## 4. Padrão de Documentação (LLM Readable)

Leitura em cascata: (1) este `Reboot.md`, (2) o `.md` do arquivo em `docs/`, (3) links no `.md` para o resto.

### Template Obrigatório para CADA arquivo `.md`

```markdown
# [Nome do Módulo] - [Função]

**Caminho do Código:** `[src/kernel/main.rs]`
**Linguagem:** Rust
**Depende de:** [links para outros .md]
**É dependência de:** [links para quem usa este módulo]

## 📌 Responsabilidade
- O que este arquivo faz.

## ⚙️ Detalhes de Implementação
- Funções/estruturas principais.

## 🔗 Interligações
- **Conexão com Kernel:** ...
- **Conexão com Userland:** ...

## 💡 Notas e Débitos Técnicos
- O que falta / pendências.
```

## 5. Contratos Preservados (não quebrar)

- **Syscalls** (`exit`, `write`, `read`, `open`, `fb_info`, `fb_flush`, `yield`, ...): nomes, números e assinaturas do Redondo.
- **Userland**: `userland/shell/` e o desktop X11 rodam em **Ring 3** com a mesma GDT/TSS/IDT (vetor 0x80, DPL=3). O antigo `userland/compositor/` Wayland está pausado e não é mais o caminho. **Desktop X11 REAL (decisão 2026-12-03 20:46):** alvo é o **Xorg real + Openbox real** (ou FLWM, do Tiny Core, como fallback se o Openbox travar na pilha pango+cairo) — ver §6/§7 e `docs/desktop-x11-openbox.md`. O **servidor X11 mínimo nativo** (`userland/x11/`, subconjunto do protocolo X11 sobre socket Unix do kernel) é só **interino/teste**, não o alvo final.
- **Boot**: Multiboot2 + GRUB, kernel em `0x08000000`, entry `_start` (ASM) → `kmain` (Rust).

## 6. Roadmap (ordem estrita, bottom-up)

- [x] **Fase 1 (base):** boot + `kmain` Rust com Hello World no serial.
- [x] **Fase 2:** memória (free-list/heap com coalescência) e verificação da
      paginação do bootstrap. Validada no QEMU: `paginas: OK, heap mapeado: OK`
      e `heap OK (Box::new(42) @ 0x...)`.
- [x] **Fase 3:** syscalls e Ring 3 (IDT, TSS, context switch em Rust/ASM). Concluída em 2026-12-03 e validada no QEMU: `syscall_entry.asm` (alinhamento de pilha corrigido com `and rsp, -16` antes do call) e `star.rs` (STAR/LSTAR para a instrução `syscall`, modo Linux — ver §8) criados a partir da base da `orra`. Critério de pronto atendido: syscall de teste em Ring 3 funciona (`Fase 3 - syscall write OK`, `EFAULT OK (buf=1 -> -14)`, `Fase 3 - linux syscall OK`, `exit pid=3 code=0 found`, threads I1/C2 em round-robin). Todos os ponteiros do userland validados (`EFAULT`, nunca Page Fault; `user_range_ok` checa também o fim do intervalo, além do `buf < 4096` do Redondo).
- [x] **Fase 4:** drivers (mouse PS/2, virtio-gpu) em `src/drivers/*.rs`. Concluída em 2026-12-03 e validada no QEMU: PIC 8259 remapeado + IRQ1/IRQ12, mouse PS/2 com I/O i8042, virtio-gpu (1280x800, cursor HW) e VESA via Bochs DISPI (1024x768) como fallback; `mmap`/`ioctl(FB_FLUSH)` de `/dev/fb0` funcionam (ver PROGRESS.md).
- [x] **Fase 5:** userland básico no pipeline ORRA (shell + **BusyBox**) — shell `ovsb` em Ring 3 (ELF estático, pid=4, prompt `ovsb# `) e **BusyBox 1.35.0 musl estático** como ELF Linux no initramfs (`/bin/busybox` + 53 symlinks de applets). Concluída em 2026-12-03 23:12 e validada no QEMU (`build/serial-bb-full.log`): `busybox` (usage), `echo`, `ls /`, `ls /bin` (58 entradas), `cat /hello.txt`, `pwd`, `uname -a`, `sh -c /bin/ls`, `sh -c /bin/echo`, `sh -c pwd` — todos exit 0, sem EXC. Bugs corrigidos: `sysretl` → `sysretq` no stub Linux; restauração dos registradores do usuário antes do `sysret`; `copy_user_argv` com dois buffers (argv/envp); `do_write` aceitando fd 2 (stderr); loader seguindo symlinks e pulando PT_LOAD vazio; `vaddr_ok >= 0x00400000`; fix do `do_poll` (revents). Pendência conhecida: `busybox sh` interativo trava no `ESC[6n` — precisa de disciplina de linha TTY (Fase 6). O esqueleto X11 (servidor/WM/terminal) fica para a Fase 6.
- [ ] **Fase 6:** subsistema gráfico completo (**X11 REAL + Openbox real** — decisão 2026-12-03 20:46, substitui o servidor X11 mínimo nativo como alvo). Alvo: **Xorg real — CAMINHO LIMPO (decisão 2026-12-03 21:11, corrigida 2026-12-04): compilar o xorg-server 1.19.6 com musl estático** — **CORREÇÃO DE VERSÃO (2026-12-04 00:35): o usuário pediu 1.20.x como "última série com KDrive/Xfbdev", mas o 1.20.14 NÃO contém o Xfbdev** (verificado: `hw/kdrive/` só tem `ephyr`+`src`, sem `--enable-xfbdev` no configure; no pkgsrc, ao atualizar p/ 1.20.0 as opções `--disable-xfbdev`/`--disable-xfake` foram removidas). **A última série com Xfbdev é a 1.19.x** — o 1.19.6 tem `hw/kdrive/fbdev/` (`fbdev.c`, `fbinit.c`) e `--enable-xfbdev` no configure. Usar **1.19.6**. **Não baixar o Xfbdev.tcz do Tiny Core.** Compilar fora, como o BusyBox 1.35.0 — sem depender do carregador dinâmico glibc, que ainda não foi testado no ORRA. Depois: Xfbdev sobre `/dev/fb0` → **Openbox real 3.6.1** (ELF Linux estático musl, compilado fora, copiado para disk.img/initramfs) + terminal **xterm** (ou st). **Fallback, só se o Openbox travar na pilha pango+cairo: FLWM** (WM do Tiny Core Linux, baseado em FLTK, bem mais leve, sem glib/pango) — não trocar em silêncio: documentar o motivo em PROGRESS.md e Reboot.md. O **servidor X11 mínimo nativo** (`userland/x11/server.c` + `libx11` + WM/term) fica só como **interino/teste** — concluído e validado no QEMU em 2026-12-04 00:18 (servidor + WM + terminal + taskbar com botão da janela + teclado; bugs de socket/escalonador/rid_base resolvidos — ver PROGRESS.md §6). Já pronto na Fase 6: `epoll` (validado 2026-12-03 23:22) e disciplina de linha TTY (2026-12-03 23:23, com a pendência do ash travar após o DSR). Suporte a binário dinâmico (ET_DYN/PIE) adicionado ao loader em 2026-12-04 e testado no QEMU (o execve passa, mas o ld-musl gira em userspace sem syscalls — relocação incompleta; não bloqueia o Xfbdev estático). **Xfbdev 1.19.6 RODANDO (2026-12-04 01:46):** compilado musl estático (ET_EXEC, `-no-pie`, 3,5 MB), no initramfs como `/bin/Xfbdev`, comando `xfbdev` no shell; sobe e fica rodando no QEMU (sem fatal, sem exit, sem EXC), com lock file `/tmp/` (tmpfs novo), `/dev/tty0` + ioctls VT, sockets Unix (abstrato + filesystem), keymap XKB (xkeyboard-config 2.41 no initramfs) e desenho no framebuffer (confirmado via QMP). **Atualização 2026-12-04 05:34 — X fica em pé e keymap compila (exit 0):** causa raiz do crash no `Pclose` era o `linux_frame` global compartilhado (corrigido: frame por processo no PCB); cadeia de fixes do xkbcomp (setuid/setgid no-op, PATH no shell, `XKB_BIN_DIRECTORY=/bin`, diretórios VFS do XKB, `TMP_MAX_SIZE` 64K). **Atualização 2026-12-04 05:53–07:35 — dois bloqueadores:** (1) **display regrediu:** o screendump voltou a mostrar o padrão da Fase 4 mesmo com o X rodando; a memória do fb CONTÉM o stipple (prova via QMP `pmemsave` em `prints/xfbdev/2026-12-04-VALIDO-xorg-stipple-fb-memoria.png`); flush virtio (`TRANSFER+FLUSH`, re-`SET_SCANOUT`, leitura volátil) não restaura a captura. (2) **Openbox/st bloqueados:** binários prontos (static-PIE, `/bin/openbox` e `/bin/st`), comando `xstart` no shell, mas o pai user crasha com `EXC vec=6 rip=0x0` quando o X forka o xkbcomp (árvore de 3 níveis pai→X→xkbcomp; bug do scheduler/context-switch em investigação; fork+execve funciona com hello e BusyBox). Próximo: fix do scheduler (ou CR3 por processo) → `xstart` → Openbox + st em janelas. **Regra do desktop final (2026-12-03 23:58, usuário): os programas rodam NA JANELA quando tiver o WM** — com Openbox (ou FLWM) sobre o Xfbdev, os programas são clientes X em janelas gerenciadas pelo WM (barra de título, foco, mover/fechar), não em tela cheia direta no `/dev/fb0`. Vale p/ xterm/st, p/ o emulador Game Boy (versão X11/SDL ou frontend X11 próprio) e p/ qualquer outro programa gráfico. O modo direto no fb0 (GB atual, wallpaper) fica só como fallback/teste sem X, ou como plano de fundo. Teste de aceitação: Xfbdev + Openbox + pelo menos 2 janelas abertas (ex.: xterm + Game Boy), com barra de título, foco e mouse no screendump. só mandar screendump ao usuário quando for marco visual grande (primeiro Xorg real na tela, primeiro desktop Openbox/FLWM, primeiro xterm) — prints de rotina/debug não são enviados.
- [ ] **Fase 7 (nova, 2026-12-04 06:03 — pedido do usuário; começa SÓ DEPOIS do commit+push das fases atuais, sem avisar o início):** driver de vídeo com **aceleração** — virtio-gpu **virgl** (`VIRTIO_GPU_F_VIRGL`, `CTX_CREATE`, `RESOURCE_CREATE_3D`, `SUBMIT_3D`) + **DRM mínimo** no kernel (`/dev/dri/card0`, ioctls GEM/dma-buf/fence/KMS) + **Mesa com driver virgl** no userland, QEMU com **`virtio-gpu-gl-pci`**. Ordem: (a) terminar as fases atuais; (b) commit+push (OvsbK + OvsbOs) e avisar o usuário; (c) só depois começar esta fase, direto; (d) ao terminar, outro commit+push e avisar de novo. Sem push no meio de fase. **Critério de pronto no QEMU:** kernel negocia `VIRTIO_GPU_F_VIRGL` e cria contexto 3D (`CTX_CREATE` OK); cria recurso 3D (`RESOURCE_CREATE_3D` OK); submete um comando 3D (`SUBMIT_3D`) e o QEMU o executa sem erro; `/dev/dri/card0` responde aos ioctls DRM básicos (`DRM_IOCTL_VERSION`, `GEM_CREATE`, `GEM_MMAP`); e um cliente Mesa/virgl renderiza um quadro (triângulo limpo) legível de volta via dma-buf/GEM ou visível no display — sem EXC e sem travar o X. Contexto: o Redondo NÃO tinha aceleração (só 2D); o Mesa espera `/dev/dri/card0` com DRM/KMS, GEM, dma-buf, fences e driver virtio-gpu DRM — o ORRA hoje só tem `/dev/fb0` 2D. O fallback em software (llvmpipe/swrast) é mais próximo, mas ainda precisa de mais §8 (libs dinâmicas, threads, `/dev/dri` ou GBM em software). Se o virgl no QEMU host não estiver disponível (falta `virglrenderer`/GL no host), documentar o bloqueador exato e validar o máximo possível no kernel (negociação + contexto + recurso 3D) sem fingir renderização.

### 6.0 Módulos de lógica pura do Grupo 1 (validáveis em host)

Portados e validados contra o Zig (ground truth gravado em harness de host):

| Módulo | Estado | Validação |
| --- | --- | --- |
| `src/kernel/memory.rs` | portado | offsets de payload idênticos ao `memory.zig`; coalescência com 15×65535 em ordem inversa |
| `src/kernel/mouse.rs` | portado (lógica pura) | 6 casos + raw buffer idênticos ao `mouse.zig` |

Pendentes do Grupo 1: teclado (tabelas de scancode + máquina de estado),
processos (PCB/escalonador), syscalls (tabela/`path_eq`/errno), IDT (layout de
entrada) e `vesa_mmap` (checagem de janela).

## 6.1 Protocolo para LLMs

1. Ler este `Reboot.md`.
2. Ler o `.md` de `docs/` do arquivo que vai mexer.
3. Consultar `~/OvsbOs/Ovsb.Os-redondo` (e o antigo `~/OvsbOs`) como **referência lógica** — reescrever em Rust limpo, não copiar cegamente.
4. Não alterar contratos de syscall/ABI.
5. Atualizar o `.md` correspondente após cada mudança de código.

## 7. Decisões registradas em 2026-12-03

- Boot via GRUB (Multiboot2) é requisito; testar boot e Fases 1-2 antes da Fase 3.
- Desktop X11 + Openbox em vez de Wayland; XFCE descartado por ser pesado demais para começar.
- Escopo é só o kernel OvsbK, não o OvsbOs inteiro.
- Boot via GRUB validado no QEMU em 2026-12-03 (dois bugs corrigidos: `;` do NASM nos markers `B`/`K` e ISO sem El Torito por falta do `grub-pc-bin`).
- Fase 3 validada no QEMU em 2026-12-03 (ver §6).
- Fase 4 validada no QEMU em 2026-12-03 (ver §6): virtio-gpu 1280x800 e VBE/DISPI 1024x768, IRQ de teclado e mouse, screendumps em `build/screen-fase4.png` e `build/screen-vbe.png`.
- Fase 5 (shell + BusyBox) validada no QEMU em 2026-12-03 23:12 (ver §6 e PROGRESS.md): shell `ovsb` em Ring 3 + BusyBox 1.35.0 musl estático no initramfs; `echo`/`ls`/`cat`/`pwd`/`uname`/`sh -c` funcionando, exit 0, sem EXC. BusyBox é parte da Fase 5 (decisão do usuário): é o teste ideal do carregador ELF + compatibilidade Linux (§8).
- Progresso parte por parte em `PROGRESS.md` — o usuário quer ser avisado a cada marco concluído, com as novidades.
- **2026-12-03 20:44 — notificação na Fase 6:** o usuário quer ser avisado **a cada grande item feito** na Fase 6, não só quando a fase acabar. Cada item da Fase 6 é um marco separado (epoll, TTY, servidor X11, WM, terminal, integração, fechamento) — atualizar `PROGRESS.md` imediatamente a cada um.
- **2026-12-03 20:46 — MUDANÇA DE DECISÃO (substitui o servidor X11 mínimo nativo como alvo):** o usuário quer o **X11 REAL portado, com Xorg real e Openbox real** — ou um WM mais leve, como o do Tiny Core. Alvo novo da Fase 6, em ordem: (1) **Xorg real** (caminho preferido: Xfbdev/TinyX primeiro se o Xorg completo travar no KMS/DRM, mas o alvo declarado é o Xorg); documentar o que o Xorg precisa e o que falta no kernel (driver de vídeo xf86-video-fbdev sobre /dev/fb0 ou modesetting/KMS, input, sockets Unix, poll/epoll, memfd/SCM_RIGHTS, brk/mmap anônimo, fork/execve + ELF + initramfs, sinais, clock_gettime/nanosleep, VFS/dispositivos, udev/logind/VT switching ou substituto mínimo). (2) **Openbox real 3.6.1**, ELF Linux estático (musl), compilado fora e copiado para disk.img/initramfs, com sua cadeia (libX11/libxcb + pixman, fontconfig/freetype, pango + cairo + harfbuzz, glib-2.0, libxml2). (3) **Fallback, só se o Openbox travar na pilha pango+cairo: FLWM** — o WM do Tiny Core Linux, baseado em FLTK, bem mais leve que o Openbox, sem glib/pango. Não trocar em silêncio: documentar o motivo em PROGRESS.md e Reboot.md. (4) Terminal **xterm** (ou st) rodando sobre o Xorg real, com screendump no QEMU como prova. O **servidor X11 mínimo nativo** passa a ser só **interino/teste**, não o alvo final.
- **2026-12-03 21:11 — CAMINHO LIMPO (decisão do usuário, refina a 20:46):** compilar o **xorg-server 1.20.x com musl estático** (última série com KDrive/Xfbdev; o Xfbdev foi removido do upstream depois, commit 1b9f4123). **Não baixar o Xfbdev.tcz do Tiny Core.** Compilar fora, como foi feito com o BusyBox 1.35.0 — sem depender do carregador dinâmico glibc, que ainda não foi testado no ORRA. Depois: Xfbdev sobre `/dev/fb0` → Openbox real 3.6.1 (musl estático) → xterm/st. Fallback FLWM só se o Openbox travar na pilha pango+cairo.
- **2026-12-04 00:35 — CORREÇÃO DE VERSÃO (verificação do caminho limpo):** o **1.20.x NÃO contém o Xfbdev** — verificado no tarball 1.20.14 (`hw/kdrive/` só tem `ephyr`+`src`, sem `--enable-xfbdev`; no pkgsrc, ao atualizar p/ 1.20.0 as opções `--disable-xfbdev`/`--disable-xfake` foram removidas, ou seja, o Xfbdev saiu no ciclo 1.20, não depois). **A última série com Xfbdev é a 1.19.x** — o **1.19.6** tem `hw/kdrive/fbdev/` (`fbdev.c`, `fbinit.c`) e `--enable-xfbdev` no configure (10 ocorrências). **Usar xorg-server 1.19.6** para o caminho limpo. A intenção do usuário ("última versão com Xfbdev, musl estático") é atendida pelo 1.19.6; o 1.20.x não a atende (não há Xfbdev para compilar).

## 8. Compatibilidade Linux / Unix — como funciona

### 8.1 Dois modos de syscall

- **Modo nativo (existe no ORRA):** `int 0x80`, números próprios do Redondo
  (`1=exit`, `2=write`, `3=read`, `4=open`, `5=mmap`, `6=ioctl`, `7=close`,
  `8-11=socket/bind/listen/accept`, `15=unlink`, `17=yield`). Só para
  programas escritos para o OvsbOS, sem libc, geralmente estáticos.
- **Modo Linux (ainda não existe no ORRA, existia no Redondo):**
  camada `src/compat/linux/` que traduz números Linux para o kernel nativo.
  Entrada pela instrução `syscall` (não `int 0x80`), configurada pelos
  MSRs `STAR`/`LSTAR` — é daí que vem o `star.rs` da Fase 3.
  Exemplos de números Linux: `0=read`, `1=write`, `9=mmap`, `56=clone`,
  `57=fork`, `59=execve`, `257=openat`.

### 8.2 O que a camada Linux precisa ter

- **Tradução de syscalls:** receber o número Linux, validar os ponteiros
  (`EFAULT`, nunca Page Fault) e chamar a função nativa correspondente.
  Já existia no Redondo: `fork`/`execve`/`waitpid`, `clone3`, `epoll`,
  `timerfd`, `memfd_create`, `SCM_RIGHTS`, `mmap` com `MAP_SHARED`.
- **Carregador ELF (binfmt):** ler o ELF64, carregar os segmentos, montar
  pilha, `auxv` e entry point. Sem isso, um binário Linux nem começa.
- **Linker dinâmico:** `/lib64/ld-linux` carrega a glibc e as libs do
  programa. Binário estático dispensa isso; binário dinâmico precisa das
  libs junto.
- **VFS e dispositivos:** FAT32/ext2, PTY/TTY, `/dev/fb0`, relógio via RTC.

### 8.3 Como fica depois que a compatibilidade estiver pronta — o binário

Não é só colocar o arquivo e compilar dentro do OvsbOS. O OvsbOS não tem
compilador dentro dele. O fluxo é:

1. **Compilar fora, num Linux normal.** O arquivo é um **ELF x86-64** —
   o binário do programa que você quer rodar. Para o desktop, são dois
   principais: o servidor X (`Xorg`, ou um X mais leve) e o `openbox`.
   Você compila (ou baixa já compilado) num Linux comum, de preferência
   estático para começar.
2. **Colocar o ELF no disco do OvsbOS.** Copiar o binário — e, se for
   dinâmico, as libs dele — para a imagem de disco (`disk.img`, FAT32/ext2)
   ou para o initramfs que o kernel monta no boot.
3. **Dar boot no OvsbOS via GRUB.** O kernel sobe, monta o disco e o
   initramfs.
4. **Rodar com `execve`.** O shell (ou o init) chama `execve` com o caminho
   do ELF, por exemplo `/BIN/Xorg` ou `/BIN/openbox`. O carregador ELF lê
   o arquivo, o linker dinâmico carrega as libs, e o programa começa em
   Ring 3.
5. **O programa faz syscalls Linux normalmente.** O kernel traduz cada
   uma para o nativo, valida ponteiros e devolve o resultado. O X fala
   com o framebuffer via `mmap` de `/dev/fb0`, o Openbox fala com o X via
   socket Unix, e os dois usam `poll`/`epoll` para dormir sem eventos.

Resumindo: o nome que você estava procurando é **ELF** — o arquivo
binário Linux x86-64, como `Xorg` e `openbox`. Você não compila ele no
OvsbOS; você traz ele já compilado de um Linux normal e o kernel só
carrega e traduz as syscalls dele.
