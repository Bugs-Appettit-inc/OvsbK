// OvsbOS Redondo - Driver de mouse PS/2 (Fase 4).
// Linguagem: Zig 0.17.
//
// Responsabilidade:
//   Inicia o controlador PS/2 (i8042), habilita o dispositivo auxiliar,
//   interpreta pacotes de 3 bytes e mantém posição, botões e bytes crus.
//
// Contrato com o kernel:
//   O driver é polling-driven: `mouse_poll()` deve ser chamada periodicamente.
//   O estado global é o mesmo exposto ao compositor/userland na Fase 5.
//   Apenas bytes marcados como AUX (bit 5 do status) são consumidos, para
//   não roubar bytes do teclado.

const CMD_PORT: u16 = 0x64;
const DATA_PORT: u16 = 0x60;

extern fn virtio_gpu_cursor_move(x: i32, y: i32) i32;

const STATUS_OUTPUT: u8 = 0x01;
const STATUS_INPUT_EMPTY: u8 = 0x02;
const STATUS_AUX: u8 = 0x20;

// Resolucao do desktop esperado para o cursor; mantemos a posicao absoluta
// limitada para que o compositor nao receba coordenadas negativas.
pub const SCREEN_WIDTH: i32 = 1280;
pub const SCREEN_HEIGHT: i32 = 800;

// Botões de um pacote PS/2.
pub const MouseButtons = packed struct {
    left: bool = false,
    middle: bool = false,
    right: bool = false,
    reserved: bool = false,
};

// Estado global do mouse.
pub var mouse_x: i32 = SCREEN_WIDTH / 2;
pub var mouse_y: i32 = SCREEN_HEIGHT / 2;
pub var mouse_buttons: MouseButtons = .{};
pub var mouse_present: bool = false;
pub var mouse_overflow_count: usize = 0;
pub var mouse_overflow: bool = false;

var packet: [3]u8 = undefined;
var packet_cycle: u8 = 0;

// Buffer circular de bytes crus, util para consumers como /dev/input/mice.
const RAW_BUFFER_SIZE: usize = 256;
var raw_buffer: [RAW_BUFFER_SIZE]u8 = undefined;
var raw_head: usize = 0;
var raw_tail: usize = 0;

fn outb(port: u16, value: u8) void {
    asm volatile ("outb %[value], %[port]"
        :
        : [port] "{dx}" (port),
          [value] "{al}" (value),
    );
}

fn inb(port: u16) u8 {
    return asm volatile ("inb %[port], %[result]"
        : [result] "={al}" (-> u8),
        : [port] "{dx}" (port),
    );
}

fn wait_for_input_empty() bool {
    var attempts: u32 = 100_000;
    while (attempts > 0) : (attempts -= 1) {
        if ((inb(CMD_PORT) & STATUS_INPUT_EMPTY) == 0) return true;
    }
    return false;
}

fn wait_for_output(timeout_attempts: u32) ?u8 {
    var attempts: u32 = timeout_attempts;
    while (attempts > 0) : (attempts -= 1) {
        const status = inb(CMD_PORT);
        if ((status & STATUS_OUTPUT) != 0) return status;
    }
    return null;
}

fn controller_write(command: u8) bool {
    if (!wait_for_input_empty()) return false;
    outb(CMD_PORT, command);
    return true;
}

fn controller_read() ?u8 {
    while (wait_for_output(100_000)) |status| {
        const value = inb(DATA_PORT);
        if ((status & STATUS_AUX) == 0) return value;
    }
    return null;
}

fn aux_write(command: u8) bool {
    if (!controller_write(0xD4)) return false;
    if (!wait_for_input_empty()) return false;
    outb(DATA_PORT, command);
    return true;
}

fn aux_read() ?u8 {
    while (wait_for_output(100_000)) |status| {
        const value = inb(DATA_PORT);
        if ((status & STATUS_AUX) != 0) return value;
    }
    return null;
}

fn aux_expect_ack() bool {
    // ACK de comando AUX é 0xFA; o self-test do reset é 0xAA.
    return (aux_read() orelse return false) == 0xFA;
}

fn aux_expect_value(expected: u8) bool {
    return (aux_read() orelse return false) == expected;
}

fn drain_aux() void {
    var i: usize = 0;
    while (i < 16) : (i += 1) {
        const status = inb(CMD_PORT);
        if ((status & (STATUS_OUTPUT | STATUS_AUX)) != (STATUS_OUTPUT | STATUS_AUX)) break;
        _ = inb(DATA_PORT);
    }
}

