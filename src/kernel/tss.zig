// OvsbOS Redondo - TSS (Task State Segment) - Fase 3.
//
// Sem TSS carregada, uma interrupção vindo do Ring 3 (int 0x80) não
// tem para onde trocar a stack: a CPU usa TSS.rsp0 (+ ss0) ao entrar
// em Ring 0. Este módulo:
//   - define a TSS de 104 bytes (0x68) no layout x86-64,
//   - preenche o descritor de 16 bytes no slot gdt_tss_slot (0x28)
//     da GDT de boot.asm,
//   - carrega via `ltr 0x28`,
//   - serve de stack de IRQ (irq_stack) para syscalls vindas do Ring 3.
//
// Layout (packed, igual ao tss.c do OvsbMk):
//   reserved0(0) rsp0(4) rsp1(12) rsp2(20) reserved1(28) ist1..7(36..92)
//   reserved2(92) reserved3(100) iomap_base(102)
// O QEMU 6.2 lê rsp0 em tr.base+4 (get_rsp_from_tss: index = 8*level+4).

const std = @import("std");

// Slot do TSS na GDT (boot.asm): 0x28, 16 bytes.
// NOTA: precisa ser `var` (não `const`): com `const`, o Zig trata a
// memória como imutável e elimina as escritas do descritor como
// dead-store — a TSS nunca era preenchida e o `ltr` dava #GP(0x28).
extern var gdt_tss_slot: u8;

pub const TSS_SELECTOR: u16 = 0x28;

// NOTA: o rsp0 fica no offset 4 (não 0). O QEMU 6.2 lê o RSP da TSS em
// `tr.base + 8*level + 4` (get_rsp_from_tss em seg_helper.c) — layout com
// cabeçalho u32, idêntico ao tss.c do OvsbMk. Com rsp0 no offset 0, o
// QEMU lia a metade alta (zero) e o push da syscall caía em CR2=-8.
const Tss = packed struct {
    reserved0: u32, // 0x00 (cabeçalho de 4 bytes — ver nota abaixo)
    rsp0: u64, // 0x04
    rsp1: u64, // 0x0C
    rsp2: u64, // 0x14
    reserved1: u64, // 0x1C
    ist1: u64, // 0x24
    ist2: u64, // 0x2C
    ist3: u64, // 0x34
    ist4: u64, // 0x3C
    ist5: u64, // 0x44
    ist6: u64, // 0x4C
    ist7: u64, // 0x54
    reserved2: u64, // 0x5C
    reserved3: u16, // 0x64
    iomap_base: u16, // 0x66
};

// Stack dedicada às interrupções vindas do Ring 3 (TSS.rsp0).
var irq_stack: [8192]u8 align(16) = undefined;

var tss: Tss align(16) = std.mem.zeroes(Tss);

pub fn init() void {
    tss.rsp0 = @intFromPtr(&irq_stack) + irq_stack.len;
    tss.iomap_base = @sizeOf(Tss); // sem bitmap de I/O (vazio após a TSS)

    // Descritor de TSS 64-bit no slot 0x28 da GDT:
    //   limit_low u16 | base_low u16 | base_mid u8 | access(0x89) u8 |
    //   gran/limit_high u8 | base_high u8 | base_high2 u32
    const base = @intFromPtr(&tss);
    const limit: u32 = @intCast(@sizeOf(Tss) - 1);
    const desc: [*]u8 = @ptrFromInt(@intFromPtr(&gdt_tss_slot));
    const put16 = struct {
        fn f(p: [*]u8, off: usize, v: u16) void {
            p[off] = @intCast(v & 0xFF);
            p[off + 1] = @intCast((v >> 8) & 0xFF);
        }
    }.f;
    const put32 = struct {
        fn f(p: [*]u8, off: usize, v: u32) void {
            p[off] = @intCast(v & 0xFF);
            p[off + 1] = @intCast((v >> 8) & 0xFF);
            p[off + 2] = @intCast((v >> 16) & 0xFF);
            p[off + 3] = @intCast((v >> 24) & 0xFF);
        }
    }.f;
    put16(desc, 0, @intCast(limit & 0xFFFF));
    put16(desc, 2, @intCast(base & 0xFFFF));
    desc[4] = @intCast((base >> 16) & 0xFF);
    desc[5] = 0x89; // present, 64-bit TSS, não-busy
    desc[6] = @intCast((limit >> 16) & 0x0F); // G=0: limite em bytes
    desc[7] = @intCast((base >> 24) & 0xFF);
    put32(desc, 8, @intCast(base >> 32));

    // Barreira: impede o otimizador de eliminar as escritas acima
    // (o hardware lê a TSS/descriptor, o Zig não enxerga).
    asm volatile ("" ::: .{ .memory = true });
    asm volatile ("ltr %[sel]" :: [sel] "r" (TSS_SELECTOR) : .{ .memory = true });
}

// Atualiza o rsp0 (ex.: se um dia cada processo user tiver stack própria).
pub fn set_kernel_stack(top: usize) void {
    tss.rsp0 = top;
}
