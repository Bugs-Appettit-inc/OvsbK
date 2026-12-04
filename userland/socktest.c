// socktest — sonda crua do socket do X (:0) sem libX11: testa connect
// no caminho de arquivo e no abstrato, e se conectar, tenta escrever
// e ler com timeout (poll 2 s). Uso: comando `socktest` no shell.
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>

static void probe(const char *label, const char *path, int abstract) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { printf("socktest: %s socket falhou errno=%d\n", label, errno); return; }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    socklen_t len;
    if (abstract) {
        // sun_path[0]=0 + nome sem a barra inicial do NUL.
        addr.sun_path[0] = '\0';
        memcpy(addr.sun_path + 1, path, strlen(path));
        len = 2 + 1 + (socklen_t)strlen(path);
    } else {
        strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);
        len = 2 + (socklen_t)strlen(addr.sun_path) + 1;
    }
    printf("socktest: %s connect len=%d ... ", label, (int)len);
    fflush(stdout);
    int r = connect(fd, (struct sockaddr *)&addr, len);
    printf("ret=%d errno=%d\n", r, r < 0 ? errno : 0);
    if (r == 0) {
        const char *msg = "HELLO";
        ssize_t w = write(fd, msg, 5);
        printf("socktest: %s write=%d errno=%d\n", label, (int)w, w < 0 ? errno : 0);
        struct pollfd pfd = { .fd = fd, .events = POLLIN, .revents = 0 };
        int pr = poll(&pfd, 1, 2000);
        printf("socktest: %s poll=%d revents=0x%x\n", label, pr, pfd.revents);
        if (pr > 0 && (pfd.revents & POLLIN)) {
            char buf[64];
            ssize_t n = read(fd, buf, sizeof(buf) - 1);
            printf("socktest: %s read=%d errno=%d\n", label, (int)n, n < 0 ? errno : 0);
        }
    }
    close(fd);
}

static void probe_xsetup(void) {
    // Setup request X11 valido (12 bytes): 'l', pad, major=11,
    // minor=0, auth-name-len=0, auth-data-len=0, pad. Se o servidor
    // processar clientes, responde com o setup (sucesso=1).
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { printf("socktest: xsetup socket falhou errno=%d\n", errno); return; }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    addr.sun_path[0] = '\0';
    memcpy(addr.sun_path + 1, "/tmp/.X11-unix/X0", 17);
    socklen_t len = 2 + 1 + 17;
    int r = connect(fd, (struct sockaddr *)&addr, len);
    printf("socktest: xsetup connect ret=%d errno=%d\n", r, r < 0 ? errno : 0);
    if (r != 0) { close(fd); return; }
    unsigned char req[12] = { 'l', 0, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    ssize_t w = write(fd, req, 12);
    printf("socktest: xsetup write=%d errno=%d\n", (int)w, w < 0 ? errno : 0);
    struct pollfd pfd = { .fd = fd, .events = POLLIN, .revents = 0 };
    int pr = poll(&pfd, 1, 3000);
    printf("socktest: xsetup poll=%d revents=0x%x\n", pr, pfd.revents);
    if (pr > 0 && (pfd.revents & POLLIN)) {
        unsigned char buf[64];
        ssize_t n = read(fd, buf, 8);
        printf("socktest: xsetup read=%d bytes:", (int)n);
        for (ssize_t i = 0; i < n; i++) printf(" %02x", buf[i]);
        printf(" (byte0=1 => sucesso)\n");
    }
    close(fd);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("socktest: inicio\n");
    probe("arquivo", "/tmp/.X11-unix/X0", 0);
    probe("abstrato", "/tmp/.X11-unix/X0", 1);
    probe_xsetup();
    printf("socktest: OK\n");
    return 0;
}
