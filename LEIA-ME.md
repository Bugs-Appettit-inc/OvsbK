# OvsbOS-ORRA — pacote da manhã (atualizado 2026-12-04)

## O que tem aqui
- `ovsbos-orra.iso` — ISO bootável (GRUB Multiboot2). Rode com:
  `qemu-system-x86_64 -m 1024 -vga virtio -display none -serial stdio -cdrom ovsbos-orra.iso -boot d`
  No prompt `ovsb#`, digite `xstart` (X + openbox + st).
- `PROGRESS.md` — diário do projeto (marcos, causas raiz, bloqueadores).
- `Reboot.md` — roadmap, contratos e decisões (inclui a Fase 7 nova).
- `prints/` — prints PNG de verdade, por fase/marco.
- `logs/` — logs seriais finais (QEMU).

## O que ficou pronto nesta leva (Stage A)
- **Openbox + st RODANDO:** `desktop iniciado (X + openbox + st, orfaos)`,
  sem crash. O st desenha o terminal no fb e aceita teclado
  (`prints/openbox/2026-12-04-desktop-st-funcional.png`).
- **Bloqueador do scheduler resolvido:** era `tmp_link` copiando
  64 KB na stack de kernel (não era o scheduler).
- **pty** (`/dev/ptmx`), **chmod** (erro 1777 sumiu), **dup2** (FD_STD),
  socket write bloqueante, virtqueue robusto, `vq_wait` fail-fast.
- **BusyBox** continua OK (regressão validada).

## O que ficou pendente (e por quê)
- **Display/screendump:** o TRANSFER trava após o Pclose; o screendump
  mostra o padrão da Fase 4, mas o fb CONTÉM o desktop (prova via
  `pmemsave` em `prints/openbox/`). Causa raiz não isolada.
- **Barra de título do openbox:** não confirmada visualmente (a janela
  do st funciona, mas sem decoração visível ainda).
- **Relógio real** (`clock_gettime`/`nanosleep`), **som** (sem driver),
  **ash** após DSR — pendências conhecidas, documentadas.
- **Push no GitHub BLOQUEADO por autenticação:** `fatal: could not read
  Username for 'https://github.com'` (sem credencial git p/ HTTPS).
  Commits locais prontos (`c932f83` kernel, `4efa8d1` os). Para
  completar: configurar a autenticação (`gh auth login` ou remote SSH)
  e `git push origin main`. O push do OS p/ o OvsbOs precisa do remote.
- **Fase 7 (virgl + DRM + Mesa) NÃO iniciada:** por ordem do usuário,
  só começa DEPOIS do commit+push. Aguardando o push.
- **Tobu Tobu Girl:** PAUSADO, aguardando autorização explícita.

## O que ver primeiro
1. `prints/openbox/2026-12-04-desktop-st-funcional.png` — o terminal st
   funcionando (prompt `ovsb#`, comando `echo hi`, resposta do shell).
2. `prints/gameboy/2026-12-04-VALIDO-gb-dmg-acid2.png` — Game Boy.
3. `prints/png-wallpaper/2026-12-04-VALIDO-wallpaper-png.png` — PNG.
