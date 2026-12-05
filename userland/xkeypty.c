// OvsbOS ORRA - Cliente X minimo p/ isolar a digitacao no st.
//
// Cria uma janela, abre um pty, roda /bin/sh no slave. No KeyPress,
// converte com XLookupString e escreve no master; o que voltar do
// master e impresso no serial (stdout). Se "echo hi" voltar como "hi",
// o caminho X -> cliente -> pty -> ash funciona e o problema e interno
// do st. Se falhar igual (so 1 tecla), e entrega do servidor X.
//
// Uso: xkeypty [segundos]  (padrao 30). Base 0x32600000.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pty.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

int main(int argc, char **argv) {
    int seconds = 30;
    if (argc > 1)
        seconds = atoi(argv[1]);
    setvbuf(stdout, NULL, _IONBF, 0);
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        printf("xkeypty: sem DISPLAY\n");
        return 1;
    }
    int scr = DefaultScreen(dpy);
    Window root = RootWindow(dpy, scr);
    Window win = XCreateSimpleWindow(dpy, root, 0, 0, 500, 300, 1,
                                     BlackPixel(dpy, scr), WhitePixel(dpy, scr));
    XSelectInput(dpy, win, KeyPressMask | KeyReleaseMask | ExposureMask);
    XMapWindow(dpy, win);
    XFlush(dpy);
    printf("xkeypty: janela 0x%lx mapeada, abrindo pty\n", win);

    int master = -1, slave = -1;
    if (openpty(&master, &slave, NULL, NULL, NULL) != 0) {
        printf("xkeypty: openpty falhou\n");
        return 1;
    }
    printf("xkeypty: openpty ok master=%d slave=%d\n", master, slave);
    pid_t pid = fork();
    if (pid == 0) {
        close(master);
        setsid();
        dup2(slave, 0);
        dup2(slave, 1);
        dup2(slave, 2);
        if (slave > 2)
            close(slave);
        char *argv2[] = { "sh", NULL };
        execv("/bin/sh", argv2);
        printf("xkeypty: filho: exec sh falhou\n");
        _exit(1);
    }
    close(slave);
    int xfd = ConnectionNumber(dpy);
    printf("xkeypty: filho sh pid=%d, xfd=%d, ouvindo %d s — digite algo\n",
           (int)pid, xfd, seconds);
    fflush(stdout);
    long deadline = seconds * 10; // decimos
    int nkeys = 0;
    for (long i = 0; i < deadline; i++) {
        // TEMP-DBG: mostra o foco real do X 1x por segundo.
        if ((i % 10) == 0) {
            Window f = 0;
            int rev = 0;
            XGetInputFocus(dpy, &f, &rev);
            printf("xkeypty: foco real=0x%lx (minha janela=0x%lx)\n", f, win);
            fflush(stdout);
        }
        // Lado X: drena com XPending (como o xevtest, que funciona) —
        // o select() no fd do X nao acordava (em investigacao).
        while (XPending(dpy)) {
            XEvent ev;
            XNextEvent(dpy, &ev);
            if (ev.type == KeyPress) {
                char buf[64];
                int len = XLookupString(&ev.xkey, buf, sizeof(buf), NULL, NULL);
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                printf("xkeypty: KeyPress keycode=%d keysym=0x%lx len=%d win=0x%lx\n",
                       ev.xkey.keycode, (unsigned long)ks, len, ev.xkey.window);
                if (len > 0) {
                    ssize_t w = write(master, buf, len);
                    printf("xkeypty: escreveu %d bytes no master\n", (int)w);
                    nkeys++;
                }
                fflush(stdout);
            }
        }
        // Lado pty: select() so no master (funciona, provado no ptyio).
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(master, &rfds);
        struct timeval tv = { 0, 100000 }; // 100 ms
        int r = select(master + 1, &rfds, NULL, NULL, &tv);
        if (r > 0 && FD_ISSET(master, &rfds)) {
            char buf[256];
            ssize_t n = read(master, buf, sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = 0;
                printf("xkeypty: do master (%d bytes): [%s]\n", (int)n, buf);
                fflush(stdout);
            }
        }
    }
    printf("xkeypty: fim (teclas escritas no master: %d)\n", nkeys);
    kill(pid, 9);
    waitpid(pid, NULL, 0);
    XCloseDisplay(dpy);
    return 0;
}
