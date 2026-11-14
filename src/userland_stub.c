// OvsbK - stub das entradas de userland para build kernel-only.
// No repo completo (Ovsb.Os-redondo) o kernel linka compositor e shell de C;
// aqui nao ha pasta userland. kmain.zig declara estes dois simbolos como
// extern e comeca processos em ring 3 neles, entao o stub apenas cede a CPU
// via yield (int 0x80, rax=17) num loop infinito, mantendo o round-robin do
// escalonador (init/child) funcionando sem preencher a tela.

static void sys_yield(void) {
    __asm__ volatile ("int $0x80" : : "a" (17) : "memory");
}

void ovsb_compositor_entry(void) {
    for (;;) sys_yield();
}

void ovsb_shell_entry(void) {
    for (;;) sys_yield();
}
