# Prints do projeto OvsbOS-ORRA

Todos os screenshots do QEMU, organizados por fase/marco. Todos os arquivos
aqui são **PNG de verdade** (os originais do QEMU são Netpbm/PPM com extensão
`.png` — 3 MB cada — e foram convertidos com PIL; os originais continuam em
`build/` como artefato de trabalho dos testes).

**Como ler:** arquivos com `VALIDO` no nome são prova válida do marco
(o que está na tela é o que o teste afirma). Arquivos com `debug` são só
registro/debug — mostram outra coisa (geralmente o padrão da Fase 4) e NÃO
provam o marco da pasta.

**Os 3 prints para ver primeiro (ao acordar):**
1. `gameboy/2026-12-04-VALIDO-gb-dmg-acid2.png` — o rosto do teste `dmg-acid2`
   no emulador Game Boy (verde DMG, pixel-exato).
2. `xfbdev/2026-12-04-VALIDO-xorg-stipple-retro.png` — o stipple `-retro` do
   Xorg real (Xfbdev 1.19.6) em tela cheia (captura via screendump, 02:27).
   **Atualização 2026-12-04 05:53:** o screendump regrediu (volta a mostrar
   o padrão da Fase 4 mesmo com o X rodando), mas a memória do framebuffer
   CONTINUA com o stipple — ver `xfbdev/2026-12-04-VALIDO-xorg-stipple-fb-memoria.png`
   (dump direto da memória do fb via QMP `pmemsave`, prova atual de que o X desenha).
3. `png-wallpaper/2026-12-04-VALIDO-wallpaper-png.png` — o wallpaper PNG
   decodificado (gradiente + círculo amarelo).

## boot/
| arquivo | data | o que mostra | prova? |
|---|---|---|---|
| `2026-12-03-grub.png` | 2026-12-03 20:50 | Menu do GRUB (Multiboot2) antes do boot | sim (boot via GRUB) |
| `2026-12-03-vbe.png` | 2026-12-03 20:50 | Modo VESA inicial | registro |
| `2026-12-03-boot-inicial-1.png` | 2026-12-03 20:17 | Tela inicial do boot (preta, texto) | registro |
| `2026-12-03-boot-inicial-2.png` | 2026-12-03 20:17 | Tela inicial do boot (preta, texto) | registro |

## fase3/
Vazia — a Fase 3 (IDT/TSS/syscall) foi validada só pelo log serial
(`build/serial-fase3.log`: `Fase 3 - syscall write OK`, `EFAULT OK`,
round-robin). Não há screenshot dessa fase.

## fase4/
| arquivo | data | o que mostra | prova? |
|---|---|---|---|
| `2026-12-03-fase4-padrao-fb.png` | 2026-12-03 20:47 | Padrão de teste do framebuffer (16 blocos coloridos, 1280×800) via virtio-gpu | sim (Fase 4: fb + mouse + teclado) |

## fase5/
| arquivo | data | o que mostra | prova? |
|---|---|---|---|
| `2026-12-03-fase5-shell.png` | 2026-12-03 21:15 | Shell `ovsb#` no framebuffer | sim |
| `2026-12-03-busybox.png` | 2026-12-03 22:44 | BusyBox rodando (`ls`, etc.) | sim |
| `2026-12-03-busybox-2.png` | 2026-12-03 22:48 | BusyBox (segunda captura) | sim |

## x11-interino/ (servidor X11 mínimo nativo — NÃO é o Xorg real)
| arquivo | data | o que mostra | prova? |
|---|---|---|---|
| `2026-12-04-x11-interino-desktop.png` | 2026-12-04 00:03 | Desktop interino: fundo + taskbar + janela do terminal | sim (interino) |
| `2026-12-04-x11-interino-terminal.png` | 2026-12-04 00:03 | Terminal do interino | sim (interino) |
| `2026-12-04-x11-interino-run-echo.png` | 2026-12-04 00:03 | `run echo oi-x11` no terminal interino | sim (interino) |

