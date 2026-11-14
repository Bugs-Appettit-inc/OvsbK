# Alocador de memória (`memory.zig`) — Free-list allocator

**Caminho do Código:** `[src/kernel/memory.zig]`
**Linguagem:** Zig 0.17 (freestanding)
**Depende de:** (nenhum)
**É dependência de:** [main.zig](main.zig.md)

## 📌 Responsabilidade
- Prover um alocador de memória simples baseado em **free-list** estático, com `malloc`/`free`.

## ⚙️ Detalhes de Implementação
- `HEAP_SIZE = 65536` (64 KiB); a heap fica em `.bss`.
- `FreeBlock = struct { size: usize, next: ?*FreeBlock }` — cabeçalho de 16 bytes.
- `alloc_init()`: marca o heap como um único bloco livre.
- `malloc(size)`: encontra bloco livre, alinha a 8 bytes, divide se couber, retorna ponteiro dos dados.
- `free()` insere o bloco de volta na lista, mantendo a lista ordenada por endereço, e **faz coalescência** dos blocos vizinhos adjacentes para evitar fragmentação.

## 🔗 Interligações
- **Conexão com Kernel:** usado por `main.zig` (via `memory.*`) e `process.zig` (via `malloc` para alocar PCB).
- **Linkagem:** compilado por `zig build-obj` no Makefile; `memory.o` exporta `malloc`, `free`, `alloc_init`.

## 💡 Notas e Débitos Técnicos
- A seção `.heap` é reservada no linker.ld; o array `heap` fica em `.bss`.
- `free()` não faz coalescência de vizinhos (débito aberto).
