// OvsbOS Redondo - Memory Allocator (free-list com coalescência).
// Política do reboot: kernel em Zig. Free-list estático que aloca memória a
// partir de um heap em .bss definido no linker script.
//
// Layout de cada bloco livre:
//   [size: usize][next: ?*FreeBlock][dados...]
//
// O campo `size` de cada bloco é o **tamanho total do bloco** (cabeçalho +
// dados). malloc() encontra um bloco livre, alinha os dados em 8 bytes,
// divide o bloco se couber mais que o pedaço e retorna um ponteiro para os
// dados. free() insere o bloco de volta na lista (mantida ordenada por
// endereço) e mescla vizinhos adjacentes (coalescência) para evitar
// fragmentação.

pub const HEAP_SIZE: usize = 65536;

// Tamanho do cabeçalho de bloco livre.
pub const FreeBlockSize = @sizeOf(FreeBlock);

// Bloco livre: head de cada entrada livre na lista.
pub const FreeBlock = struct {
    size: usize,
    next: ?*FreeBlock,
};

// Heap: armazenada em .bss via linker.ld (seção .heap).
var heap: [HEAP_SIZE]u8 align(16) = undefined;

// Free list (ordenada por endereço físico).
var free_list: ?*FreeBlock = null;

// Contador de bytes de dados atuais alocados (sem contar cabeçalhos de
// bloco). Mantido em malloc/free e útil para validação do heap.
pub var used_bytes: usize = 0;

// Retorna ponteiro para o inicio do heap.
fn heap_start() [*]u8 {
    return @ptrCast(&heap[0]);
}

// Inicializa o allocator. Chamar antes de usar malloc/free.
pub fn alloc_init() void {
    const fb: *FreeBlock = @ptrFromInt(@intFromPtr(heap_start()));
    fb.size = HEAP_SIZE;
    fb.next = null;
    free_list = fb;
}

// Aloca size bytes (alinhado a 8). Retorna null se falhar.
pub fn malloc(size: usize) ?[*]u8 {
    if (size == 0) return null;
    const aligned = (size + 7) & ~@as(usize, 7);
    var prev: ?*FreeBlock = null;
    var fb = free_list;
    while (fb) |h| {
        if (h.size >= aligned + FreeBlockSize) {
            // Remove o bloco da lista (funciona independente da posição).
            if (prev) |p| {
                p.next = h.next;
            } else {
                free_list = h.next;
            }
            // Divide o bloco se sobra espaço para outro bloco livre.
            const remaining = h.size - aligned - FreeBlockSize;
            if (remaining > FreeBlockSize) {
                const split = @intFromPtr(h) + aligned + FreeBlockSize;
                var rf: *FreeBlock = @ptrFromInt(split);
                rf.size = remaining;
                rf.next = null;
                free_list_insert_sorted(rf);
            }
            // Atualiza estatística e retorna os dados.
            used_bytes += aligned;
            return @ptrFromInt(@intFromPtr(h) + FreeBlockSize);
        }
        prev = h;
        fb = h.next;
    }
    return null;
}

// Insere um bloco na free list mantendo a lista ordenada por endereço.
fn free_list_insert_sorted(block: *FreeBlock) void {
    if (free_list == null or @intFromPtr(free_list.?) >= @intFromPtr(block)) {
        block.next = free_list;
        free_list = block;
        return;
    }
    var cur = free_list.?;
    while (true) {
        const nxt = cur.next;
        if (nxt == null or @intFromPtr(nxt.?) >= @intFromPtr(block)) {
            block.next = nxt;
            cur.next = block;
            return;
        }
        cur = nxt.?;
    }
}

// Libera um bloco previamente alocado.
// `size` é o tamanho dos dados solicitados pelo malloc (não o total do
// bloco; o cabeçalho de 16 bytes é acrescido).
pub fn free(ptr: ?*u8, size: usize) void {
    if (ptr == null) return;
    const addr = @intFromPtr(ptr.?) - FreeBlockSize;
    const fb: *FreeBlock = @ptrFromInt(addr);
    fb.size = size + FreeBlockSize;
    fb.next = null;
    free_list_insert_sorted(fb);

    // Coalesce: mescla o bloco liberado com vizinhos adjacentes (antes e
    // depois), percorrendo a lista de forma que o bloco mesclado seja
    // reverificado com o próximo bloco.
    var cur = free_list;
    var prev: ?*FreeBlock = null;
    while (cur) |c| {
        if (prev) |p| {
            const p_end = @intFromPtr(p) + @sizeOf(FreeBlock) + p.size;
            if (p_end == @intFromPtr(c)) {
                // p e c são vizinhos em memória: mescla p + c.
                p.size += FreeBlockSize + c.size;
                p.next = c.next;
                // p continua sendo o bloco atual; verifica p vs c.next.
                cur = c.next;
                continue;
            }
        }
        prev = c;
        cur = c.next;
    }
    used_bytes -= size;
}

// Redimensiona um bloco (implementação básica). Se o novo tamanho couber no
// bloco atual, não libera nada. Caso contrário, aloca um bloco novo,
// copia os dados e libera o antigo.
pub fn realloc(ptr: ?*u8, size: usize, old_size: usize) ?[*]u8 {
    if (ptr == null) return malloc(size);
    if (size == 0) {
        free(ptr, old_size);
        return null;
    }
    const aligned_new = (size + 7) & ~@as(usize, 7);
    const aligned_old = (old_size + 7) & ~@as(usize, 7);
    if (aligned_new <= aligned_old) return ptr;
    const n = malloc(aligned_new) orelse return null;
    const copy = if (old_size < aligned_new) old_size else aligned_new;
    @memcpy(n[0..copy], ptr[0..copy]);
    free(ptr, old_size);
    return n;
}

// Retorna o número de bytes de dados atualmente alocados.
pub fn heap_used() usize {
    return used_bytes;
}

// Retorna estatísticas do heap: total, usado e livre.
pub fn heap_stats() struct {
    total: usize,
    used: usize,
    free: usize,
} {
    return .{
        .total = HEAP_SIZE,
        .used = used_bytes,
        .free = HEAP_SIZE - used_bytes,
    };
}
