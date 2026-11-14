// OvsbOS Redondo - Kernel entry.
// Ponto de entrada: `kmain` chamado pelo bootstrap `boot.asm` com
// (magic, mb_info). O gerenciamento de memória e processos ficam em
// `memory.zig` e `process.zig`.

const process = @import("process.zig");
const memory = @import("memory.zig");
const idt = @import("idt.zig");
const tss = @import("tss.zig");
const syscall = @import("syscall.zig");
// Drivers: o caminho é relativo ao diretório do kernel (src/kernel/).
const mouse = @import("../drivers/mouse.zig");
const keyboard = @import("../drivers/keyboard.zig");

// ── Serial: usado pelo motor para depuração do escalonador.

extern fn serial_putchar(c: u8) void;
extern fn vesa_init(mb_info: usize) i32;

// Imprime um número em decimal na serial (sem alocar).
fn putu64(n: u64) void {
    if (n >= 10) putu64(n / 10);
    serial_putchar(@intCast(n % 10 + '0'));
}

// ---- Threads de demonstração do escalonador (Fase 2) ----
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
pub fn kmain(_: u64, mb_info: u64) void {
    // Força a emissão de syscall_dispatch/isr_default em main.o.
    _ = &syscall.syscall_dispatch;
    _ = &syscall.isr_default;
    // 1) Inicializa alocador de memória
    memory.alloc_init();
    serial_putchar('A');
    // 2) Inicializa gerenciador de processos
    process.process_init();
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

    // 4) Teste de malloc (256 + 128 bytes)  <-- REMOVIDO (debug)
    _ = memory.malloc(256);
    _ = memory.malloc(128);

    // 5) Cria o processo "child" (PID 2) — entrada: child_thread
    var child_p = process.create_process() orelse {
        while (true) {}
    };
    child_p.pid = 2;
    child_p.state = process.ProcState.RUNNING;
    child_p.ppid = 1;
    @memcpy(child_p.name[0..6], "child" ++ [_]u8{0});
    child_p.regs.rip = @intFromPtr(&child_thread);
    process.current_pid = 1;

    // 6) Motor: TSS + IDT, entrada no Ring 3 via iretq.
    tss.init();
    serial_putchar('T');
    idt.init();
    serial_putchar('D');

    // 7) Kernel inicia os programas de userland (compositor, shell).
    //    Apenas gera os processos; o userland é o carroceria.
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

    // 8) Inicializa os drivers de hardware (motor fornece acesso bruto).
    //    O compositor (userland) usa o framebuffer via mmap.
    keyboard.keyboard_init();
    mouse.mouse_init();
    serial_putchar(if (mouse.mouse_present) 'M' else 'm');
    const vesa_rc = vesa_init(@intCast(mb_info));
    serial_putchar(if (vesa_rc == 0) 'V' else 'v');

    process.enter_userland(composer_p);

    // 9) Escalonador round-robin: troca para o child (PID 2).
    serial_putchar('S');
    process.scheduler();

    // 10) kmain nunca retorna.
    serial_putchar('X');
    while (true) {}
}
