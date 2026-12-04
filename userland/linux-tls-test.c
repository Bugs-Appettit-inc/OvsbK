// Teste minimo: arch_prctl(SET_FS) + set_tid_address + write + exit_group
// Isola o caminho do BusyBox (__set_thread_area) sem o resto do musl.
__asm__(
".text\n"
".globl _start\n"
"_start:\n"
"  mov $0x1002, %edi\n"      // ARCH_SET_FS
"  lea tlsblock(%rip), %rsi\n"
"  mov $158, %eax\n"         // arch_prctl
"  syscall\n"
"  mov %rax, %r12\n"         // salva retorno do arch_prctl
"  lea tidaddr(%rip), %rdi\n"
"  mov $218, %eax\n"         // set_tid_address
"  syscall\n"
"  mov %rax, %r13\n"         // salva retorno do set_tid_address
// escreve "arch=" + digito + " tid=" + digito + "\n" via write
"  lea msg(%rip), %rsi\n"
"  mov %r12, %rax\n"
"  add $'0', %al\n"
"  mov %al, msg+5(%rip)\n"
"  mov %r13, %rax\n"
"  add $'0', %al\n"
"  mov %al, msg+11(%rip)\n"
"  mov $1, %edi\n"
"  mov $12, %edx\n"
"  mov $1, %eax\n"           // write
"  syscall\n"
"  xor %edi, %edi\n"
"  mov $231, %eax\n"         // exit_group
"  syscall\n"
".data\n"
"msg: .ascii \"arch=0 tid=0\\n\"\n"
".bss\n"
"  .align 16\n"
"tlsblock: .space 64\n"
"tidaddr: .space 8\n"
);
