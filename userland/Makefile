# OvsbOS ORRA - Makefile do userland (Fase 5-6).
#
# Cada programa e um ELF64 estatico, -nostdlib, -no-pie, com entry
# `_start` e base propria (-Ttext), para o carregador ELF do kernel
# (src/compat/linux/elf.rs) carregar os segmentos PT_LOAD no p_vaddr.
# A saida vai para userland/build/ e o kernel os embute no initramfs
# (src/kernel/initramfs.rs, via include_bytes!).
#
# O servidor X e o WM/terminal (Fase 6) sao compilados aqui tambem.

BUILD_DIR := build
CC := gcc
CFLAGS := -nostdlib -static -no-pie -Os -fno-stack-protector \
          -fno-pie -mno-red-zone -fno-builtin -Wall -Wextra -Wno-unused-parameter \
          -Wl,--build-id=none
LDFLAGS := -T link.ld

# (binario, fonte, base)
PROGS := shell.elf hello.elf linux-hello.elf linux-tls-test.elf epoll-test.elf drm-test.elf

all: $(PROGS:%=$(BUILD_DIR)/%) $(BUILD_DIR)/busybox x11

# BusyBox: binario estatico musl baixado (userland/busybox/busybox,
# ver docs/userland/busybox.md) — copiado para build/ e embutido no
# initramfs como /bin/busybox. Nao e compilado aqui.
$(BUILD_DIR)/busybox: busybox/busybox
	@mkdir -p $(BUILD_DIR)
	cp busybox/busybox $@
	chmod +x $@

$(BUILD_DIR)/shell.elf: shell/main.c link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x03000000 $(LDFLAGS) -o $@ shell/main.c

$(BUILD_DIR)/hello.elf: hello.c link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02100000 $(LDFLAGS) -o $@ hello.c

$(BUILD_DIR)/linux-hello.elf: linux-hello.c link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02500000 $(LDFLAGS) -o $@ linux-hello.c

$(BUILD_DIR)/linux-tls-test.elf: linux-tls-test.c link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02600000 $(LDFLAGS) -o $@ linux-tls-test.c

$(BUILD_DIR)/epoll-test.elf: epoll-test.c link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02700000 $(LDFLAGS) -o $@ epoll-test.c

$(BUILD_DIR)/drm-test.elf: drm-test.c link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02800000 $(LDFLAGS) -o $@ drm-test.c

# Alvos da Fase 6 (servidor X, WM, terminal) — adicionados depois.
x11: $(BUILD_DIR)/x11.elf $(BUILD_DIR)/wm.elf $(BUILD_DIR)/term.elf

$(BUILD_DIR)/x11.elf: x11/server.c x11/libx11.c x11/libx11.h link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02200000 $(LDFLAGS) -o $@ x11/server.c x11/libx11.c

$(BUILD_DIR)/wm.elf: x11/wm.c x11/libx11.c x11/libx11.h link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02300000 $(LDFLAGS) -o $@ x11/wm.c x11/libx11.c

$(BUILD_DIR)/term.elf: x11/term.c x11/libx11.c x11/libx11.h link.ld
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -Ttext=0x02400000 $(LDFLAGS) -o $@ x11/term.c x11/libx11.c

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean x11
