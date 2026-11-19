// OvsbOS ORRA - Kernel Rust (base: Hello World no serial + idle).
// Reescrita do kernel OvsbMk (Zig/C) em Rust puro, mantendo boot, ABI e
// contratos de syscall do userland.
//
// Entry point: o bootstrap assembly (src/boot/boot.asm) monta o cabecalho
// Multiboot2, sobe para o Long Mode, zera o .bss e faz `call kmain` com
// (magic Multiboot2, ponteiro da info) - System V ABI (edi, esi).
// ATENCAO: o simbolo `_start` pertence ao boot.asm; nao pode ser duplicado.
// O boot.asm tambem chama `serial_putchar` (markers 'B'/'K') antes de kmain.

#![no_std]
#![no_main]

extern crate alloc;

use core::arch::asm;
use core::panic::PanicInfo;

mod memory;
mod mouse;
mod paging;

use alloc::boxed::Box;

/// Base da UART 16550 COM1 (portas 0x3F8..0x3FF).
const COM1: u16 = 0x3F8;

/// Escreve um byte na porta de I/O `port` (instrucao `out`, ring 0).
///
/// # Safety
/// Apenas `out` para portas de I/O; nao ha risco de memoria. O caller garante
/// que a porta existe (COM1 e mapeada pela UART/QEMU).
#[inline]
unsafe fn outb(port: u16, value: u8) {
    // unsafe: `out` e privilegiada (ring 0); options sem mem/stack.
    asm!(
        "out dx, al",
        in("dx") port,
        in("al") value,
        options(nomem, nostack, preserves_flags)
    );
}

/// Inicializa a COM1 em 38400 8N1, FIFO ligado, polling (sem IRQ).
fn serial_init() {
    unsafe {
        outb(COM1 + 1, 0x00); // IER=0: sem interrupcoes
        outb(COM1 + 3, 0x80); // DLAB=1: proximo write = divisor
        outb(COM1 + 0, 0x03); // divisor baixo = 3 -> 38400 baud
        outb(COM1 + 1, 0x00); // divisor alto = 0
        outb(COM1 + 3, 0x03); // DLAB=0, 8N1
        outb(COM1 + 2, 0xC7); // FIFO on + clear + threshold 14
        outb(COM1 + 4, 0x0B); // DTR | RTS | OUT2
    }
}

/// Escreve um byte no COM1 com polling do LSR bit 5 (THRE).
fn serial_write_byte(byte: u8) {
    unsafe {
        // Aguarda a UART aceitar o byte (transmitter holding empty).
        while {
            let mut status: u8;
            asm!(
                "in al, dx",
                out("al") status,
                in("dx") (COM1 + 5),
                options(nomem, nostack, preserves_flags)
            );
            status & 0x20 == 0
        } {
            core::hint::spin_loop();
        }
        outb(COM1, byte);
    }
}

/// Escreve uma string no COM1, convertendo `\n` em `\r\n`.
fn serial_write_str(s: &str) {
    for byte in s.bytes() {
        if byte == b'\n' {
            serial_write_byte(b'\r');
        }
        serial_write_byte(byte);
    }
}

/// Escreve um `usize` em hexadecimal minúsculo (16 dígitos em x86_64, sem
/// zeros à esquerda), para logs de endereço legíveis.
fn serial_write_hex(mut value: usize) {
    let mut buf = [0u8; 16];
    let mut i = buf.len();
    loop {
        i -= 1;
        let nibble = (value & 0xF) as u8;
        buf[i] = if nibble < 10 { b'0' + nibble } else { b'a' + (nibble - 10) };
        value >>= 4;
        if value == 0 {
            break;
        }
    }
    for byte in &buf[i..] {
        serial_write_byte(*byte);
    }
}

/// Escreve um `usize` em decimal (sem alocar), para logs de estado.
fn serial_write_num(mut value: usize) {
    let mut buf = [0u8; 20];
    let mut i = buf.len();
    loop {
        i -= 1;
        buf[i] = b'0' + (value % 10) as u8;
        value /= 10;
        if value == 0 {
            break;
        }
    }
    for byte in &buf[i..] {
        serial_write_byte(*byte);
    }
}

/// Escreve um `i32` em decimal (com sinal), para logs de estado.
fn serial_write_i32(value: i32) {
    if value < 0 {
        serial_write_byte(b'-');
        serial_write_num((-(value as i64)) as usize);
    } else {
        serial_write_num(value as usize);
    }
}

/// Abre a COM1 para o protocolo interno do boot.asm (`extern serial_putchar`).
/// Chamado com o byte ASCII em `edi` antes de kmain (markers 'B'/'K').
/// Outb puro (sem init): funciona tambem em modo 32-bit, antes do Long Mode.
#[no_mangle]
pub extern "C" fn serial_putchar(c: u8) {
    unsafe { outb(COM1, c) };
}

/// Entry point em Rust chamado pelo boot.asm apos o Long Mode.
///
/// # Argumentos (Multiboot2 / System V ABI)
/// - `magic`: magic do GRUB (esperado `0x36d76289`);
/// - `mb_info`: endereco fisico da tag-list Multiboot2.
#[no_mangle]
pub extern "C" fn kmain(_magic: u32, _mb_info: u32) -> ! {
    serial_init();
    serial_write_str("Hello World - OvsbOS ORRA (Rust kernel)\n");

    // ── Fase 2: verifica a paginação do bootstrap e inicia o heap ──
    // O boot.asm montou PML4->PDP->PD (identidade de 1 GB, páginas de 2 MB)
    // e ativou CR3 + CR0.PG. Aqui não se recarrega o CR3: apenas confere a
    // cadeia e garante que o heap está coberto pelo mapeamento identidade.
    let tables_ok = paging::verify_page_tables();
    let hs = core::ptr::addr_of!(memory::__heap_start) as usize;
    let he = core::ptr::addr_of!(memory::__heap_end) as usize;
    let heap_mapped = paging::range_is_mapped(hs, he);
    serial_write_str("Fase 2 - paginas: ");
    serial_write_str(if tables_ok { "OK" } else { "FALHA" });
    serial_write_str(", heap mapeado: ");
    serial_write_str(if heap_mapped { "OK" } else { "FALHA" });
    serial_write_str("\n");

    memory::GLOBAL_ALLOCATOR.init(hs, he);

    // Teste básico do alocador (Box). A memória é devolvida à lista livre
    // quando `x` sai do escopo (seu destrutor roda; o `Box` não tem).
    let x: usize = Box::into_raw(Box::new(42)) as usize;
    serial_write_str("Fase 2 OK - heap OK (Box::new(42) @ 0x");
    serial_write_hex(x);
    serial_write_str(")\n");

    // ── Fase 2 (lógica pura): decodificador de pacotes PS/2 do mouse ──
    mouse::MOUSE.selftest();

    // -------------------------------
    // Idle: CPU em espera eterna.
    // -------------------------------
    loop {
        unsafe {
            asm!("cli; hlt", options(nomem, nostack, preserves_flags));
        }
    }
}

/// Panic do kernel: melhor esforco no serial, depois idle eterno.
#[panic_handler]
fn panic(info: &PanicInfo) -> ! {
    serial_write_str("\n[PANIC] ");
    if let Some(location) = info.location() {
        serial_write_str(location.file());
        serial_write_str("\n");
    }
    loop {
        unsafe {
            asm!("cli; hlt", options(nomem, nostack, preserves_flags));
        }
    }
}
