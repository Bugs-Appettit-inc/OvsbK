// ptytest — diagnostico do openpty() do st: testa cada passo
// (posix_openpt, grantpt, unlockpt, ptsname, open do slave) e o
// openpty() completo, imprimindo ret + errno de cada um. Uso:
// comando `ptytest` no shell. Base 0x31200000.
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <termios.h>
#include <pty.h>
#include <sys/ioctl.h>

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("ptytest: inicio\n");

    // openpty() completo (o que o st usa) — PRIMEIRO, antes de
    // qualquer passo manual, p/ isolar se o problema e ordem/estado.
    int pm = -1, ps = -1;
    errno = 0;
    int r = openpty(&pm, &ps, NULL, NULL, NULL);
    printf("ptytest: openpty#1 ret=%d errno=%d master=%d slave=%d\n",
           r, r < 0 ? errno : 0, pm, ps);
    if (r == 0) {
        printf("ptytest: openpty#1 isatty(slave)=%d\n", isatty(ps));
        close(pm);
        close(ps);
    }
    errno = 0;
    int pm2 = -1, ps2 = -1;
    int r2 = openpty(&pm2, &ps2, NULL, NULL, NULL);
    printf("ptytest: openpty#2 ret=%d errno=%d master=%d slave=%d\n",
           r2, r2 < 0 ? errno : 0, pm2, ps2);
    if (r2 == 0) { close(pm2); close(ps2); }

    int m = posix_openpt(O_RDWR | O_NOCTTY);
    printf("ptytest: posix_openpt ret=%d errno=%d\n", m, m < 0 ? errno : 0);
    if (m < 0) { printf("ptytest: FIM (sem ptmx)\n"); return 1; }

    errno = 0;
    int g = grantpt(m);
    printf("ptytest: grantpt ret=%d errno=%d\n", g, errno);

    errno = 0;
    int u = unlockpt(m);
    printf("ptytest: unlockpt ret=%d errno=%d\n", u, errno);

    errno = 0;
    char *name = ptsname(m);
    printf("ptytest: ptsname ret=%p errno=%d name=%s\n",
           (void *)name, errno, name ? name : "(null)");

    if (name) {
        errno = 0;
        int s = open(name, O_RDWR | O_NOCTTY);
        printf("ptytest: open(slave %s) ret=%d errno=%d\n", name, s, s < 0 ? errno : 0);
        if (s >= 0) {
            printf("ptytest: isatty(slave)=%d isatty(master)=%d\n",
                   isatty(s), isatty(m));
            struct termios tio;
            errno = 0;
            int t = tcgetattr(s, &tio);
            printf("ptytest: tcgetattr(slave) ret=%d errno=%d\n", t, t < 0 ? errno : 0);
            const char *msg = "ptytest-hello\n";
            ssize_t w = write(m, msg, strlen(msg));
            printf("ptytest: write(master)=%d errno=%d\n", (int)w, w < 0 ? errno : 0);
            char buf[64];
            ssize_t n = read(s, buf, sizeof(buf) - 1);
            printf("ptytest: read(slave)=%d errno=%d\n", (int)n, n < 0 ? errno : 0);
            if (n > 0) { buf[n] = 0; printf("ptytest: lido: %s", buf); }
            close(s);
        }
    }
    close(m);

    printf("ptytest: OK\n");
    return 0;
}
