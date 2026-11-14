# Mouse PS/2 - Driver de entrada

**Caminho do Código:** `[src/drivers/mouse.zig]`
**Linguagem:** Zig 0.17
**Depende de:** `builtin`, inline `asm volatile` sem dependências externas.
**É dependência de:** `src/drivers/virtio_gpu.c` (cursor HW), `src/kernel/main.zig`.

## 📌 Responsabilidade

- Inicializar o controlador PS/2 i8042 e o dispositivo auxiliar (port 0x64/0x60).
- Interpretar pacotes PS/2 de 3 bytes e manter a posição absoluta do mouse (`mouse_x`/`mouse_y`), os botões, a presença do dispositivo e o contador de overflow.
- Expor:
  - `mouse_init()` — inicializa com timeouts; sem dispositivo, `mouse_present == false`;
  - `mouse_poll()` — consome todos os bytes AUX disponíveis;
  - `mouse_process_byte(byte)` — decodifica um byte;
  - `mouse_read()` — remove um byte cru de um buffer circular;
  - `mouse_get_state()` — retorna `x`, `y`, botões, overflow e presença;
  - `mouse_status()` — retorna o registrador de status do controlador.
- Posições são limitadas a `SCREEN_WIDTH = 1280` e `SCREEN_HEIGHT = 800`, enquanto o eiro Y usa sinal invertido (`y -= dy`) para coordenadas de tela.

## ⚙️ Detalhes de Implementação

- O status do controlador indica:
  - bit 0 (`STATUS_OUTPUT`) — há um byte no buffer de saída;
  - bit 1 (`STATUS_INPUT_EMPTY`) — o buffer de entrada está pronto para escrita;
  - bit 5 (`STATUS_AUX`) — o byte de saída pertence ao mouse.
- `mouse_init()`:
  - escreve `0xA8` para habilitar a segunda porta do i8042;
  - lê a configuração via `0x20`, restaura com `0x60`, preservando os bits e habilitando a IRQ do mouse (`| 0x02`);
  - envia `0xD4` antes de cada comando AUX;
  - executa reset `0xFF` (ACK `0xFA`, self-test `0xAA`, ID), defaults `0xF6` e enable stream `0xF4` (ACK `0xFA`);
  - drena até 16 bytes AUX obsoletos antes/depois da inicialização.
- `mouse_process_byte()` usa bit 3 como sincronizador, descarta pacotes com bits 6/7 de overflow e faz sign-extension usando os bits 4/5:
  - `dx = x_byte - 256` se o bit 4 estiver ativo;
  - `dy = y_byte - 256` se o bit 5 estiver ativo.
- Os bits de botão são `0=left`, `2=right`, `4=middle`.
- `mouse_poll()` é não bloqueante de output: se não houver dados ou o byte não for AUX, ela para sem consumir bytes de teclado.

## 🔗 Interligações

- **Conexão com Kernel:** `src/kernel/main.zig` chama `mouse_init()` antes de `process.enter_userland()`. `enter_userland` nunca retorna, então um `mouse_init()` depois dele seria código morto.
- **Conexão com PS/2/HW cursor:** após aplicar um pacote completo, o driver chama `virtio_gpu_cursor_move(x, y)`; `mouse_get_state()` continua disponível para userland. O polling é chamado pelas threads cooperativas do kernel.

## 💡 Notas e Débitos Técnicos

- O driver usa polling porque o kernel ainda não tem PIC/PIT nem um timer de input; a IRQ12 do i8042 não é o método de interrupção pretendido para esta fase.
- Apenas PS/2 é suportado; USB HID/`usb-tablet` não é atendido.
- O buffer circular de 256 bytes descartará o byte mais recente quando estiver cheio.
- `mouse_init()` não registra motivo detalhado da falha na serial; `mouse_present` é a fonte da verdade.
