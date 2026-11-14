// OvsbOS Redondo - Inicialização de drivers (Fase 4/5).
// Responsabilidade: agrupa a inicialização dos drivers de hardware,
// expondo uma única API `init_drivers()` para o kernel. O compositor
// (userland) não precisa saber dos detalhes de hardware; a inicialização
// é feita uma única vez, no `kmain()`, e o acesso ao framebuffer é feito
// pelo compositor via mmap (acesso por anel 3).
// Geralmente chamada a partir de `kmain.zig`.

const mouse = @import("mouse.zig");
const keyboard = @import("keyboard.zig");

// VirtIO-GPU: driver C em src/drivers/virtio_gpu.c (compilado como .o no
// Makefile). Declarações C exportadas via link.
extern fn virtio_gpu_init(initial_x: i32, initial_y: i32) i32;

// Inicializa todos os drivers: teclado PS/2, mouse PS/2 e virtio-gpu.
// Retorna 0 em caso de sucesso, -1 em caso de erro.
pub fn init_drivers() i32 {
    var rc: i32 = 0;

    // Teclado PS/2
    keyboard.keyboard_init();
    if (!keyboard.keyboard_available()) {
        // Se o teclado não responde, ainda assim continuamos; um erro
        // mais sutil será relatado via status do controlador.
    }

    // Mouse PS/2
    mouse.mouse_init();

    // VirtIO-GPU (placa de vídeo)
    const gpu_rc = virtio_gpu_init(0, 0);
    if (gpu_rc != 0) {
        rc = gpu_rc;
    }

    // Wid/height de referência para o compositor (polaridade Y invertida
    // no framebuffer VESA: y=0 no topo). Ajusta para a resolução real do
    // framebuffer.
    return rc;
}
