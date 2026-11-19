// OvsbOS ORRA - build script do kernel.
// Monta o bootstrap assembly (NASM) e o injeta na linkagem do rustc.
//
// O script do linker (src/boot/linker.ld) e aplicado via rustflags
// (.cargo/config.toml) com -C link-arg=-Tsrc/boot/linker.ld e
// -C relocation-model=static. O build.rs apenas monta o boot.asm e passa o
// objeto para a linkagem.
//
// O cabecalho Multiboot2 fica nos primeiros bytes do ELF graças ao linker.ld
// (secao .multibook escrita primeiro) e ao --build-id=none (nao incluido aqui
// por nao interferir; o script ja posiciona corretamente).

use std::process::Command;

fn main() {
    let out_dir = std::env::var("OUT_DIR").expect("OUT_DIR definido pelo cargo");
    let boot_obj = format!("{out_dir}/boot.o");

    let status = Command::new("nasm")
        .args(["-f", "elf64", "-o", &boot_obj, "src/boot/boot.asm"])
        .status()
        .expect("nasm nao encontrado - instale o pacote 'nasm'");
    assert!(status.success(), "nasm falhou ao montar src/boot/boot.asm");

    // Passa o objeto do bootstrap para a linkagem do rustc.
    println!("cargo:rustc-link-arg={boot_obj}");
    println!("cargo:rerun-if-changed=src/boot/boot.asm");
    println!("cargo:rerun-if-changed=src/boot/linker.ld");
}
