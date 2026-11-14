// OvsbOS Redondo - Syscalls nativas (Fase 3-5).
//
// ABI (via int 0x80):
//   rax = número, rdi/rsi/rdx/r10/r8/r9 = args 1..6
//   retorno em rax (negativo = -errno: -1 genérico, -9 EBADF, -14 EFAULT,
//   -38 ENOSYS)
//
// Números (binder nativo do Redondo — compat Linux vive em
// src/compat/linux/, ainda não existe; ver Reboot.md §2.5):
//   1 = exit(code)             5 = mmap(...)      9  = bind(fd, path, len)
//   2 = write(fd, buf, count)  6 = ioctl(...)     10 = listen(fd, backlog)
//   3 = read(fd, buf, count)   7 = close(fd)      11 = accept(fd)
//   4 = open(path, flags)      8 = socket(...)    15 = unlink(path)
//                                             17 = yield()
//
// O frame é montado por isr_entry.S; ver o layout lá (espelhado em Frame).

const process = @import("process.zig");
const keyboard = @import("keyboard.zig");

extern fn serial_putchar(c: u8) void;
extern fn vesa_mmap(va_hint: u64, size: u32, prot: u32, flags: u32, fd: i32, offset: u64, out: *u64) i32;
extern fn vesa_flush() void;

pub const SYS_EXIT: usize = 1;
pub const SYS_WRITE: usize = 2;
pub const SYS_READ: usize = 3;
pub const SYS_OPEN: usize = 4;
pub const SYS_MMAP: usize = 5;
pub const SYS_IOCTL: usize = 6;
pub const SYS_CLOSE: usize = 7;
pub const SYS_SOCKET: usize = 8;
pub const SYS_BIND: usize = 9;
pub const SYS_LISTEN: usize = 10;
pub const SYS_ACCEPT: usize = 11;
pub const SYS_UNLINK: usize = 15;
pub const SYS_YIELD: usize = 17;

// ioctl em /dev/fb0: publica o scanout no host (TRANSFER + FLUSH).
pub const FB_FLUSH: usize = 0x4601;

// Ordem crescente a partir de rsp, igual aos pushes em isr_entry.S.
pub const Frame = extern struct {
    r15: usize, r14: usize, r13: usize, r12: usize,
    r11: usize, r10: usize, r9: usize, r8: usize,
    rdi: usize, rsi: usize, rbp: usize, rbx: usize,
    rdx: usize, rcx: usize, rax: usize,
    vector: usize,
};

fn print_str(s: []const u8) void {
    for (s) |c| serial_putchar(c);
}

fn print_u64(n: usize) void {
    if (n >= 10) print_u64(n / 10);
    serial_putchar(@intCast(n % 10 + '0'));
}

fn errno(e: isize) usize {
    return @bitCast(e);
}

fn path_eq(p: [*]const u8, comptime expected: []const u8) bool {
    var i: usize = 0;
    while (i < expected.len) : (i += 1) {
        if (p[i] != expected[i]) return false;
    }
    return p[expected.len] == 0;
}

fn do_write(fd: usize, buf_addr: usize, count: usize) usize {
    if (fd != 1) return errno(-9); // só stdout (serial) por ora
    if (buf_addr < 4096) return errno(-14); // EFAULT: evita Page Fault
    const n = if (count > 4096) 4096 else count;
    const buf: [*]const u8 = @ptrFromInt(buf_addr);
    var i: usize = 0;
    while (i < n) : (i += 1) serial_putchar(buf[i]);
    return n;
}

// stdin (fd 0): lê do driver de teclado PS/2. Bloqueia (yield) até
// haver pelo menos 1 byte — o shell espera na prompt.
fn do_read(fd: usize, buf_addr: usize, count: usize) usize {
    if (fd != 0) return errno(-9);
    if (buf_addr < 4096) return errno(-14);
    if (count == 0) return 0;
    const buf: [*]u8 = @ptrFromInt(buf_addr);
    const max = if (count > 4096) 4096 else count;
    while (true) {
        keyboard.keyboard_poll();
        var i: usize = 0;
        while (i < max) {
            if (keyboard.keyboard_pop()) |ch| {
                buf[i] = ch;
                i += 1;
                if (ch == '\n') break;
            } else break;
        }
        if (i > 0) return i;
        process.scheduler(); // sem tecla: cede a CPU e tenta de novo
    }
}

