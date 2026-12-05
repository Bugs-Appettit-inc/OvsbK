// OvsbOS ORRA - Foco inicial do desktop (xfocus).
//
// O fvwm (SloppyFocus) poe o foco na janela sob o ponteiro. Quando o
// desktop nasce, o ponteiro esta no centro da tela (640,400), fora da
// janela do st — o teclado vai p/ a raiz e o terminal nao e digitavel.
// Este cliente:
//   1. Le _NET_ACTIVE_WINDOW da raiz (o fvwm poe ali a janela CLIENTE
//      ativa — 0xa00002, o st — e NAO o frame decorado 0x200046).
//   2. Move o ponteiro (XWarpPointer) p/ o centro dessa janela.
//   3. Da o foco de teclado a ela (XSetInputFocus).
// Sem isso o st nasce sem foco; com o foco no FRAME (o erro da 1a
// versao, que pegava a maior janela top-level = o frame), as teclas
// vao p/ o frame e nunca chegam ao st.
//
// Fallback (sem _NET_ACTIVE_WINDOW): a maior janela top-level e, dentro
// dela, desce p/ o maior descendente com >= 90% da area do pai (o
// cliente dentro do frame). Uso: xfocus [x y] (warp manual).
// Base 0x31400000 (livre: xwallpaper 0x31300000, xevtest 0x31500000).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>

// Desce do frame ate o cliente: o filho com area >= 90% da do pai
// e um conteiner (o frame interno); o cliente e a folha.
static Window descend_to_client(Display *dpy, Window w) {
    Window root, parent, *children = NULL;
    unsigned int n = 0;
    XWindowAttributes a, ca;
    if (!XQueryTree(dpy, w, &root, &parent, &children, &n))
        return w;
    if (!XGetWindowAttributes(dpy, w, &a)) {
        if (children) XFree(children);
        return w;
    }
    Window best = 0;
    unsigned long best_area = 0;
    for (unsigned int i = 0; i < n; i++) {
        if (!XGetWindowAttributes(dpy, children[i], &ca))
            continue;
        unsigned long area = (unsigned long)ca.width * ca.height;
        if (area > best_area) {
            best_area = area;
            best = children[i];
        }
    }
    if (children) XFree(children);
    unsigned long area = (unsigned long)a.width * a.height;
    // O frame interno tem 89% da area do frame (bordas + barra de
    // titulo); o limiar e 70% p/ descer ate o cliente.
    if (best && best_area * 10 >= area * 7)
        return descend_to_client(dpy, best);
    return w;
}

int main(int argc, char **argv) {
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        printf("xfocus: sem DISPLAY\n");
        return 1;
    }
    Window root = DefaultRootWindow(dpy);
    Window target = 0;

    // 1) _NET_ACTIVE_WINDOW (o cliente ativo, segundo o fvwm).
    // O fvwm so poe a propriedade quando gerencia a janela; o st pode
    // ainda nao estar mapeado quando o xfocus roda — tenta ate 3 s.
    Atom net_active = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
    for (int tries = 0; tries < 15 && !target; tries++) {
        Atom actual = None;
        int fmt = 0;
        unsigned long nitems = 0, after = 0;
        unsigned char *prop = NULL;
        if (XGetWindowProperty(dpy, root, net_active, 0, 1, False, XA_WINDOW,
                               &actual, &fmt, &nitems, &after, &prop)
                == Success && prop && nitems == 1) {
            target = *(Window *)prop;
        }
        // Liberar UMA vez (o XFree do ramo acima ja bastava; liberar
        // de novo aqui corrompia o heap e dava EXC no xfocus).
        if (prop) {
            XFree(prop);
            prop = NULL;
        }
        if (!target)
            usleep(200000);
    }
    // 2) Fallback: maior janela top-level, descendo ate o cliente.
    if (!target) {
        Window r2, parent, *children = NULL;
        unsigned int n = 0;
        if (XQueryTree(dpy, root, &r2, &parent, &children, &n)) {
            unsigned long best_area = 0;
            for (unsigned int i = 0; i < n; i++) {
                XWindowAttributes ca;
                if (!XGetWindowAttributes(dpy, children[i], &ca))
                    continue;
                unsigned long area = (unsigned long)ca.width * ca.height;
                if (area > best_area) {
                    best_area = area;
                    target = children[i];
                }
            }
            if (children) XFree(children);
        }
        if (target)
            target = descend_to_client(dpy, target);
    }
    if (!target) {
        printf("xfocus: nenhuma janela\n");
        return 1;
    }
    XWindowAttributes a;
    if (!XGetWindowAttributes(dpy, target, &a)) {
        printf("xfocus: sem attrs p/ 0x%lx\n", target);
        return 1;
    }
    // a.x/a.y sao relativos ao PAI (o cliente 0xa00002 tem x=0,y=0
    // dentro do frame interno); traduz p/ coordenadas da raiz.
    int ax = 0, ay = 0;
    Window child = 0;
    if (!XTranslateCoordinates(dpy, target, root, 0, 0, &ax, &ay, &child)) {
        ax = a.x;
        ay = a.y;
    }
    int cx = ax + a.width / 2, cy = ay + a.height / 2;
    if (argc >= 3) {
        cx = atoi(argv[1]);
        cy = atoi(argv[2]);
    }
    // O centro e relativo a raiz: a.x/a.y ja sao absolutos.
    XWarpPointer(dpy, None, root, 0, 0, 0, 0, cx, cy);
    XSetInputFocus(dpy, target, RevertToParent, CurrentTime);
    XFlush(dpy);
    printf("xfocus: ponteiro em (%d,%d), foco na janela 0x%lx (%dx%d)\n",
           cx, cy, target, a.width, a.height);
    XCloseDisplay(dpy);
    return 0;
}
