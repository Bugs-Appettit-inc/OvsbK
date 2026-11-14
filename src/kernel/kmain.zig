// OvsbOS Redondo - Kernel core (Fase 1-5).
// Função de entrada: kmain().
// O motor de kernel é separado em módulos independentes:
//   process, memory, idt, tss, syscall, drivers (mouse/keyboard/virtio-gpu),
//   e o shim em src/main.zig exporta `kmain` para o boot.
// Cada um desses módulos é compilado como um objeto separado e linkado
// ao final; nenhum deles é embutido no `kmain.zig`.

const std = @import("std");

// ── Módulos de kernel (definidos em arquivos separados) ──────────────────
const process = @import("process.zig");
const memory = @import("memory.zig");
const idt = @import("idt.zig");
const tss = @import("tss.zig");
const syscall = @import("syscall.zig");
const drivers = @import("drivers.zig");
const mouse = @import("mouse.zig");
const keyboard = @import("keyboard.zig");

// ── C/ASM externos (definidos no Makefile via objetos C e ASM) ────────────
extern fn serial_putchar(c: u8) void;
extern fn vesa_init(mb_info: usize) i32;

// Imprime um número em decimal na serial (sem alocar).
fn putu64(n: u64) void {
    if (n >= 10) putu64(n / 10);
    serial_putchar(@intCast(n % 10 + '0'));
}

// ── Threads de demonstração do escalonador (Fase 2) ──────────────────────
// Cada thread é um processo do kernel. Elas alternam a execução via
// `process.scheduler()` (round-robin cooperativo). As marcas:
//   I1/... -> processo "init" (PID 1)
//   C2/... -> processo "child" (PID 2)
// A saída observável na serial (QEMU -serial stdio) prova que o context
// switch está sendo executado.
pub fn init_thread() void {
    var i: u64 = 0;
    while (true) {
        i += 1;
        if (i % 100000 == 0) {
            serial_putchar('I');
            serial_putchar('1');
            putu64(i);
            serial_putchar('\n');
            process.scheduler();
            mouse.mouse_poll();
            keyboard.keyboard_poll();
        }
    }
}

pub fn child_thread() void {
    var i: u64 = 0;
    while (true) {
        i += 1;
        if (i % 100000 == 0) {
            serial_putchar('C');
            serial_putchar('2');
            putu64(i);
            serial_putchar('\n');
            process.scheduler();
            mouse.mouse_poll();
            keyboard.keyboard_poll();
        }
    }
}

// Entry points userland: compositor e shell, compilados de C.
extern fn ovsb_compositor_entry() void;
extern fn ovsb_shell_entry() void;

// Normalmente chamado através do shim exportado em src/main.zig.
pub fn kmain(magic: u64, mb_info: u64) void {
    serial_putchar('0');
    // Multiboot2: log magic e endereco da info (tag framebuffer = 8)
    putu64(magic);
    serial_putchar(':');
    putu64(mb_info);
    serial_putchar(';');
    if (mb_info != 0) {
        const total_size: u32 = @as(*const u32, @ptrFromInt(mb_info)).*;
        _ = total_size;
        var off: usize = 8;
        while (off + 8 < 4096) {
            const tag_type: u32 = @as(*const u32, @ptrFromInt(mb_info + off)).*;
            const tag_size: u32 = @as(*const u32, @ptrFromInt(mb_info + off + 4)).*;
            if (tag_type == 8 and tag_size >= 24) {
                const fb_addr: u64 = @as(*const u64, @ptrFromInt(mb_info + off + 8)).*;
                serial_putchar('F');
                putu64(fb_addr);
                serial_putchar(';');
                break;
            }
            if (tag_size == 0) break;
            off += (tag_size + 7) & ~@as(usize, 7);
        }
    }
    // Stage 1: memory
    serial_putchar('1');
    memory.alloc_init();
    serial_putchar('2');
    serial_putchar('A');

    // Stage 2: process manager
    serial_putchar('3');
    process.process_init();
    serial_putchar('4');
    serial_putchar('P');

    // 3) Cria o processo "init" (PID 1) — entrada: init_thread
    var init_p = process.create_process() orelse {
        while (true) {}
    };
    init_p.pid = 1;
    init_p.state = process.ProcState.RUNNING;
    init_p.ppid = 0;
    @memcpy(init_p.name[0..5], "init" ++ [_]u8{0});
    init_p.regs.rip = @intFromPtr(&init_thread);
    process.current_pid = 1;
    serial_putchar('I');

    // 4) Cria o processo "child" (PID 2) — entrada: child_thread
    var child_p = process.create_process() orelse {
        while (true) {}
    };
    child_p.pid = 2;
    child_p.state = process.ProcState.RUNNING;
    child_p.ppid = 1;
    @memcpy(child_p.name[0..6], "child" ++ [_]u8{0});
    child_p.regs.rip = @intFromPtr(&child_thread);
    process.current_pid = 1;

    // Stage 5: TSS + IDT (paginação já ativa desde boot.asm)
    serial_putchar('5');
    tss.init();
    serial_putchar('6');
    serial_putchar('T');
    serial_putchar('7');
    idt.init();
    serial_putchar('8');
    serial_putchar('D');

    // 6) Kernel inicia os programas de userland (compositor, shell).
    //    Apenas gera os processos; o userland é a carroceria.
    var composer_p = process.create_user_process(@intFromPtr(&ovsb_compositor_entry), "compositor") orelse {
        while (true) {}
    };
    composer_p.ppid = 1;
    var user_p = process.create_user_process(@intFromPtr(&ovsb_shell_entry), "ovsb-shell") orelse {
        while (true) {}
    };
    user_p.ppid = 1;
    process.current_pid = composer_p.pid;
    serial_putchar('U');

    // Stage 7: drivers de hardware
    serial_putchar('9');
    _ = drivers.init_drivers();
    serial_putchar('b');
    // VESA/framebuffer: expõe /dev/fb0 para o userland via mmap.
    const vesa_rc = vesa_init(@intCast(mb_info));
    serial_putchar(if (vesa_rc == 0) 'V' else 'v');
    serial_putchar('R');

    process.enter_userland(composer_p);

    // 8) Escalonador round-robin: troca para o child (PID 2).
    serial_putchar('S');
    process.scheduler();

    // 9) kmain nunca retorna.
    serial_putchar('X');
    while (true) {}
}
