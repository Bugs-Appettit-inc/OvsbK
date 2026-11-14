// OvsbOS Redondo - IDT (Interrupt Descriptor Table) - Fase 3.
//
// Mapeia os vetores 0..31 (exceções da CPU) para os stubs defaut
// gerados em isr_entry.S e o vetor 0x80 (int 0x80) para o stub da
// syscall com DPL=3 (userland pode disparar).
//
// Entrada de 16 bytes (gate 64-bit):
//   offset_low u16 | selector u16 | ist u8 | flags u8 |
//   offset_mid u16 | offset_high u32 | reserved u32
// flags = present(0x80) | DPL<<5 | type(0x0F = trap gate 64-bit)

const std = @import("std");

// Stubs em isr_entry.S (um por vetor 0..31 + syscall 0x80).
extern fn isr_stub_0() void;
extern fn isr_stub_1() void;
extern fn isr_stub_2() void;
extern fn isr_stub_3() void;
extern fn isr_stub_4() void;
extern fn isr_stub_5() void;
extern fn isr_stub_6() void;
extern fn isr_stub_7() void;
extern fn isr_stub_8() void;
extern fn isr_stub_9() void;
extern fn isr_stub_10() void;
extern fn isr_stub_11() void;
extern fn isr_stub_12() void;
extern fn isr_stub_13() void;
extern fn isr_stub_14() void;
extern fn isr_stub_15() void;
extern fn isr_stub_16() void;
extern fn isr_stub_17() void;
extern fn isr_stub_18() void;
extern fn isr_stub_19() void;
extern fn isr_stub_20() void;
extern fn isr_stub_21() void;
extern fn isr_stub_22() void;
extern fn isr_stub_23() void;
extern fn isr_stub_24() void;
extern fn isr_stub_25() void;
extern fn isr_stub_26() void;
extern fn isr_stub_27() void;
extern fn isr_stub_28() void;
extern fn isr_stub_29() void;
extern fn isr_stub_30() void;
extern fn isr_stub_31() void;
extern fn isr_syscall_stub() void;

pub const SYSCALL_VECTOR: usize = 0x80;

const IdtEntry = extern struct {
    offset_low: u16,
    selector: u16,
    zero: u8,
    flags: u8,
    offset_mid: u16,
    offset_high: u32,
    reserved: u32,
};

const Idtr = packed struct {
    limit: u16,
    base: u64,
};

var idt: [256]IdtEntry = undefined;
var idtr: Idtr = undefined;

fn make_entry(handler: usize, dpl: u8) IdtEntry {
    return make_entry_ist(handler, dpl, 0);
}

fn make_entry_ist(handler: usize, dpl: u8, ist: u8) IdtEntry {
    // Trap gate (0x0F) como no OvsbMk antigo — interrupt gate (0x0E)
    // também deveria funcionar; trap é o que o projeto antigo usa.
    const flags: u8 = 0x80 | (@as(u8, dpl) << 5) | 0x0F;
    return .{
        .offset_low = @intCast(handler & 0xFFFF),
        .selector = 0x08, // code64 ring0 (GDT em boot.asm)
        .zero = ist, // campo IST (byte 4)
        .flags = flags,
        .offset_mid = @intCast((handler >> 16) & 0xFFFF),
        .offset_high = @intCast(handler >> 32),
        .reserved = 0,
    };
}

pub fn init() void {
    @memset(&idt, IdtEntry{
        .offset_low = 0, .selector = 0, .zero = 0, .flags = 0,
        .offset_mid = 0, .offset_high = 0, .reserved = 0,
    });

    const stubs = [_]usize{
        @intFromPtr(&isr_stub_0),  @intFromPtr(&isr_stub_1),
        @intFromPtr(&isr_stub_2),  @intFromPtr(&isr_stub_3),
        @intFromPtr(&isr_stub_4),  @intFromPtr(&isr_stub_5),
        @intFromPtr(&isr_stub_6),  @intFromPtr(&isr_stub_7),
        @intFromPtr(&isr_stub_8),  @intFromPtr(&isr_stub_9),
        @intFromPtr(&isr_stub_10), @intFromPtr(&isr_stub_11),
        @intFromPtr(&isr_stub_12), @intFromPtr(&isr_stub_13),
        @intFromPtr(&isr_stub_14), @intFromPtr(&isr_stub_15),
        @intFromPtr(&isr_stub_16), @intFromPtr(&isr_stub_17),
        @intFromPtr(&isr_stub_18), @intFromPtr(&isr_stub_19),
        @intFromPtr(&isr_stub_20), @intFromPtr(&isr_stub_21),
        @intFromPtr(&isr_stub_22), @intFromPtr(&isr_stub_23),
        @intFromPtr(&isr_stub_24), @intFromPtr(&isr_stub_25),
        @intFromPtr(&isr_stub_26), @intFromPtr(&isr_stub_27),
        @intFromPtr(&isr_stub_28), @intFromPtr(&isr_stub_29),
        @intFromPtr(&isr_stub_30), @intFromPtr(&isr_stub_31),
    };
    for (stubs, 0..) |addr, i| {
        idt[i] = make_entry(addr, 0);
    }

    // Vetor 0x80: syscall via int 0x80, DPL=3 p/ Ring 3 disparar.
    idt[SYSCALL_VECTOR] = make_entry(@intFromPtr(&isr_syscall_stub), 3);

    idtr = .{
        .limit = @intCast(@sizeOf([256]IdtEntry) - 1),
        .base = @intFromPtr(&idt),
    };
    asm volatile ("lidt (%[ptr])" :: [ptr] "r" (&idtr) : .{ .memory = true });
}