## xfbdev/ (Xorg real 1.19.6)
| arquivo | data | o que mostra | prova? |
|---|---|---|---|
| `2026-12-04-VALIDO-xorg-stipple-retro.png` | 2026-12-04 02:27 | **Stipple `-retro` (xadrez preto/branco) do Xfbdev em tela cheia** — 1.017.600 px diferentes da Fase 4 | **sim — primeiro print válido do Xorg real** |
| `2026-12-04-VALIDO-xorg-stipple-fb-memoria.png` | 2026-12-04 05:53 | **Stipple `-retro` em tela cheia, capturado DIRETO da memória do framebuffer** (QMP `pmemsave` em `0x9e5f1b8`, convertido p/ PNG) — 767.917 px pretos / 255.973 px brancos. Prova atual de que o X desenha: o screendump regrediu (mostra Fase 4) depois que o X passou a ficar em pé, mas o fb tem o stipple | **sim — prova de que o X desenha (via memória do fb)** |
| `2026-12-04-xorg-stipple-xkm.png` | 2026-12-04 02:29 | Mesmo stipple (teste com keymap pré-compilado) | sim (mesmo marco, X morreu depois no XKB) |
| `2026-12-04-xorg-stipple-xkbcomp.png` | 2026-12-04 02:32 | Mesmo stipple (teste com xkbcomp no initramfs) | sim (mesmo marco, X morreu depois no XKB) |
| `2026-12-04-xorg-stipple-xkbcomp-2.png` | 2026-12-04 02:36 | Mesmo stipple (segunda tentativa xkbcomp) | sim (mesmo marco) |
| `2026-12-04-debug-xfbdev*.png` (25 arquivos) | 2026-12-04 00:47–01:46 | Série de debug da primeira noite do Xfbdev — **todas mostram o padrão da Fase 4**, não o X (o refresh do display ainda não funcionava) | **não — só registro/debug** |
| `2026-12-04-debug-first-run.png` | 2026-12-04 01:46 | "Primeira rodada" do Xfbdev — ainda mostra o padrão antigo | não |
| `2026-12-04-debug-fix-tentativa-1.png` | 2026-12-04 02:19 | Tentativa 1 do fix de flush — ainda o padrão antigo | não |
| `2026-12-04-debug-fix-tentativa-2.png` | 2026-12-04 02:26 | Tentativa 2 (EAGAIN) — ainda o padrão antigo, X morreu com GPF | não |
| `2026-12-04-debug-memoria-fb.png` | 2026-12-04 02:21 | Captura do teste via QMP (pmemsave) — padrão antigo no screendump, stipple na memória do guest | não (diagnóstico) |
| `2026-12-04-debug-cb.png` / `2026-12-04-debug-dn.png` | 2026-12-04 01:28 / 01:44 | Capturas avulsas da sessão de debug do Xfbdev — padrão Fase 4 | não |

## openbox/
Vazia — o Openbox real 3.6.1 ainda não rodou. O binário está pronto
(static-PIE 8.386.600 bytes, `/bin/openbox` no initramfs) e o st também
(static-PIE 2.304.400 bytes, `/bin/st`). Bloqueador atual (2026-12-04
07:35): o comando `xstart` (shell) forka X+openbox+st, mas o processo pai
crasha com `EXC vec=6 rip=0x0` quando o X forka o xkbcomp (árvore de 3
níveis pai→X→xkbcomp; bug do scheduler/context-switch, em investigação —
ver `PROGRESS.md`, seção da noite 2026-12-04 04:50–07:35). O display do
screendump também regrediu (ver `xfbdev/` acima).

## gameboy/
| arquivo | data | o que mostra | prova? |
|---|---|---|---|
| `2026-12-04-VALIDO-gb-dmg-acid2.png` | 2026-12-04 02:52 | **Emulador Game Boy (Peanut-GB): o rosto do `dmg-acid2`, verde DMG, `HELLO WORLD!` + `dmg-acid2 by Matt Currie`, LCD 160×144 escalado 5×** | **sim — CPU+PPU corretos, pixel-exato** |

## png-wallpaper/
| arquivo | data | o que mostra | prova? |
|---|---|---|---|
| `2026-12-04-VALIDO-wallpaper-png.png` | 2026-12-04 02:52 | **Wallpaper PNG decodificado (stb_image): gradiente azul + círculo amarelo + `OvsbOS ORRA` / `wallpaper PNG - 1280x800`** | **sim — pixel-idêntico ao PNG de origem** |

## Notas
- Todos os prints são 1280×800 (exceto `boot/2026-12-03-grub.png`,
  1024×768, e os de boot inicial).
- Os originais PPM (3 MB cada) continuam em `build/` (artefato de
  trabalho; `build/` é ignorado pelo git). A raiz do repo não tem mais
  nenhum `.png` solto.
- Logs de cada teste: `build/serial-*.log` (ex.: `serial-gb-acid2.log`,
  `serial-xf-tickonly.log`, `serial-wallpaper.log`, `serial-bb-regress2.log`).
