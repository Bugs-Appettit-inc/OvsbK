# OvsbMk (OvsbK) - Makefile do kernel isolado
# Compila apenas o kernel.elf (boot, ring 3, syscalls, drivers) - sem userland.
# Kernel em Zig 0.17.1 (build.zig) + objetos assembly pré-compilados.
# Assembly: boot.asm via NASM, .S via GNU as.

BUILD_DIR := build
ZIG := /home/gabicnt/.local/zig-x86_64-linux-0.17.1/zig

.PHONY: all clean run

all: $(BUILD_DIR)/kernel.elf

ASM_OBJS := $(BUILD_DIR)/boot.o $(BUILD_DIR)/isr_entry.o $(BUILD_DIR)/context_switch.o $(BUILD_DIR)/virtio_gpu.o $(BUILD_DIR)/serial.o $(BUILD_DIR)/vesa.o $(BUILD_DIR)/userland_stub.o

$(BUILD_DIR)/kernel.elf: build.zig $(ASM_OBJS) src/main.zig src/kernel/kmain.zig src/kernel/process.zig src/kernel/memory.zig src/kernel/idt.zig src/kernel/tss.zig src/kernel/syscall.zig src/kernel/drivers.zig src/kernel/mouse.zig src/kernel/keyboard.zig src/kernel/virtio_gpu.c src/kernel/serial.c src/drivers/vesa.c src/userland_stub.c src/boot/linker.ld
	mkdir -p $(BUILD_DIR)
	$(ZIG) build -Doptimize=ReleaseFast
	cp zig-out/boot/kernel $@

$(BUILD_DIR)/boot.o: src/boot/boot.asm | $(BUILD_DIR)
	nasm -f elf64 -o $@ $<

$(BUILD_DIR)/isr_entry.o: src/kernel/isr_entry.S | $(BUILD_DIR)
	as --64 -o $@ $<

$(BUILD_DIR)/context_switch.o: src/kernel/context_switch.S | $(BUILD_DIR)
	as --64 -o $@ $<

CC_FLAGS := -ffreestanding -fno-stack-protector -O2 -fPIC -mno-avx -mno-avx2 -mno-sse4.1 -mno-sse4.2 -mno-ssse3

$(BUILD_DIR)/virtio_gpu.o: src/kernel/virtio_gpu.c | $(BUILD_DIR)
	$(ZIG) cc $(CC_FLAGS) -c -o $@ $<

$(BUILD_DIR)/serial.o: src/kernel/serial.c | $(BUILD_DIR)
	$(ZIG) cc $(CC_FLAGS) -c -o $@ $<

$(BUILD_DIR)/vesa.o: src/drivers/vesa.c | $(BUILD_DIR)
	$(ZIG) cc $(CC_FLAGS) -c -o $@ $<

$(BUILD_DIR)/userland_stub.o: src/userland_stub.c | $(BUILD_DIR)
	$(ZIG) cc $(CC_FLAGS) -c -o $@ $<

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR) zig-out
	rm -f kernel.elf

run: $(BUILD_DIR)/kernel.elf
	rm -rf $(BUILD_DIR)/iso
	mkdir -p $(BUILD_DIR)/iso/boot/grub
	cp $(BUILD_DIR)/kernel.elf $(BUILD_DIR)/iso/boot/kernel.elf
	printf 'set timeout=0\nmenuentry "OvsbMk" {\n\tmultiboot2 /boot/kernel.elf\n\tboot\n}\n' > $(BUILD_DIR)/iso/boot/grub/grub.cfg
	grub-mkrescue -o $(BUILD_DIR)/ovsbk.iso $(BUILD_DIR)/iso 2>/dev/null
	qemu-system-x86_64 -cdrom $(BUILD_DIR)/ovsbk.iso -boot d -vga virtio -serial stdio -display none -m 256
