# OvsbOS ORRA — A Bússola do Reboot

## 1. Contexto

O **OvsbOS ORRA** é a reescrita do kernel do OvsbOS, migrando de Zig/C para **Rust**. O ponto de partida é o **OvsbOS Redondo** (kernel Zig + trechos C/ASM): boot, ABI de syscalls, userland e drivers são preservados; o motor do kernel é reescrito em Rust moderno, sem dívida do protótipo anterior.

## 2. Regras Fundamentais

1. **Kernel em Rust puro.** Todo o código em `src/kernel/` e `src/drivers/` é Rust com `#![no_std]` e `#![no_main]`. Assembly fica restrito ao bootstrap (`src/boot/boot.asm`) e, se necessário, stubs de baixo nível (ISR, context switch) — nada de Zig nem C no kernel.
2. **Userland continua em Ring 3.** Apps, compositor e shell em `userland/` não mudam de contrato: syscalls, ABIs e nomes de interfaces permanecem os mesmos do Redondo. Mudança de ABI só com quebra de compatibilidade documentada.
3. **Documentação viva, um `.md` para cada `.rs`.** Cada arquivo `.rs` do projeto tem um `.md` espelhado em `docs/` (ex: `src/kernel/main.rs` → `docs/kernel/main.rs.md`). O `.md` é atualizado junto com o código.
4. **Raiz limpa.** A raiz contém APENAS código-fonte, configuração e documentação. Binários (`kernel.elf`, `.iso`), staging de ISO, logs e `target/` vão exclusivamente para `build/` (e ficam fora do Git — ver `.gitignore`).
5. **Nada de código datado.** Rust estável (`rustc`/`cargo`), `x86_64-unknown-none`, Multiboot2 + GRUB. Dependências essenciais: `x86_64`, `spin`.

## 3. Arquitetura de Pastas

```
OvsbOS-ORRA/
├── Cargo.toml            # crate do kernel (binário no_std)
├── Makefile              # clean / build / ISO — tudo joga em build/
├── build.rs              # monta boot.asm (nasm) e injeta na linkagem
├── Reboot.md             # este arquivo (bússola)
├── .cargo/config.toml    # target bare-metal + linker.ld
├── src/
│   ├── boot/             # boot.asm, linker.ld (herdados do Redondo)
│   ├── kernel/           # motor Rust: main.rs, memory.rs, process.rs, ...
│   └── drivers/          # mouse.rs, virtio_gpu.rs, serial.rs, ...
├── userland/             # Ring 3: apps/, compositor/, libc/ (copiados do Redondo)
├── docs/                 # documentação espelhada (um .md por arquivo de código)
└── build/                # TUDO que o compilador gera (gitignored)
    ├── kernel.elf
    ├── ovsbos-orra.iso
    └── iso/              # staging do grub-mkrescue
```

## 4. Padrão de Documentação (LLM Readable)

Leitura em cascata: (1) este `Reboot.md`, (2) o `.md` do arquivo em `docs/`, (3) links no `.md` para o resto.

### Template Obrigatório para CADA arquivo `.md`

```markdown
# [Nome do Módulo] - [Função]

**Caminho do Código:** `[src/kernel/main.rs]`
**Linguagem:** Rust
**Depende de:** [links para outros .md]
**É dependência de:** [links para quem usa este módulo]

## 📌 Responsabilidade
- O que este arquivo faz.

## ⚙️ Detalhes de Implementação
- Funções/estruturas principais.

## 🔗 Interligações
- **Conexão com Kernel:** ...
- **Conexão com Userland:** ...

## 💡 Notas e Débitos Técnicos
- O que falta / pendências.
```

## 5. Contratos Preservados (não quebrar)

- **Syscalls** (`exit`, `write`, `read`, `open`, `fb_info`, `fb_flush`, `yield`, ...): nomes, números e assinaturas do Redondo.
- **Userland**: `userland/compositor/`, `userland/apps/ovsb_shell/` rodam em **Ring 3** com a mesma GDT/TSS/IDT (vetor 0x80, DPL=3).
- **Boot**: Multiboot2 + GRUB, kernel em `0x08000000`, entry `_start` (ASM) → `kmain` (Rust).

## 6. Roadmap (ordem estrita, bottom-up)

- [x] **Fase 1 (base):** boot + `kmain` Rust com Hello World no serial.
- [x] **Fase 2:** memória (free-list/heap com coalescência) e verificação da
      paginação do bootstrap. Validada no QEMU: `paginas: OK, heap mapeado: OK`
      e `heap OK (Box::new(42) @ 0x...)`.
- [ ] **Fase 3:** syscalls e Ring 3 (IDT, TSS, context switch em Rust/ASM).
- [ ] **Fase 4:** drivers (mouse PS/2, virtio-gpu) em `src/drivers/*.rs`.
- [ ] **Fase 5:** userland básico no pipeline ORRA (shell + compositor já copiados).
- [ ] **Fase 6:** subsistema gráfico completo.

### 6.0 Módulos de lógica pura do Grupo 1 (validáveis em host)

Portados e validados contra o Zig (ground truth gravado em harness de host):

| Módulo | Estado | Validação |
| --- | --- | --- |
| `src/kernel/memory.rs` | portado | offsets de payload idênticos ao `memory.zig`; coalescência com 15×65535 em ordem inversa |
| `src/kernel/mouse.rs` | portado (lógica pura) | 6 casos + raw buffer idênticos ao `mouse.zig` |

Pendentes do Grupo 1: teclado (tabelas de scancode + máquina de estado),
processos (PCB/escalonador), syscalls (tabela/`path_eq`/errno), IDT (layout de
entrada) e `vesa_mmap` (checagem de janela).

## 6.1 Protocolo para LLMs

1. Ler este `Reboot.md`.
2. Ler o `.md` de `docs/` do arquivo que vai mexer.
3. Consultar `~/OvsbOs/Ovsb.Os-redondo` (e o antigo `~/OvsbOs`) como **referência lógica** — reescrever em Rust limpo, não copiar cegamente.
4. Não alterar contratos de syscall/ABI.
5. Atualizar o `.md` correspondente após cada mudança de código.
