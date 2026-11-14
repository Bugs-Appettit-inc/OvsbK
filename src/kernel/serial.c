// OvsbOS Redondo - Fase 1 - baixo nivel: porta serial COM1 (outb)
#include "serial.h"

static inline void outb(unsigned short port, unsigned char data) {
    asm volatile ("outb %0, %1" : : "a" (data), "d" (port));
}

void serial_putchar(char c) {
    if (c == '\n') {
        serial_putchar('\r');
    }
    outb(0x3F8, (unsigned char)c);
}
