# Keyboard PS/2 - Driver de entrada básico

**Caminho do Código:** `[src/drivers/keyboard.zig]`
**Linguagem:** Zig 0.17
**Depende de:** portas i8042 `0x60/0x64`, buffer circular local.
**É dependência de:** `src/kernel/syscall.zig` (`SYS_read`), `src/kernel/main.zig` (polling das threads) e `userland/apps/ovsb_shell/main.c`.

## 📌 Responsabilidade

- Inicializar o teclado no controlador i8042 e traduzir scan codes Set 1 para ASCII.
- Bufferizar caracteres para leitura por `SYS_read` do kernel.
- Não consumir bytes do mouse: só lê quando o status indica saída e `STATUS_AUX == 0`.

## ⚙️ Detalhes de Implementação

- `keyboard_init()` lê/escreve o byte de configuração (`config | 0x03`) e envia `0xAB` (enable keyboard).
- `keyboard_poll()` faz polling não bloqueante, trata prefixo `0xE0`, release (`0x80`), shift e ctrl.
- `keyboard_available()`/`keyboard_pop()` expõem FIFO para a syscall.
- O buffer mantém 256 bytes; perda sob enchimento é silenciosa para Fase 5.

## 🔗 Interligações

- **Conexão com Kernel:** `syscall.zig` importa `../drivers/keyboard.zig` e chama `keyboard_poll()` em `do_read`; `main.zig` também chama `keyboard_poll()` nas threads cooperativas para que o `SYS_read` ceda ao scheduler.
- **Conexão com Userland:** a shell lê stdin via syscall `3` e usa o buffer.

## 💡 Notas e Débitos Técnicos

- Se o teclado não estiver presente, o polling é um no-op e não pode bloquear boot.
- Não há validação de entrada virtual (AltGr, numpad extended, chaves mortas).
