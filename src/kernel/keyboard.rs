// OvsbOS ORRA - Driver de teclado PS/2 (Fase 3).
// Porte de keyboard.zig do Redondo para Rust puro.
//
// Responsabilidade:
//   Ler bytes de teclado no controlador i8042 sem IRQ (polling) e expor
//   caracteres ASCII para o SYS_read do kernel.
//
// Notas do i8042:
//   - bit 0 do status: ha saida
//   - bit 5 do status: saida do mouse (AUX). O driver so le bytes com
//     bit 5 == 0, portanto nunca rouba pacotes do mouse.

use core::arch::asm;

const CMD_PORT: u16 = 0x64;
const DATA_PORT: u16 = 0x60;

const STATUS_OUTPUT: u8 = 0x01;
const STATUS_INPUT_BUSY: u8 = 0x02;
const STATUS_AUX: u8 = 0x20;

const BUFFER_SIZE: usize = 256;

// Tabelas de scancode set 1 (128 entradas; o tipo [u8; 128] impoe a contagem).
const NORM: [u8; 128] = [
    0, 27, b'1', b'2', b'3', b'4', b'5', b'6', b'7', b'8', b'9', b'0', b'-', b'=', 8, 9,
    b'q', b'w', b'e', b'r', b't', b'y', b'u', b'i', b'o', b'p', b'[', b']', 10, 0, b'a', b's',
    b'd', b'f', b'g', b'h', b'j', b'k', b'l', b';', 39, b'`', 0, 92, b'z', b'x', b'c', b'v',
    b'b', b'n', b'm', b',', b'.', b'/', 0, b'*', 0, b' ', 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
];

const SHF: [u8; 128] = [
    0, 27, b'!', b'@', b'#', b'$', b'%', b'^', b'&', b'*', b'(', b')', b'_', b'+', 8, 9,
    b'Q', b'W', b'E', b'R', b'T', b'Y', b'U', b'I', b'O', b'P', b'{', b'}', 10, 0, b'A', b'S',
    b'D', b'F', b'G', b'H', b'J', b'K', b'L', b':', b'"', b'~', 0, b'|', b'Z', b'X', b'C', b'V',
    b'B', b'N', b'M', b'<', b'>', b'?', 0, b'*', 0, b' ', 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
];

static mut BUFFER: [u8; BUFFER_SIZE] = [0; BUFFER_SIZE];
static mut HEAD: usize = 0;
static mut TAIL: usize = 0;

static mut RAW_BUFFER: [u8; BUFFER_SIZE] = [0; BUFFER_SIZE];
static mut RAW_HEAD: usize = 0;
static mut RAW_TAIL: usize = 0;

static mut SHIFT_PRESSED: bool = false;
static mut CTRL_PRESSED: bool = false;
static mut EXTENDED_PENDING: bool = false;

fn inb(port: u16) -> u8 {
    let value: u8;
    unsafe {
        asm!("in al, dx", out("al") value, in("dx") port, options(nomem, nostack, preserves_flags));
    }
    value
}

fn outb(port: u16, value: u8) {
    unsafe {
        asm!("out dx, al", in("dx") port, in("al") value, options(nomem, nostack, preserves_flags));
    }
}

fn wait_input_empty() -> bool {
    let mut attempts: u32 = 100_000;
    while attempts > 0 {
        attempts -= 1;
        if inb(CMD_PORT) & STATUS_INPUT_BUSY == 0 {
            return true;
        }
    }
    false
}

fn wait_output() -> Option<u8> {
    let mut attempts: u32 = 100_000;
    while attempts > 0 {
        attempts -= 1;
        let status = inb(CMD_PORT);
        if status & STATUS_OUTPUT != 0 {
            return Some(status);
        }
    }
    None
}

fn controller_write(command: u8) -> bool {
    if !wait_input_empty() {
        return false;
    }
    outb(CMD_PORT, command);
    true
}

unsafe fn push(ch: u8) {
    let next = (HEAD + 1) % BUFFER_SIZE;
    if next == TAIL {
        return;
    }
    BUFFER[HEAD] = ch;
    HEAD = next;
}

