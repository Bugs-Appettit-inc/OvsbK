// OvsbOS ORRA - Teste do caminho de dados do pty (master -> slave).
//
// openpty + fork: o filho roda `cat` no slave (le stdin, ecoa p/
// stdout); o pai escreve "hello\n" no master e le de volta.
// Se o pai ler "hello", o pty passa dados nos dois sentidos (o
// problema do st nao e o pty — e o ash). Se nao ler nada, o caminho
// master -> slave esta quebrado no kernel (socket do pty).
// Uso: ptyio  (no shell ovsb; saida no serial). Base 0x31E00000.

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <pty.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <errno.h>

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    int master = -1, slave = -1;
    if (openpty(&master, &slave, NULL, NULL, NULL) != 0) {
        printf("ptyio: openpty falhou errno=%d\n", errno);
        return 1;
    }
    printf("ptyio: openpty ok master=%d slave=%d\n", master, slave);
    pid_t pid = fork();
    if (pid == 0) {
        // Filho: cat no slave (stdin/stdout/stderr = slave).
        close(master);
        setsid();
        dup2(slave, 0);
        dup2(slave, 1);
        dup2(slave, 2);
        if (slave > 2)
            close(slave);
        char *argv[] = { "cat", NULL };
        execv("/bin/cat", argv);
        printf("ptyio: filho: exec cat falhou errno=%d\n", errno);
        _exit(1);
    }
    close(slave);
    // Pai: escreve no master e espera o eco.
    const char *msg = "hello\n";
    ssize_t w = write(master, msg, strlen(msg));
    printf("ptyio: pai escreveu %d bytes no master\n", (int)w);
    // Le de volta com timeout (select 5 s).
    char buf[256];
    int got = 0;
    for (int i = 0; i < 50 && !got; i++) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(master, &rfds);
        struct timeval tv = { 0, 100000 }; // 100 ms
        int r = select(master + 1, &rfds, NULL, NULL, &tv);
        if (r > 0) {
            ssize_t n = read(master, buf, sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = 0;
                printf("ptyio: pai leu %d bytes do master: [%s]\n", (int)n, buf);
                got = 1;
            } else {
                printf("ptyio: read retornou %d errno=%d\n", (int)n, errno);
            }
        }
    }
    if (!got)
        printf("ptyio: NADA de volta em 5 s (master->slave ou slave->master quebrado)\n");
    // Mata o filho e sai.
    kill(pid, 9);
    int st = 0;
    waitpid(pid, &st, 0);
    printf("ptyio: fim\n");
    return 0;
}
