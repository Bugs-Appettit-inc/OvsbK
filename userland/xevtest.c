// OvsbOS ORRA - Diagnostico do teclado X (xev minimo).
//
// Dois modos:
//   xevtest grab [segundos]   — agarra o teclado (XGrabKeyboard na
//     raiz) e imprime cada KeyPress/KeyRelease. Prova o caminho
//     QEMU send-key -> PS/2 -> evdev event0 -> X -> cliente.
//   xevtest listen [segundos] — SEM grab: seleciona KeyPress na
//     janela _NET_ACTIVE_WINDOW (o st) e imprime as teclas que o
//     servidor ENTREGA a essa janela. Se aparecer, o X entrega as
//     teclas ao st (o problema e o st/ash); se nao aparecer, as
//     teclas nao chegam a janela (foco/entrega).
//
// Uso: xevtest [grab|listen] [segundos]  (padrao: grab 30 s).
// Base 0x31C00000 (livre: xfocus 0x31400000).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/Xutil.h>

int main(int argc, char **argv) {
    int grab = 1;
    int seconds = 30;
    if (argc > 1 && strcmp(argv[1], "listen") == 0)
        grab = 0;
    if (argc > 2)
        seconds = atoi(argv[2]);
    else if (argc > 1 && strcmp(argv[1], "listen") != 0 && strcmp(argv[1], "grab") != 0)
        seconds = atoi(argv[1]);
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        printf("xevtest: sem DISPLAY\n");
        return 1;
    }
    Window root = DefaultRootWindow(dpy);
    Window target = root;
    if (grab) {
        // owner_events=False: TODAS as teclas vao p/ a janela do grab
        // (a raiz), nao p/ a janela focada — e o xevtest que as recebe.
        int r = XGrabKeyboard(dpy, root, False, GrabModeAsync, GrabModeAsync, CurrentTime);
        printf("xevtest: grab do teclado = %d (0=ok), ouvindo %d s — digite algo\n", r, seconds);
    } else {
        // Janela com o foco de teclado (a que recebe as teclas):
        // XGetInputFocus, nao _NET_ACTIVE_WINDOW (o fvwm so atualiza
        // essa propriedade quando ELE ativa a janela; o XSetInputFocus
        // do xfocus nao a toca — ela pode estar em 0).
        Window focus = 0;
        int revert = 0;
        XGetInputFocus(dpy, &focus, &revert);
        target = focus;
        printf("xevtest: listen na janela com foco 0x%lx por %d s — digite algo\n", target, seconds);
    }
    fflush(stdout);
    XSelectInput(dpy, target, KeyPressMask | KeyReleaseMask);
    XFlush(dpy);
    long deadline = seconds * 10; // decimos
    for (long i = 0; i < deadline; i++) {
        // TEMP-DBG: re-le o foco 1x por segundo — o xfocus e lento e
        // o foco muda p/ a janela do st DEPOIS do xevtest comecar.
        // Se mudou, passa a ouvir a janela nova. Remover depois.
        if (!grab && (i % 10) == 0) {
            Window f = 0;
            int rev = 0;
            XGetInputFocus(dpy, &f, &rev);
            if (f != 0 && f != target) {
                target = f;
                XSelectInput(dpy, target, KeyPressMask | KeyReleaseMask);
                XFlush(dpy);
                printf("xevtest: foco mudou p/ 0x%lx — ouvindo ela\n", target);
                fflush(stdout);
            }
        }
        while (XPending(dpy)) {
            XEvent ev;
            XNextEvent(dpy, &ev);
            if (ev.type == KeyPress || ev.type == KeyRelease) {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                char *name = XKeysymToString(ks);
                char lbuf[64];
                int llen = XLookupString(&ev.xkey, lbuf, sizeof(lbuf), NULL, NULL);
                lbuf[llen < 64 ? llen : 63] = 0;
                printf("xevtest: %s keycode=%d keysym=0x%lx (%s) win=0x%lx state=0x%x lookup=\"%s\" (%d)\n",
                       ev.type == KeyPress ? "press" : "release",
                       ev.xkey.keycode, (unsigned long)ks,
                       name ? name : "?", ev.xkey.window, ev.xkey.state, lbuf, llen);
                fflush(stdout);
            }
        }
        usleep(100000);
    }
    printf("xevtest: fim\n");
    if (grab)
        XUngrabKeyboard(dpy, CurrentTime);
    XCloseDisplay(dpy);
    return 0;
}
