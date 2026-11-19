# OvsbOS ORRA - Makefile
# Raiz fica limpa: TUDO (kernel.elf, .iso, logs, iso staging) vai para build/.

BUILD_DIR := build
ISO_DIR   := $(BUILD_DIR)/iso
TARGET_DIR := target/x86_64-unknown-none/release
KERNEL    := $(BUILD_DIR)/kernel.elf
ISO       := $(BUILD_DIR)/ovsbos-orra.iso
KERNEL_BIN := $(TARGET_DIR)/ovsbos-orra

RUST_SOURCES := $(shell find src -name '*.rs' 2>/dev/null) build.rs Cargo.toml

.PHONY: all kernel iso clean run

all: $(ISO)

kernel: $(KERNEL)

iso: $(ISO)

# Compila o Rust e move o ELF para build/kernel.elf (raiz nunca suja).
$(KERNEL): $(RUST_SOURCES)
	cargo build --release
	mkdir -p $(BUILD_DIR)
	cp $(KERNEL_BIN) $(KERNEL)

# ISO Multiboot2 via grub-mkrescue, staging e saida dentro de build/.
$(ISO): $(KERNEL)
	mkdir -p $(ISO_DIR)/boot/grub
	cp $(KERNEL) $(ISO_DIR)/boot/kernel.elf
	printf '%s\n' \
		'set timeout=0' \
		'menuentry "OvsbOS ORRA" {' \
		'    multiboot2 /boot/kernel.elf' \
		'    boot' \
		'}' > $(ISO_DIR)/boot/grub/grub.cfg
	grub-mkrescue -o $@ $(ISO_DIR)

run: $(ISO)
	qemu-system-x86_64 -cdrom $(ISO) -serial stdio -m 256

clean:
	rm -rf $(BUILD_DIR) target
