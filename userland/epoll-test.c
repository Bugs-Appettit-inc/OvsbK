// epoll-test.c — teste do epoll (Linux 213/232/233/291) no ORRA.
// _start em asm puro, syscalls Linux via `syscall`.
// Cria epoll, pipe, adiciona o read-end ao epoll, escreve no pipe,
// epoll_wait deve retornar 1 evento. Escreve "epoll OK" e sai 0.
// Base 0x02700000.
__asm__(
    ".text\n"
    ".globl _start\n"
    "_start:\n"
    // pipe(pipefd) — num 22, rdi=&pipefd
    "lea pipefd(%rip), %rdi\n"
    "mov $22, %rax\n"
    "syscall\n"
    "cmp $0, %rax\n"
    "jl fail\n"
    // epoll_create1(0) — num 291, rdi=0
    "xor %rdi, %rdi\n"
    "mov $291, %rax\n"
    "syscall\n"
    "cmp $0, %rax\n"
    "jl fail\n"
    "mov %rax, %r12\n"          // r12 = epfd
    // epoll_ctl(epfd, ADD=1, fd=pipefd[0], &ev) — num 233
    // ev: events=EPOLLIN(1) u32 @+0, data=0x42 u64 @+4 (packed, 12 bytes)
    "movl $1, ev(%rip)\n"
    "movq $0x42, ev+4(%rip)\n"
    "mov %r12, %rdi\n"
    "mov $1, %rsi\n"             // ADD
    "mov pipefd(%rip), %edx\n"   // fd = pipe read end (32-bit -> zero-ext)
    "lea ev(%rip), %r10\n"
    "mov $233, %rax\n"
    "syscall\n"
    "cmp $0, %rax\n"
    "jl fail\n"
    // write(pipefd[1], "x", 1) — num 1
    "mov pipefd+4(%rip), %edi\n" // fd = pipe write end (32-bit -> zero-ext)
    "lea one(%rip), %rsi\n"
    "mov $1, %rdx\n"
    "mov $1, %rax\n"
    "syscall\n"
    "cmp $0, %rax\n"
    "jl fail\n"
    // epoll_wait(epfd, evs, 4, 1000) — num 232
    "mov %r12, %rdi\n"
    "lea evs(%rip), %rsi\n"
    "mov $4, %rdx\n"
    "mov $1000, %r10\n"
    "mov $232, %rax\n"
    "syscall\n"
    "cmp $1, %rax\n"             // espera exatamente 1 evento
    "jne fail\n"
    // checa evs[0].events == EPOLLIN(1) e evs[0].data == 0x42
    "movl evs(%rip), %eax\n"
    "cmp $1, %eax\n"
    "jne fail\n"
    "movq evs+4(%rip), %rax\n"
    "cmp $0x42, %rax\n"
    "jne fail\n"
    // write(1, "epoll OK\n", 9)
    "mov $1, %rdi\n"
    "lea okmsg(%rip), %rsi\n"
    "mov $9, %rdx\n"
    "mov $1, %rax\n"
    "syscall\n"
    // exit_group(0) — num 231
    "xor %rdi, %rdi\n"
    "mov $231, %rax\n"
    "syscall\n"
    "fail:\n"
    // write(1, "epoll FAIL\n", 11) e exit_group(1)
    "mov $1, %rdi\n"
    "lea failmsg(%rip), %rsi\n"
    "mov $11, %rdx\n"
    "mov $1, %rax\n"
    "syscall\n"
    "mov $1, %rdi\n"
    "mov $231, %rax\n"
    "syscall\n"
    ".data\n"
    "pipefd: .long 0, 0\n"
    "ev: .long 0\n"
    "    .quad 0\n"
    "evs: .zero 48\n"
    "one: .byte 0x78\n"
    "okmsg: .ascii \"epoll OK\\n\"\n"
    "failmsg: .ascii \"epoll FAIL\\n\"\n"
);
