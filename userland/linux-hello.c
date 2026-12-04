// /bin/linux-hello — programa de teste do modo Linux (Fase 5, Reboot §8).
// ELF estatico, -nostdlib, syscalls LINUX via instrucao `syscall`:
//   write = 1, exit_group = 231. O kernel traduz para o nativo
//   (src/compat/linux/star.rs). Prova que um binario Linux (sem libc,
//   estatico) roda via execve sem reescrita.

static long sys_linux(long num, long a1, long a2, long a3) {
    long r;
    __asm__ volatile ("syscall"
                      : "=a"(r)
                      : "a"(num), "D"(a1), "S"(a2), "d"(a3)
                      : "rcx", "r11", "memory");
    return r;
}

__attribute__((used)) void _start(void) {
    const char *msg = "linux-hello: syscall Linux OK (write=1, exit_group=231)\n";
    const char *msg2 = "linux-hello: segundo write OK\n";
    unsigned long n = 0;
    while (msg[n]) n++;
    sys_linux(1, 1, (long)msg, (long)n);
    // Segundo syscall Linux em sequencia: se falhar aqui, o problema
    // e o segundo `syscall`/`sysret`, nao o exit_group em si.
    unsigned long n2 = 0;
    while (msg2[n2]) n2++;
    sys_linux(1, 1, (long)msg2, (long)n2);
    sys_linux(231, 0, 0, 0);
    __builtin_unreachable();
}
