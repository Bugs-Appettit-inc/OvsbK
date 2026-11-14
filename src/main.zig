// OvsbOS Redondo - entry point do módulo kernel (Fase 1–5).
// `src/kernel/kmain.zig` contém o `kmain`. Este arquivo é o root do
// compilador Zig para o build-obj, o que permite `@import("drivers/*")`
// resolver drivers fora do diretório kernel.
// O kernel divide-se em módulos independentes (process, memory, idt, tss,
// syscall, drivers), cada um compilado como um objeto separado e linkado.
// Nenhum módulo contém código de compositor, Wayland ou desenho de tela.
// O compositor (userland) é quem lê o framebuffer, calcula os pixels e
// desenha; o kernel apenas fornece acesso bruto via mmap.

pub const kernel_main = @import("kernel/kmain.zig");
const syscall_mod = @import("kernel/syscall.zig");

export fn kmain(magic: u64, mb_info: u64) void {
    _ = &syscall_mod.syscall_dispatch;
    _ = &syscall_mod.isr_default;
    kernel_main.kmain(magic, mb_info);
}