fn do_open(path_addr: usize) usize {
    if (path_addr < 4096) return errno(-14);
    const path: [*]const u8 = @ptrFromInt(path_addr);
    if (path_eq(path, "/dev/fb0")) {
        if (process.fd_alloc(@intCast(process.FD_FB0), 0)) |fd| return fd;
        return errno(-24); // EMFILE
    }
    return errno(-2); // ENOENT
}

fn do_mmap(addr: usize, len: usize, prot: usize, flags: usize, fd: usize, off: usize) usize {
    const entry = process.fd_get(fd) orelse return errno(-9);
    if (entry.kind != process.FD_FB0) return errno(-9);
    var out: u64 = 0;
    const rc = vesa_mmap(
        @intCast(addr),
        @intCast(len),
        @intCast(prot),
        @intCast(flags),
        @intCast(fd),
        @intCast(off),
        &out,
    );
    if (rc != 0) return 0; // shell trata 0 como falha
    return @intCast(out);
}

fn do_close(fd: usize) usize {
    if (fd <= 2) return 0; // stdin/stdout/stderr sempre abertos
    _ = process.fd_close(fd);
    return 0;
}

// ioctl(fd, cmd, arg): em /dev/fb0, FB_FLUSH publica o scanout.
// O userland só chama quando a tela mudou (dirty-flag) — ver compositor.
fn do_ioctl(fd: usize, cmd: usize, arg: usize) usize {
    _ = arg;
    const entry = process.fd_get(fd) orelse return errno(-9);
    if (entry.kind != process.FD_FB0) return errno(-25); // ENOTTY
    if (cmd == FB_FLUSH) {
        vesa_flush();
        return 0;
    }
    return errno(-38); // ENOSYS
}

fn do_socket() usize {
    if (process.fd_alloc(@intCast(process.FD_SOCKET), 0)) |fd| return fd;
    return errno(-24);
}

fn do_yield() usize {
    // Sem flush aqui: o compositor publica a tela só quando is_dirty
    // (ioctl FB_FLUSH). Yield apenas cede a CPU.
    process.scheduler();
    return 0;
}

fn do_exit(code: usize) usize {
    const pid = process.current_pid;
    print_str("exit pid=");
    print_u64(pid);
    print_str(" code=");
    print_u64(code);
    if (process.find_pid(pid)) |pcb| {
        pcb.exit_code = code;
        pcb.state = process.ProcState.ZOMBIE;
        print_str(" found\n");
    } else {
        print_str(" NOTFOUND\n");
    }
    // Nunca retorna: o scheduler troca para o próximo processo RUNNING.
    process.scheduler();
    return 0;
}

// Chamado por isr_entry.S quando frame.vector == 0x80.
// Escreve o valor de retorno de volta em frame.rax.
pub export fn syscall_dispatch(frame: *Frame) void {
    const num = frame.rax;
    const result: usize = switch (num) {
        SYS_EXIT => do_exit(frame.rdi),
        SYS_WRITE => do_write(frame.rdi, frame.rsi, frame.rdx),
        SYS_READ => do_read(frame.rdi, frame.rsi, frame.rdx),
        SYS_OPEN => do_open(frame.rdi),
        SYS_MMAP => do_mmap(frame.rdi, frame.rsi, frame.rdx, frame.r10, frame.r8, frame.r9),
        SYS_IOCTL => do_ioctl(frame.rdi, frame.rsi, frame.rdx),
        SYS_CLOSE => do_close(frame.rdi),
        SYS_SOCKET => do_socket(),
        SYS_BIND => 0, // sem FS: aceita e segue
        SYS_LISTEN => 0,
        SYS_ACCEPT => errno(-1), // nenhum cliente; userland faz yield
        SYS_UNLINK => 0,
        SYS_YIELD => do_yield(),
        else => errno(-38), // -ENOSYS
    };
    frame.rax = result;
}

// Exceções da CPU sem handler específico: loga e para (halt).
// frame.vector é o número do vetor (isr_entry.S já empurrou).
pub export fn isr_default(frame: *Frame) void {
    print_str("EXC vec=");
    print_u64(frame.vector);
    print_str("\n");
    while (true) {
        asm volatile ("hlt" ::: .{ .memory = true });
    }
}
