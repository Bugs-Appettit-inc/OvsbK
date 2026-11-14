// OvsbOS Redondo - Process Manager (Fase 2).
// Estado de um processo, PCB, escalonador round-robin com context switch
// real (context_switch.S).
//
// O escalonamento é cooperativo: um processo rende a CPU chamando
// `scheduler()`. A pré-empresa (timer de interrupção) chega na Fase 3.

const std = @import("std");
const memory = @import("memory.zig");

// ==== Estado de um processo ====

pub const ProcState = enum(u8) {
    RUNNING,
    READY,
    ZOMBIE,
};

// File descriptors por processo.
pub const FD_STDIN: usize = 0;
pub const FD_STDOUT: usize = 1;
pub const FD_STDERR: usize = 2;
pub const FD_FIRST: usize = 3;
pub const FD_TABLE_SIZE: usize = 64;
pub const FD_NONE: usize = 0;
pub const FD_FB0: usize = 1;
pub const FD_INPUT_EVENT0: usize = 2;
pub const FD_INPUT_EVENT1: usize = 3;
pub const FD_SOCKET: usize = 4;
pub const FD_MEMPOOL: usize = 5;

pub const FdEntry = extern struct {
    kind: u8,
    sock: u16,
    spare: u8,
};

// Registradores guardados para o context switch.
// O layout é um `extern struct` com campos em 8 bytes, na ordem de
// declaração — deve casar exatamente com `context_switch.S`.
pub const Regs = extern struct {
    rax: usize, rbx: usize, rcx: usize, rdx: usize,
    rdi: usize, rsi: usize, rbp: usize, rsp: usize,
    r8: usize, r9: usize, r10: usize, r11: usize,
    r12: usize, r13: usize, r14: usize, r15: usize,
    rip: usize,
    rflags: usize,
    cs: usize, ss: usize, ds: usize, es: usize, fs: usize, gs: usize,
};

// Tamanho da stack de cada processo (bytes).
pub const STACK_SIZE: usize = 4096;

// PCB: descritor de processo.
pub const PCB = struct {
    pid: usize,
    ppid: usize,
    state: ProcState,
    is_user: bool,
    regs: Regs,
    heap: ?[*]u8,
    heap_size: usize,
    fds: [FD_TABLE_SIZE]FdEntry,
    next: ?*PCB,
    parent: ?*PCB,
    children: ?*PCB,
    name: [64]u8,
    exit_code: usize,
    stack: [STACK_SIZE]u8,

    pub fn init(pid: usize, ppid: usize, name: []const u8) PCB {
        var p = PCB{
            .pid = pid,
            .ppid = ppid,
            .state = ProcState.RUNNING,
            .is_user = false,
            .regs = Regs{
                .rax = 0, .rbx = 0, .rcx = 0, .rdx = 0,
                .rdi = 0, .rsi = 0, .rbp = 0, .rsp = 0,
                .r8 = 0, .r9 = 0, .r10 = 0, .r11 = 0,
                .r12 = 0, .r13 = 0, .r14 = 0, .r15 = 0,
                .rip = 0, .rflags = 0x002, .cs = 0x18, .ss = 0x20,
                .ds = 0x20, .es = 0x20, .fs = 0x20, .gs = 0x20,
            },
            .heap = null,
            .heap_size = 0,
            .fds = @splat(FdEntry{ .kind = 0, .sock = 0, .spare = 0 }),
            .next = null,
            .parent = null,
            .children = null,
            .name = undefined,
            .exit_code = 0,
            .stack = undefined,
        };
        const n = if (name.len > 63) 63 else name.len;
        @memcpy(p.name[0..n], name[0..n]);
        return p;
    }
};

// Lista global de processos
var process_list: ?*PCB = null;
var next_pid: usize = 1;
pub var current_pid: usize = 0;
var total_processes: usize = 0;

// Retorna o PCB do processo atual (pid == current_pid), ou null.
fn current_pcb() ?*PCB {
    var p = process_list;
    while (p) |c| {
        if (c.pid == current_pid) return c;
        p = c.next;
    }
    return null;
}

// File descriptor helpers compartilhados pelas syscalls.
pub fn fd_get(fd: usize) ?FdEntry {
    const pcb = current_pcb() orelse return null;
    if (fd >= FD_TABLE_SIZE) return null;
    return pcb.fds[fd];
}

pub fn fd_put(fd: usize, kind: u8, sock: u16) bool {
    const pcb = current_pcb() orelse return false;
    if (fd >= FD_TABLE_SIZE) return false;
    pcb.fds[fd] = .{ .kind = kind, .sock = sock, .spare = 0 };
    return true;
}

pub fn fd_alloc(kind: u8, sock: u16) ?usize {
    const pcb = current_pcb() orelse return null;
    var fd: usize = FD_FIRST;
    while (fd < FD_TABLE_SIZE) : (fd += 1) {
        if (pcb.fds[fd].kind == FD_NONE) {
            pcb.fds[fd] = .{ .kind = kind, .sock = sock, .spare = 0 };
            return fd;
        }
    }
    return null;
}

pub fn fd_close(fd: usize) bool {
    const pcb = current_pcb() orelse return false;
    if (fd >= FD_TABLE_SIZE) return false;
    pcb.fds[fd] = .{ .kind = FD_NONE, .sock = 0, .spare = 0 };
    return true;
}

