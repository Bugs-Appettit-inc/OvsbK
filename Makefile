# OvsbOS ORRA - Makefile
# Raiz fica limpa: TUDO (kernel.elf, .iso, logs, iso staging) vai para build/.
#
# Pacotes exigidos no host (Ubuntu): nasm, qemu-system-x86, grub2-common,
# grub-pc-bin (sem ele o grub-mkrescue gera ISO sem boot El Torito — ver
# docs/boot/boot.asm.md), xorriso, mtools. Rust via rustup (target
# x86_64-unknown-none) + nasm no PATH.

BUILD_DIR := build
ISO_DIR   := $(BUILD_DIR)/iso
TARGET_DIR := target/x86_64-unknown-none/release
KERNEL    := $(BUILD_DIR)/kernel.elf
ISO       := $(BUILD_DIR)/ovsbos-orra.iso
KERNEL_BIN := $(TARGET_DIR)/ovsbos-orra

RUST_SOURCES := $(shell find src -name '*.rs' 2>/dev/null) build.rs Cargo.toml
ASM_SOURCES := $(shell find src -name '*.asm' 2>/dev/null) src/boot/linker.ld
USERLAND_ELFS := userland/build/shell.elf userland/build/hello.elf userland/build/linux-hello.elf userland/build/busybox

.PHONY: all kernel iso clean run userland

all: $(ISO)

kernel: $(KERNEL)

iso: $(ISO)

# Userland (ELFs estaticos) antes do kernel: o initramfs os embute
# via include_bytes! (src/kernel/initramfs.rs). O alvo e phony e tem
# receita propria: `make -C userland` e incremental e recompila o
# que mudou (shell.elf depende de shell/main.c). Nao depender dos
# arquivos $(USERLAND_ELFS) aqui: eles existem e nao tem pre-requisitos,
# entao o make os consideraria atualizados e nunca chamaria o sub-make.
userland:
	$(MAKE) -C userland

# Compila o Rust e move o ELF para build/kernel.elf (raiz nunca suja).
# Depende do alvo `userland` (phony): ele sempre roda `make -C userland`,
# que e incremental e so recompila o que mudou (shell.elf depende de
# shell/main.c). Sem isso, editar o shell nao reconstruia a ISO.
$(KERNEL): $(RUST_SOURCES) $(ASM_SOURCES) userland
	cargo build --release
	mkdir -p $(BUILD_DIR)
	cp $(KERNEL_BIN) $(KERNEL)

# ISO Multiboot2 via grub-mkrescue, staging e saida dentro de build/.
$(ISO): $(KERNEL)
	mkdir -p $(ISO_DIR)/boot/grub
	cp $(KERNEL) $(ISO_DIR)/boot/kernel.elf
# GRUB precisa de gfxterm + gfxmode para programar o modo VBE pedido
	# no header Multiboot2 (tag 6, 1280x800x32): sem isso ele entrega
	# a tag fb de texto (0xb8000, 80x25) e o vesa.rs nao tem fb grafico.
	printf '%s\n' \
		'insmod vbe' \
		'insmod vga' \
		'insmod video_bochs' \
		'insmod video_cirrus' \
		'set gfxmode=1024x768x32' \
		'set gfxpayload=keep' \
		'terminal_output gfxterm' \
		'set timeout=0' \
		'menuentry "OvsbOS ORRA" {' \
		'    multiboot2 /boot/kernel.elf' \
		'    boot' \
		'}' > $(ISO_DIR)/boot/grub/grub.cfg
	grub-mkrescue -o $@ $(ISO_DIR)

run: $(ISO)
	qemu-system-x86_64 -cdrom $(ISO) -serial stdio -m 1024

clean:
	rm -rf $(BUILD_DIR) target userland/build
