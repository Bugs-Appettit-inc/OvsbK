// /bin/hello — programa de teste do carregador ELF + execve (Fase 5).
// ELF estatico, -nostdlib, syscalls nativas via int 0x80.
// Imprime uma linha e sai com codigo 0.

static long sys_write(int fd, const void *buf, unsigned long count) {
    long r;
    __asm__ volatile ("int $0x80" : "=a"(r)
                      : "a"(2L), "D"((long)fd), "S"((long)buf), "d"((long)count)
                      : "rcx", "r11", "memory");
    return r;
}

static _Noreturn void sys_exit(int code) {
    __asm__ volatile ("int $0x80" :: "a"(1L), "D"((long)code) : "rcx", "r11", "memory");
    __builtin_unreachable();
}

__attribute__((used)) void _start(void) {
    const char *msg = "hello do initramfs (execve OK, pid novo)\n";
    unsigned long n = 0;
    while (msg[n]) n++;
    sys_write(1, msg, n);
    sys_exit(0);
}
