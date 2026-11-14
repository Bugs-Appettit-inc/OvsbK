// OvsbOS Redondo - Driver de teclado PS/2 (Fase 5).
// Linguagem: Zig 0.17.
//
// Responsabilidade:
//   Ler bytes de teclado no controlador i8042 sem IRQ (polling) e expor
//   caracteres ASCII para o SYS_read do kernel.
//
// Notas do i8042:
//   - bit 0 do status: há saída
//   - bit 5 do status: saída do mouse (AUX). O driver só lê bytes com
//     bit 5 == 0, portanto nunca rouba pacotes do mouse.

const CMD_PORT: u16 = 0x64;
const DATA_PORT: u16 = 0x60;

const STATUS_OUTPUT: u8 = 0x01;
const STATUS_INPUT_BUSY: u8 = 0x02;
const STATUS_AUX: u8 = 0x20;

const BUFFER_SIZE: usize = 256;

const norm = [_]u8{
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', 8,
    9, 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', 10,
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', 39, '`', 0, 92,
    'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ',
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

const shf = [_]u8{
    0, 27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', 8,
    9, 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', 10,
    0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', 34, '~', 0, '|',
    'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0, '*', 0, ' ',
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

var buffer: [BUFFER_SIZE]u8 = undefined;
var head: usize = 0;
var tail: usize = 0;

var raw_buffer: [BUFFER_SIZE]u8 = undefined;
var raw_head: usize = 0;
var raw_tail: usize = 0;

var shift_pressed: bool = false;
var ctrl_pressed: bool = false;
var extended_pending: bool = false;

fn inb(port: u16) u8 {
    return asm volatile ("inb %[port], %[result]"
        : [result] "={al}" (-> u8),
        : [port] "{dx}" (port),
    );
}

fn outb(port: u16, value: u8) void {
    asm volatile ("outb %[value], %[port]"
        :
        : [port] "{dx}" (port),
          [value] "{al}" (value),
    );
}

fn wait_input_empty() bool {
    var attempts: u32 = 100_000;
    while (attempts > 0) : (attempts -= 1) {
        if ((inb(CMD_PORT) & STATUS_INPUT_BUSY) == 0) return true;
    }
    return false;
}

fn wait_output() ?u8 {
    var attempts: u32 = 100_000;
    while (attempts > 0) : (attempts -= 1) {
        const status = inb(CMD_PORT);
        if ((status & STATUS_OUTPUT) != 0) return status;
    }
    return null;
}

fn controller_write(command: u8) bool {
    if (!wait_input_empty()) return false;
    outb(CMD_PORT, command);
    return true;
}

fn controller_read() ?u8 {
    while (wait_output()) |status| {
        const value = inb(DATA_PORT);
        if ((status & STATUS_AUX) == 0) return value;
    }
    return null;
}

fn push(ch: u8) void {
    const next = (head + 1) % BUFFER_SIZE;
    if (next == tail) return;
    buffer[head] = ch;
    head = next;
}

fn push_raw(byte: u8) void {
    const next = (raw_head + 1) % BUFFER_SIZE;
    if (next == raw_tail) return;
    raw_buffer[raw_head] = byte;
    raw_head = next;
}

fn process(scancode: u8) void {
    push_raw(scancode);
    if (scancode == 0xE0) {
        extended_pending = true;
        return;
    }

    const released = (scancode & 0x80) != 0;
    const code = scancode & 0x7F;

    if (extended_pending) {
        extended_pending = false;
        if (code == 0x1D) ctrl_pressed = !released;
        return;
    }

    if (released) {
        switch (code) {
            0x2A, 0x36 => shift_pressed = false,
            0x1D => ctrl_pressed = false,
            else => {},
        }
        return;
    }

    switch (code) {
        0x2A, 0x36 => {
            shift_pressed = true;
            return;
        },
        0x1D => {
            ctrl_pressed = true;
            return;
        },
        else => {},
    }

    if (code >= norm.len) return;
    const table = if (shift_pressed) &shf else &norm;
    const ch = table[code];
    if (ch == 0) return;
    if (ctrl_pressed and ch == 'c') {
        push(3);
    } else {
        push(ch);
    }
}

pub fn keyboard_init() void {
    head = 0;
    tail = 0;
    shift_pressed = false;
    ctrl_pressed = false;
    extended_pending = false;

    // Habilita a porta do teclado no controlador e o comando 0xAB.
    // O mouse usa 0xA8; os bits são preservados no config byte.
    if (!controller_write(0x20)) return;
    while (wait_output()) |status| {
        const config = inb(DATA_PORT);
        if ((status & STATUS_AUX) == 0) {
            if (!controller_write(0x60)) return;
            if (!wait_input_empty()) return;
            outb(DATA_PORT, config | 0x03);
            break;
        }
    }
    if (!controller_write(0xAB)) {
        push('?');
    }
}

pub fn keyboard_poll() void {
    while (true) {
        const status = inb(CMD_PORT);
        if ((status & STATUS_OUTPUT) == 0) break;
        if ((status & STATUS_AUX) != 0) break;
        const data = inb(DATA_PORT);
        process(data);
    }
}

pub fn keyboard_available() bool {
    return head != tail;
}

pub fn keyboard_pop() ?u8 {
    if (head == tail) return null;
    const ch = buffer[tail];
    tail = (tail + 1) % BUFFER_SIZE;
    return ch;
}

pub fn keyboard_pop_raw() ?u8 {
    if (raw_head == raw_tail) return null;
    const b = raw_buffer[raw_tail];
    raw_tail = (raw_tail + 1) % BUFFER_SIZE;
    return b;
}

pub fn keyboard_status() u8 {
    return inb(CMD_PORT);
}
