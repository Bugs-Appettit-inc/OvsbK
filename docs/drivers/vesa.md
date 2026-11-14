# Driver VESA/framebuffer (`vesa.c`)

**Caminho do Código:** `src/drivers/vesa.c`
**Linguagem:** C (freestanding)
**Depende de:** [virtio_gpu.md](virtio_gpu.md) (scanout do host)
**É dependência de:** [syscall.zig.md](../kernel/syscall.zig.md) (`open`/`mmap`/`ioctl` de `/dev/fb0`)

## 📌 Responsabilidade

- Expor o framebuffer ao userland como dispositivo `/dev/fb0` (mmap + ioctl), sem o kernel desenhar.
- `vesa_init(mb_info)`: liga o driver ao scanout do virtio-gpu (`virtio_gpu_scanout_addr/width/height`).
- `vesa_mmap(...)`: devolve o endereço do buffer 1280×800 (identity-mapped) para o processo.
- `vesa_flush()`: chama `virtio_gpu_scanout_flush()` (TRANSFER_TO_HOST + RESOURCE_FLUSH) — só quando o userland pede via `ioctl(FB_FLUSH)`.

## ⚙️ Detalhes de Implementação

- Janela de 4 MB (`FB_WINDOW_SIZE`); aceita requests do userland até esse limite.
- Não depende da tag framebuffer do Multiboot2 (o virtio-gpu não expõe VBE no GRUB); o scanout é o buffer do driver.
- Flush é explícito: `do_yield` **não** flushe — o compositor/shell usam dirty-flag.

## 🔗 Interligações

- **Conexão com Kernel:** `syscall.zig` (`do_open`/`do_mmap`/`do_ioctl`), `virtio_gpu.c` (scanout).
- **Conexão com Userland:** `userland/compositor/main.c` e `userland/apps/ovsb_shell/main.c` (mmap + `FB_FLUSH`).

## 💡 Notas e Débitos Técnicos

- Display real do QEMU virtio-gpu pode ser 1024×768; o buffer é 1280×800 (userland assume 1280×800).
- Sem ioctl de resolução/pitch — userland usa constantes.
