# VirtIO GPU - Cursor por hardware

**Caminho do Código:** `[src/kernel/virtio_gpu.c]` / `[src/kernel/virtio_gpu.h]`
**Linguagem:** C (freestanding)
**Depende de:** `[mouse.zig](mouse.md)` (estado inicial e movimento), `[serial.c](serial.c.md)` (log mínimo)
**É dependência de:** `src/kernel/main.zig` (inicialização), `src/drivers/mouse.zig` (`virtio_gpu_cursor_move`)

## 📌 Responsabilidade

- Fazer discovery do dispositivo virtio-gpu PCI (`0x1AF4:0x1050`) pelo transporte moderno (capabilities 1/2).
- Inicializar controlq (vq 0) e cursorq (vq 1) quando o dispositivo expõe pelo menos 2 filas.
- Criar:
  - scanout 2D (`resource_id=1`),
  - recurso do cursor 64x64 (`resource_id=2`),
  usando backing guest, transferência e comandos com `VIRTIO_GPU_FLAG_FENCE`.
- Enviar `UPDATE_CURSOR` na inicialização e `MOVE_CURSOR` quando o mouse PS/2 muda de posição. O GPU desenha o cursor; não existe desenho em framebuffer VESA.

## ⚙️ Detalhes de Implementação

- **Transporte:** config space via portas 0xCF8/0xCFC; BAR virtio é remapeado por 2 páginas de 2 MB na janela supervisor da PD identity-map (`pd_table[510..511]`), para KVM usar o GPA correto.
- **Backend QEMU:** para validar visualmente, use `-display sdl`. O cursor por hardware do virtio-gpu funciona, mas o backend GTK tem bugs conhecidos de renderização de cursor de hardware. O kernel está correto.
- **Features/status:** padrão 0x14 (device status) e 0x0F (DRIVER_OK) do driver antigo, já validado em QEMU.
- **Queues:** controlq e cursorq com `vq_init` somente após a outra estar pronta; transporte `vq_fire` para comandos do cursor (fire-and-forget com reciclagem).
- **Scanout:** `GET_DISPLAY_INFO` na controlq; recurso 1, attach e `SET_SCANOUT`, para que o QEMU desenhe o cursor sobre uma tela real.
- **Cursor arm:** recurso 2 (`RESOURCE_CREATE_2D`, attach, transfer com fence), `UPDATE_CURSOR` inicial com hotspot (0, 0).
- **Movimento:** `virtio_gpu_cursor_move(x, y)` faz clamp nos limites da tela, deduplica coordenadas e envia `MOVE_CURSOR` para a cursorq.
- **Saídas relevantes:** `CURSOR_CREATE_2D ok`, `CURSOR_ATTACH ok`, `CURSOR_TRANSFER ok`, `UPDATE_CURSOR sent`, `MOVE_CURSOR x= y=` e `cursor HW ok`.

## 🔗 Interligações

- **Conexão com PS/2:** `src/drivers/mouse.zig` chama `virtio_gpu_cursor_move()` no fim de `apply_packet()`; `mouse_get_state()` continua disponível para userland.
- **Conexão com Kernel:** `src/kernel/main.zig` chama `virtio_gpu_init(mouse_x, mouse_y)` após `mouse_init()` e antes de `enter_userland()`.
- **Conexão com Userland:** `SYS_FB_INFO` / `SYS_FB_FLUSH` / `SYS_YIELD` em `src/kernel/syscall.zig` expõem o scanout ao compositor/shell (addr, width/height/pitch) e o flush sincroniza comandos antes da camada Ring 3.
- **Flush:** `virtio_gpu_scanout_flush()` envia `TRANSFER_TO_HOST_2D` e `RESOURCE_FLUSH` com fence; é chamado por `SYS_FB_FLUSH` após o compositor/shell atualizar pixels.

## 💡 Notas e Débitos Técnicos

- `GET_DISPLAY_INFO` pode devolver resoluções acima de 1280x800; o projetor de teste é limitado para 1280x800 e falha sem cursor em modos maiores.
- MMIO mapeia apenas a primeira janela de 4 MB do BAR; as capabilities usadas pelo QEMU estão nessa região.
- O `WAIT` de responses na controlq usa timeout poll; com delays muito longos, o log mostra `vq_wait timeout` e o cursor fica desabilitado sem derrubar o boot.
- O update cursor esta sob fence flag, mas o envio em `cursorq` continua fire-and-forget (sem uma resposta de sucesso garantida pela spec).