// Inicializa o gerenciador de processos
pub fn process_init() void {
    current_pid = 0;
    next_pid = 1;
    process_list = null;
    total_processes = 0;
}

// Cria um novo processo (fork).
pub fn create_process() ?*PCB {
    const pid = next_pid;
    next_pid += 1;
    const raw_pcb = memory.malloc(@sizeOf(PCB)) orelse return null;
    const pcb = @as(*PCB, @ptrFromInt(@intFromPtr(raw_pcb)));
    pcb.* = std.mem.zeroes(PCB);
    pcb.* = PCB.init(pid, current_pid, "child");
    pcb.state = ProcState.RUNNING;
    // Stack inicial: começa no topo do array e cresce para baixo.
    // Alinha o RSP para 16 bytes (requisito da System V AMD64 ABI).
    pcb.regs.rsp = (@intFromPtr(&pcb.stack) + STACK_SIZE) & ~@as(usize, 15);
    pcb.next = process_list;
    process_list = pcb;
    if (current_pid != 0) {
        // Vincula o filho ao primeiro processo com pid == pcb.ppid.
        var p = process_list;
        while (p) |c| {
            if (c.pid == pcb.ppid) {
                c.children = pcb;
                break;
            }
            p = c.next;
        }
    }
    total_processes += 1;
    return pcb;
}

// Encontra um processo pelo PID
pub fn find_pid(pid: usize) ?*PCB {
    var p = process_list;
    while (p) |c| {
        if (c.pid == pid) return c;
        p = c.next;
    }
    return null;
}

// Remove um processo da lista (usado em exit, Fase 3).
pub fn remove_process(p: *PCB) void {
    if (process_list == null) return;
    if (process_list.? == p) {
        process_list = p.next;
        return;
    }
    var cur = process_list;
    while (cur) |c| {
        if (c.next) |nxt| {
            if (nxt == p) {
                c.next = p.next;
                return;
            }
        }
        cur = c.next;
    }
}

// Cria um processo userland (Ring 3, Fase 3).
// Monta na stack do PCB um frame de iretq para enter_userland():
//   [rsp]=entry  [rsp+8]=CS 0x1B  [rsp+16]=RFLAGS 0x202
//   [rsp+24]=user_rsp  [rsp+32]=SS 0x23
// A stack do usuário é a própria stack do PCB (identity-mapped como
// user — ver boot.asm, flags 0x87).
pub fn create_user_process(entry: usize, name: []const u8) ?*PCB {
    const pcb = create_process() orelse return null;
    pcb.is_user = true;
    const n = if (name.len > 63) 63 else name.len;
    @memcpy(pcb.name[0..n], name[0..n]);
    pcb.name[n] = 0;

    const top = (@intFromPtr(&pcb.stack) + STACK_SIZE) & ~@as(usize, 15);
    const frame_rsp = top - 40;
    const f: *[5]usize = @ptrFromInt(frame_rsp);
    f[0] = entry; // RIP
    f[1] = 0x1B; // CS ring3 (0x18 | 3)
    f[2] = 0x002; // RFLAGS: IF=0 (sem IRQ por ora — Fase 4; IF=1 com gates 32+ zerados = #DF)
    f[3] = frame_rsp + 40; // RSP do usuário (acima do frame)
    f[4] = 0x23; // SS ring3 (0x20 | 3)
    pcb.regs.rsp = frame_rsp;
    pcb.regs.rip = entry;
    return pcb;
}

// Escalonador round-robin (implementação real do Fase 2, com retorno
// real corrigido na Fase 3 — ver context_switch.S).
//
// Seleciona o próximo processo RUNNING diferente do atual e faz a troca de
// contexto. O `context_switch` salva o endereço de retorno do `call` no
// PCB e RETORNA (push+ret) no próximo processo: quando o processo é
// escalonado de volta, o `scheduler()` retorna normalmente para a thread,
// sem vazar pilha a cada ciclo (o `jmp` para a entrada da thread, da
// Fase 2, vazava ~um frame por ciclo até #DF).
pub fn scheduler() void {
    var cur = process_list;
    var prev: ?*PCB = null;
    var next: ?*PCB = null;
    while (cur) |c| {
        if (c.pid != current_pid and c.state == ProcState.RUNNING) {
            next = c;
            break;
        }
        prev = cur;
        cur = c.next;
    }
    if (next == null) return; // não há outro processo; permanece em idle

    const cur_pcb = current_pcb() orelse return;
    const next_pcb = next.?;

    // Atualiza o PID atual para o do próximo processo antes do switch
    current_pid = next_pcb.pid;

    // context_switch é definido em context_switch.S.
    // rdi = PCB do processo atual (ponteiro para o campo `regs`),
    // rsi = PCB do próximo processo (ponteiro para o campo `regs`).
    context_switch(&cur_pcb.regs, &next_pcb.regs);
}

// Context switch em assembly (src/kernel/context_switch.S).
// Sem string de módulo: o símbolo é resolvido a partir dos arquivos objeto
// do kernel (context_switch.o), não de uma biblioteca dinâmica.
extern fn context_switch(cur: *Regs, next: *Regs) void;

// Entrada no Ring 3 via iretq (context_switch.S). Nunca retorna.
pub fn enter_userland(pcb: *PCB) void {
    enter_userland_asm(&pcb.regs);
}
extern fn enter_userland_asm(regs: *Regs) void;
