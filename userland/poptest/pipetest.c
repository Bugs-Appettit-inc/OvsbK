// pipetest: diagnostico minimo do pipe (popen manual).
// Modo 1 (sem arg): filho escreve direto no pipe (sem execve).
// Modo 2 ("exec"): filho faz dup2 + execve /bin/echo (igual ao popen).
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <sys/wait.h>
int main(int argc, char **argv) {
    int exec_mode = argc > 1 && strcmp(argv[1], "exec") == 0;
    printf("pipetest: inicio modo=%s\n", exec_mode ? "exec" : "direto");
    int fds[2];
    if (pipe(fds) != 0) { printf("pipe falhou errno=%d\n", errno); return 1; }
    printf("pipe fds=%d,%d\n", fds[0], fds[1]);
    pid_t pid = fork();
    printf("fork -> %d\n", (int)pid);
    if (pid == 0) {
        if (!exec_mode) {
            const char *m = "PIPE-OK\n";
            printf("filho m=%p [%02x %02x %02x %02x]\n", (void*)m,
                   (unsigned char)m[0], (unsigned char)m[1],
                   (unsigned char)m[2], (unsigned char)m[3]);
            ssize_t n = write(fds[1], m, strlen(m));
            printf("filho write=%d errno=%d\n", (int)n, errno);
            _exit(0);
        }
        // igual ao filho do popen("r"): stdout = ponta de escrita
        if (dup2(fds[1], 1) < 0) { printf("filho dup2 falhou errno=%d\n", errno); _exit(127); }
        close(fds[0]);
        close(fds[1]);
        char *ea[] = { "echo", "PIPE-EXEC-OK", NULL };
        execve("/bin/echo", ea, NULL);
        printf("filho execve falhou errno=%d\n", errno);
        _exit(127);
    }
    close(fds[1]);
    char buf[64] = {0};
    ssize_t n = read(fds[0], buf, sizeof buf - 1);
    printf("pai read=%d hex=[%02x %02x %02x %02x %02x %02x %02x %02x] buf=[%s] errno=%d\n",
           (int)n, (unsigned char)buf[0], (unsigned char)buf[1],
           (unsigned char)buf[2], (unsigned char)buf[3],
           (unsigned char)buf[4], (unsigned char)buf[5],
           (unsigned char)buf[6], (unsigned char)buf[7], buf, errno);
    int st = 0;
    pid_t w = waitpid(pid, &st, 0);
    printf("pai waitpid=%d st=%d\n", (int)w, st);
    printf("pipetest: fim\n");
    return 0;
}
