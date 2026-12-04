// OvsbOS ORRA - build script do kernel.
// Monta o bootstrap assembly (NASM) e o injeta na linkagem do rustc.
//
// O script do linker (src/boot/linker.ld) e aplicado via rustflags
// (.cargo/config.toml) com -C link-arg=-Tsrc/boot/linker.ld e
// -C relocation-model=static. O build.rs apenas monta os arquivos .asm e
// passa os objetos para a linkagem do rustc.
//
// O cabecalho Multiboot2 fica nos primeiros bytes do ELF gracas ao linker.ld
// (secao .multiboot escrita primeiro) e ao --build-id=none (nao incluido aqui
// por nao interferir; o script ja posiciona corretamente).
//
// Arquivos ASM montados (Fase 3):
//   src/boot/boot.asm              - bootstrap Multiboot2 + Long Mode
//   src/kernel/syscall_entry.asm   - stubs ISR + entradas int 0x80 / syscall
//   src/kernel/context_switch.asm  - context switch + entrada no Ring 3

use std::process::Command;

fn assemble(src: &str, out_dir: &str, name: &str) -> String {
    let obj = format!("{out_dir}/{name}.o");
    let status = Command::new("nasm")
        .args(["-f", "elf64", "-o", &obj, src])
        .status()
        .expect("nasm nao encontrado - instale o pacote 'nasm'");
    assert!(status.success(), "nasm falhou ao montar {src}");
    println!("cargo:rerun-if-changed={src}");
    obj
}

fn main() {
    let out_dir = std::env::var("OUT_DIR").expect("OUT_DIR definido pelo cargo");

    let boot_obj = assemble("src/boot/boot.asm", &out_dir, "boot");
    let syscall_entry_obj =
        assemble("src/kernel/syscall_entry.asm", &out_dir, "syscall_entry");
    let context_switch_obj =
        assemble("src/kernel/context_switch.asm", &out_dir, "context_switch");

    // Passa os objetos para a linkagem do rustc.
    println!("cargo:rustc-link-arg={boot_obj}");
    println!("cargo:rustc-link-arg={syscall_entry_obj}");
    println!("cargo:rustc-link-arg={context_switch_obj}");
    println!("cargo:rerun-if-changed=src/boot/linker.ld");
}