unsafe fn push_raw(byte: u8) {
    let next = (RAW_HEAD + 1) % BUFFER_SIZE;
    if next == RAW_TAIL {
        return;
    }
    RAW_BUFFER[RAW_HEAD] = byte;
    RAW_HEAD = next;
}

unsafe fn process_scancode(scancode: u8) {
    push_raw(scancode);
    if scancode == 0xE0 {
        EXTENDED_PENDING = true;
        return;
    }

    let released = (scancode & 0x80) != 0;
    let code = (scancode & 0x7F) as usize;

    if EXTENDED_PENDING {
        EXTENDED_PENDING = false;
        if code == 0x1D {
            CTRL_PRESSED = !released;
        }
        return;
    }

    if released {
        match code {
            0x2A | 0x36 => SHIFT_PRESSED = false,
            0x1D => CTRL_PRESSED = false,
            _ => {}
        }
        return;
    }

    match code {
        0x2A | 0x36 => {
            SHIFT_PRESSED = true;
            return;
        }
        0x1D => {
            CTRL_PRESSED = true;
            return;
        }
        _ => {}
    }

    if code >= NORM.len() {
        return;
    }
    let table = if SHIFT_PRESSED { &SHF } else { &NORM };
    let ch = table[code];
    if ch == 0 {
        return;
    }
    if CTRL_PRESSED && ch == b'c' {
        push(3);
    } else {
        push(ch);
    }
}

/// Inicializa o controlador i8042 para o teclado (polling, sem IRQ).
/// Habilita a porta do teclado (comando 0xAB) e preserva os bits do
/// config byte (o mouse usa 0xA8 — ver mouse.rs na Fase 4).
pub fn keyboard_init() {
    unsafe {
        HEAD = 0;
        TAIL = 0;
        SHIFT_PRESSED = false;
        CTRL_PRESSED = false;
        EXTENDED_PENDING = false;
    }

    if !controller_write(0x20) {
        return;
    }
    while let Some(status) = wait_output() {
        let config = inb(DATA_PORT);
        if status & STATUS_AUX == 0 {
            if !controller_write(0x60) {
                return;
            }
            if !wait_input_empty() {
                return;
            }
            outb(DATA_PORT, config | 0x03);
            break;
        }
    }
    if !controller_write(0xAB) {
        unsafe {
            push(b'?');
        }
    }
}

/// Drena os bytes pendentes do teclado para o buffer de caracteres.
/// So le bytes com bit AUX == 0: nunca rouba pacotes do mouse.
pub fn keyboard_poll() {
    loop {
        let status = inb(CMD_PORT);
        if status & STATUS_OUTPUT == 0 {
            break;
        }
        if status & STATUS_AUX != 0 {
            break;
        }
        let data = inb(DATA_PORT);
        unsafe {
            process_scancode(data);
        }
    }
}

/// Ha caractere disponivel no buffer?
pub fn keyboard_available() -> bool {
    unsafe { HEAD != TAIL }
}

/// Ha scancode cru no buffer?
pub fn keyboard_raw_available() -> bool {
    unsafe { RAW_HEAD != RAW_TAIL }
}

/// Retira um caractere do buffer (ou None se vazio).
pub fn keyboard_pop() -> Option<u8> {
    unsafe {
        if HEAD == TAIL {
            return None;
        }
        let ch = BUFFER[TAIL];
        TAIL = (TAIL + 1) % BUFFER_SIZE;
        Some(ch)
    }
}

/// Retira um scancode cru do buffer (ou None se vazio).
pub fn keyboard_pop_raw() -> Option<u8> {
    unsafe {
        if RAW_HEAD == RAW_TAIL {
            return None;
        }
        let b = RAW_BUFFER[RAW_TAIL];
        RAW_TAIL = (RAW_TAIL + 1) % BUFFER_SIZE;
        Some(b)
    }
}

/// Status cru do controlador (debug).
pub fn keyboard_status() -> u8 {
    inb(CMD_PORT)
}
