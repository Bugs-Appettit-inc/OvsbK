# Root do módulo Zig — Shim exportado do kernel

**Caminho do Código:** `[src/main.zig]`
**Linguagem:** Zig 0.17 (freestanding)
**Depende de:** [kernel/main.zig](kernel/main.zig.md)
**É dependência de:** `Makefile` (regra `build/main.o`), [boot.asm](boot/boot.asm.md)

## 📌 Responsabilidade

- Ser o arquivo de entrada do `zig build-obj` para que os `@import` relativas deste kernel funcionem.
- Exportar o símbolo `kmain`, que o `boot.asm` espera, delegando para `src/kernel/main.zig`.

## ⚙️ Detalhes de Implementação

- `src/main.zig` existe porque `src/kernel/main.zig` importa `../drivers/mouse.zig`; importar de fora do módulo causaria o erro `import of file outside module path`.
- `src/kernel/main.zig` hoje expõe `pub fn kmain`, não `export fn kmain`; apenas este shim exporta o símbolo.

## 🔗 Interligações

- **Conexão com Makefile:** o `Makefile` compila `src/main.zig` e linka `build/main.o` com os objetos ASM/C.
- **Conexão com Boot:** `boot.asm` chama `kmain` e o símbolo exportado vem deste arquivo.

## 💡 Notas e Débitos Técnicos

- Um único objeto Zig é intencional: separar os arquivos Zig duplicaria globais de `process.zig` entre objetos.
