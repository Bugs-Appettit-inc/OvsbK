# busybox.md - BusyBox 1.35.0 musl estático (Fase 5)

**Caminho do Código:** `userland/busybox/busybox` (binário), `userland/build/busybox` (cópia p/ initramfs), `src/kernel/initramfs.rs` (tabela `LINKS`, 53 symlinks), `userland/Makefile` (regra `build/busybox`)
**Linguagem:** C (binário pré-compilado, ELF Linux x86-64 estático)
**Depende de:** [elf.rs](../../compat/linux/elf.rs.md) (carregador ELF), [syscalls.rs](../../compat/linux/syscalls.rs.md) (tradutor Linux→nativo), [initramfs.rs](../../kernel/initramfs.rs.md) (`/bin/busybox` + symlinks), [syscall_entry.asm](../../kernel/syscall_entry.asm.md) (stub `syscall` + `sysretq`)
**É dependência de:** Fase 5 (teste do carregador ELF + compatibilidade Linux, Reboot.md §8)

## 📌 Responsabilidade
- BusyBox 1.35.0 como ELF Linux x86-64 estático (musl), o teste ideal do carregador ELF + compatibilidade Linux (§8): se o BusyBox roda, qualquer ELF Linux estático roda.
- Applets usados: `sh` (ash), `ls`, `cat`, `echo`, `pwd`, `uname` e os 53 symlinks em `/bin` (ver `initramfs.rs`).

## ⚙️ Detalhes de Implementação
- **Binário:** obtido de `https://www.busybox.net/downloads/binaries/1.35.0-x86_64-linux-musl/busybox` (a 1.37.0 retornou 404). 1.131.168 bytes, ELF 64-bit LSB, x86-64, estaticamente linkado, stripped, EXEC, entry 0x4038b1, LOAD R-E em 0x400000 (memsz 0x111620) e LOAD RW em 0x711fe0 (memsz 0x1ffd). Testado no host Linux: `./busybox` imprime o banner; `./busybox sh -c 'echo host-ok'` → `host-ok`; `./busybox ls /` funciona.
- **Fluxo (Reboot.md §8):** compilado fora, num Linux normal → copiado para `userland/busybox/busybox` → `userland/Makefile` copia para `userland/build/busybox` → `initramfs.rs` faz `include_bytes!` como `/bin/busybox` → boot via GRUB → shell `ovsb` faz `fork`+`execve("/bin/busybox")` → BusyBox roda em Ring 3 via syscalls Linux traduzidas.
- **Symlinks:** tabela `LINKS` em `initramfs.rs` com 53 applets (sh, ash, ls, cat, echo, cp, mv, rm, mkdir, rmdir, pwd, uname, env, true, false, sleep, ps, test, touch, clear, hostname, date, whoami, id, head, tail, wc, grep, find, vi, less, more, dmesg, mount, umount, free, uptime, kill, su, login, chmod, ln, which, xargs, sed, awk, tar, gzip, printf, seq, yes, basename, dirname) — todos apontando para `/bin/busybox`.
- **Comando `busybox` no shell `ovsb`** (`userland/shell/main.c`): tokeniza por espaços (max 16 args), `fork` → filho `execve("/bin/busybox", argv)` → pai `waitpid` (o shell sobrevive; diferente de `hello`/`linux`, que fazem execve direto e substituem o shell).
- **Como o BusyBox escolhe o applet:** pelo basename de `argv[0]` (ex.: `/bin/ls` → `ls`) ou por `argv[1]` quando `argv[0]` é `busybox`. Por isso o `argv[0]` correto no `execve` é essencial (ver bug 3 abaixo).
- **stderr:** o bare `busybox` escreve o usage no fd 2 (stderr) — o `do_write` aceita fd 2 no serial (ver bug 4).

## 🔗 Interligações
- **Conexão com Kernel:** roda só via syscalls Linux traduzidas (`syscalls.rs`) + carregador ELF (`elf.rs`) + stub `syscall` (`syscall_entry.asm`).
- **Conexão com Userland:** é o userland de teste da Fase 5; o shell `ovsb` o invoca por `fork`+`execve`.

## 💡 Notas e Débitos Técnicos
- **Validado no QEMU 2026-12-03 23:12** (`build/serial-bb-full.log`, sem EXC): `busybox` (usage), `echo`, `ls /`, `ls /bin` (58 entradas), `cat /hello.txt`, `pwd`, `uname -a`, `sh -c /bin/ls`, `sh -c /bin/echo`, `sh -c pwd` — todos exit 0.
- **Bugs reais corrigidos para ele funcionar** (ver `PROGRESS.md` §5): `sysretl`→`sysretq`; restauração de registradores antes do `sysret`; `copy_user_argv` com dois buffers (argv/envp); `do_write` aceitando fd 2; loader seguindo symlinks e pulando PT_LOAD vazio; `vaddr_ok >= 0x00400000`; fix do `do_poll`.
- **Pendência conhecida:** `busybox sh` interativo trava no `ESC[6n` (DSR) — precisa de disciplina de linha TTY (modo raw + resposta ao `ESC[6n`), Fase 6. Não usar o atalho TCGETS→`-ENOTTY` (testado, piora).
- **Fallback:** `busybox-static` 1:1.36.1-6ubuntu3.1 disponível no apt (não instalado) caso o binário musl oficial falhe.