pub fn mouse_init() void {
    mouse_present = false;
    mouse_overflow = false;
    mouse_overflow_count = 0;
    mouse_x = SCREEN_WIDTH / 2;
    mouse_y = SCREEN_HEIGHT / 2;
    mouse_buttons = .{};
    packet_cycle = 0;
    raw_head = 0;
    raw_tail = 0;

    // Liga a segunda porta do i8042 e habilita a IRQ do mouse no
    // controlador. O polling posterior usa o mesmo protocolo.
    if (!controller_write(0xA8)) return;
    if (!controller_write(0x20)) return;
    const config = controller_read() orelse return;
    if (!controller_write(0x60)) return;
    if (!wait_for_input_empty()) return;
    outb(DATA_PORT, config | 0x02);

    drain_aux();

    // Reset do mouse: ACK (0xFA), self-test (0xAA) e ID do dispositivo.
    if (!aux_write(0xFF)) return;
    if (!aux_expect_ack()) return;
    if (!aux_expect_value(0xAA)) return;
    _ = aux_read() orelse return;

    // Valores de fábrica e início do stream de pacotes.
    if (!aux_write(0xF6)) return;
    if (!aux_expect_ack()) return;
    if (!aux_write(0xF4)) return;
    if (!aux_expect_ack()) return;

    drain_aux();
    mouse_present = true;
}

fn push_raw(byte: u8) void {
    const next = (raw_head + 1) % RAW_BUFFER_SIZE;
    if (next == raw_tail) return;
    raw_buffer[raw_head] = byte;
    raw_head = next;
}

fn clamp(v: i32, min: i32, max: i32) i32 {
    if (v < min) return min;
    if (v > max) return max;
    return v;
}

fn apply_packet() void {
    const flags: u8 = packet[0];

    // Bits 6/7 sinalizam overflow: o pacote não é confiável.
    if ((flags & 0xC0) != 0) {
        mouse_overflow = true;
        mouse_overflow_count += 1;
        return;
    }

    const x_byte: i32 = @intCast(packet[1]);
    const y_byte: i32 = @intCast(packet[2]);
    const dx: i32 = if ((flags & 0x10) != 0) x_byte - 256 else x_byte;
    const dy: i32 = if ((flags & 0x20) != 0) y_byte - 256 else y_byte;

    mouse_x = clamp(mouse_x + dx, 0, SCREEN_WIDTH - 1);
    mouse_y = clamp(mouse_y - dy, 0, SCREEN_HEIGHT - 1);
    mouse_buttons = .{
        .left = (flags & 0x01) != 0,
        .middle = (flags & 0x04) != 0,
        .right = (flags & 0x02) != 0,
        .reserved = false,
    };
    mouse_overflow = false;
    // O cursor por hardware só é movido depois que o GPU inicializou;
    // virtio_gpu_cursor_move() retorna -1 de forma segura quando inativo.
    _ = virtio_gpu_cursor_move(mouse_x, mouse_y);
}

pub fn mouse_process_byte(byte: u8) void {
    push_raw(byte);
//seco seco fi kkkj
    switch (packet_cycle) {
        0 => {
            // O bit 3 é o sincronizador do pacote de 3 bytes.
            if ((byte & 0x08) != 0) {
                packet[0] = byte;
                packet_cycle = 1;
            }
        },
        1 => {
            packet[1] = byte;
            packet_cycle = 2;
        },
        2 => {
            packet[2] = byte;
            packet_cycle = 0;
            apply_packet();
        },
        else => packet_cycle = 0,
    }
}

// Consome todos os bytes AUX já disponíveis no controlador.
pub fn mouse_poll() void {
    if (!mouse_present) return;
    while (true) {
        const status = inb(CMD_PORT);
        if ((status & STATUS_OUTPUT) == 0) break;
        if ((status & STATUS_AUX) == 0) break;
        mouse_process_byte(inb(DATA_PORT));
    }
}

pub const MouseState = struct {
    x: i32,
    y: i32,
    buttons: MouseButtons,
    overflow: bool,
    present: bool,
};

pub fn mouse_get_state() MouseState {
    return .{
        .x = mouse_x,
        .y = mouse_y,
        .buttons = mouse_buttons,
        .overflow = mouse_overflow,
        .present = mouse_present,
    };
}

// Remove um byte cru do buffer; null quando não há dados.
pub fn mouse_read() ?u8 {
    if (raw_head == raw_tail) return null;
    const byte = raw_buffer[raw_tail];
    raw_tail = (raw_tail + 1) % RAW_BUFFER_SIZE;
    return byte;
}

// Retorna o registro de status do controlador (0x64).
pub fn mouse_status() u8 {
    return inb(CMD_PORT);
}
