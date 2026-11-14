# Syscalls — ABI nativa via `int 0x80`

**Caminho do Código:** `[src/kernel/syscall.zig]`
**Linguagem:** Zig 0.17 (freestanding)
**Depende de:** [process.zig](process.zig.md) (processo atual, scheduler), [isr_entry.S](isr_entry.S.md) (frame), [keyboard.zig](../drivers/keyboard.md) (stdin), [vesa.c](../drivers/vesa.md) (mmap/flush de /dev/fb0)
**É dependência de:** [idt.zig](idt.zig.md) (vetor 0x80), [main.zig](main.zig.md)

## 📌 Responsabilidade

- Despachar syscalls nativas do OvsbOS vindas do Ring 3 (`int 0x80`) e escrever o retorno no frame de interrupção.

## ⚙️ Detalhes de Implementação

- **ABI:** `rax=número, rdi/rsi/rdx/r10/r8/r9=args`, retorno em `rax` (negativo = `-errno`).
- **Números (nativos do Redondo):**
  - `1=exit(code)` — marca PCB `ZOMBIE` e chama `scheduler()`.
  - `2=write(fd,buf,count)` — só `fd==1` (serial COM1), limitado a 4096 bytes; outros fd → `-9`.
  - `3=read(fd,buf,count)` — só `fd==0` (stdin do teclado i8042). Faz `keyboard_poll()` e `process.scheduler()` até haver byte ou `'\n'`.
  - `4=open(path,flags)` — sem FS; `/dev/fb0` aloca fd `FD_FB0`, senão `-2` (ENOENT).
  - `5=mmap(addr,len,prot,flags,fd,off)` — em fd `FD_FB0`, chama `vesa_mmap` e devolve o VA do scanout; falha → `0`.
  - `6=ioctl(fd,cmd,arg)` — em fd `FD_FB0` e `cmd==FB_FLUSH (0x4601)`, chama `vesa_flush()` (dirty-flag do userland); senão `-25`/`-38`.
  - `7=close(fd)` — fecha fd (stdin/stdout/stderr fixos).
  - `8=socket()` / `9=bind()` / `10=listen()` / `11=accept()` — stubs Wayland (bind/listen aceitam; accept → `-1` sem cliente).
  - `15=unlink(path)` — aceita (sem FS).
  - `17=yield()` — só `process.scheduler()`; **não** flushe o framebuffer.
- `Frame` (extern): espelha os pushes de [isr_entry.S](isr_entry.S.md) — `r15..rax, vector` a partir do `rsp`.
- `syscall_dispatch(frame)` (`export`, chamado pelo stub): loga `SC<n>`, despacha, grava `frame.rax`.
- `do_exit`: marca o PCB como `ZOMBIE`, loga `exit pid=N code=C`, chama `scheduler()` (nunca retorna — o `context_switch` salta para o próximo processo RUNNING).
- `isr_default(frame)` (`export`): exceções sem handler → loga `EXC vec=N` e `hlt` em loop.
- Trace de diagnóstico: `SC<n>` por syscall.

> Os números são **nativos do Redondo** (kernel puro, sem Linux — ver `Reboot.md` §2.5). A camada `src/compat/linux/` (binfmt/ABI Linux) ainda não existe; virá depois.

## 🔗 Interligações

- **Conexão com Kernel:** [process.zig](process.zig.md) (`current_pid`, `find_pid`, `scheduler`); [idt.zig](idt.zig.md) mapeia o vetor 0x80 para o stub.
- **Conexão com Userland:** `userland/apps/ovsb_shell/main.c` e `userland/compositor/main.c` usam `int $0x80` sem libc.
- **Linkagem:** compilado dentro de `main.o` — **objeto único** (ver [main.zig](main.zig.md)).

## 💡 Notas e Débitos Técnicos

- Sem validação de ponteiros do userland (buf do `write` e `info` do `fb_info` são lidos crus).
- Sem FS/FD table: `open`/`close` retornam erro.
- Polling redundante: `do_read` também faz `scheduler()` no loop, mantendo compatibilidade quando o Ring 3 for o único processo ativo.
