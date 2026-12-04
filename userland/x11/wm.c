// wm.c — Window Manager estilo Openbox (flutuante, Fase 6).
//
// Cliente X11 (não é o servidor): desenha o fundo do desktop (via
// cor do root), a taskbar (barra inferior com os títulos das janelas
// e um relógio) e gerencia o foco/raise via clique na taskbar.
// O servidor desenha os frames (borda + barra de título + botão
// fechar) e faz o move (arrasto) e o close; o WM faz a política
// (fundo, taskbar, foco por clique na taskbar).
// Syscalls NATIVAS (via libx11).
#include "libx11.h"

typedef unsigned long size_t;
static __attribute__((unused)) size_t strlen_(const char *s) {
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}
static void strcpy_(char *d, const char *s) {
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static int streq_(const char *a, const char *b) {
    size_t i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i])
            return 0;
        i++;
    }
    return a[i] == b[i];
}

#define MAX_TRACKED 16
static Window g_wins[MAX_TRACKED];
static char g_titles[MAX_TRACKED][48];
static int g_nwins = 0;
static Display *g_d = 0;
static Window g_taskbar = 0;
static GContext g_gc = 0, g_gc_text = 0, g_gc_task = 0;
static int g_clock = 0; // segundos (contador simples)

static void track_add(Window w) {
    for (int i = 0; i < g_nwins; i++)
        if (g_wins[i] == w)
            return;
    if (g_nwins >= MAX_TRACKED)
        return;
    g_wins[g_nwins] = w;
    char title[48];
    if (XGetWMName(g_d, w, title, sizeof(title)) > 0)
        strcpy_(g_titles[g_nwins], title);
    else
        strcpy_(g_titles[g_nwins], "janela");
    g_nwins++;
}
static void track_remove(Window w) {
    for (int i = 0; i < g_nwins; i++) {
        if (g_wins[i] == w) {
            for (int j = i; j + 1 < g_nwins; j++) {
                g_wins[j] = g_wins[j + 1];
                strcpy_(g_titles[j], g_titles[j + 1]);
            }
            g_nwins--;
            return;
        }
    }
}

static void draw_taskbar(void) {
    if (!g_taskbar)
        return;
    int W = g_d->width, H = g_d->height;
    int th = 28;
    // Fundo da taskbar.
    XSetForeground(g_d, g_gc_task, XRGB(0x22, 0x22, 0x22));
    XFillRectangle(g_d, g_taskbar, g_gc_task, 0, 0, (unsigned int)W,
                   (unsigned int)th);
    // Linha superior (destaque).
    XSetForeground(g_d, g_gc_task, XRGB(0x55, 0x55, 0x55));
    XFillRectangle(g_d, g_taskbar, g_gc_task, 0, 0, (unsigned int)W, 1);
    // Botão "ORRA" (menu, à esquerda).
    XSetForeground(g_d, g_gc_task, XRGB(0x2A, 0x5A, 0x9A));
    XFillRectangle(g_d, g_taskbar, g_gc_task, 4, 4, 64, 20);
    XSetForeground(g_d, g_gc_text, XRGB(0xFF, 0xFF, 0xFF));
    XDrawString(g_d, g_taskbar, g_gc_text, 12, 18, "ORRA");
    // Botões das janelas.
    int x = 76;
    for (int i = 0; i < g_nwins; i++) {
        int bw = 140;
        XSetForeground(g_d, g_gc_task, XRGB(0x44, 0x44, 0x44));
        XFillRectangle(g_d, g_taskbar, g_gc_task, x, 4, (unsigned int)bw,
                       20);
        XSetForeground(g_d, g_gc_task, XRGB(0x66, 0x66, 0x66));
        XDrawRectangle(g_d, g_taskbar, g_gc_task, x, 4, (unsigned int)bw,
                       20);
        XSetForeground(g_d, g_gc_text, XRGB(0xFF, 0xFF, 0xFF));
        XDrawString(g_d, g_taskbar, g_gc_text, x + 6, 18, g_titles[i]);
        x += bw + 4;
        if (x > W - 120)
            break;
    }
    // Relógio (contador, à direita).
    {
        char clock[16];
        int s = g_clock % 60, m = (g_clock / 60) % 60, h = g_clock / 3600;
        clock[0] = (char)('0' + h / 10);
        clock[1] = (char)('0' + h % 10);
        clock[2] = ':';
        clock[3] = (char)('0' + m / 10);
        clock[4] = (char)('0' + m % 10);
        clock[5] = ':';
        clock[6] = (char)('0' + s / 10);
        clock[7] = (char)('0' + s % 10);
        clock[8] = 0;
        XSetForeground(g_d, g_gc_text, XRGB(0xFF, 0xFF, 0xFF));
        XDrawString(g_d, g_taskbar, g_gc_text, W - 90, 18, clock);
    }
    (void)H;
    XFlush(g_d);
}

__attribute__((used)) void _start(void) {
    Display *d = XOpenDisplay(0);
    if (!d) {
        orra_exit(1);
    }
    g_d = d;
    // Fundo do desktop (root).
    XSetWindowBackground(d, d->root, XRGB(0x1A, 0x2A, 0x3A));
    XClearWindow(d, d->root);
    // Inscreve-se nos eventos de estrutura do root (Map/Unmap/Destroy).
    XSelectInput(d, d->root, SubstructureNotifyMask);
    // Taskbar (override-redirect: sem frame).
    int th = 28;
    g_taskbar = XCreateWindow(d, d->root, 0, d->height - th, (unsigned int)d->width,
                              (unsigned int)th, 0, 1,
                              ExposureMask | ButtonPressMask,
                              XRGB(0x22, 0x22, 0x22), 1);
    g_gc = XCreateGC(d, XRGB(0xFF, 0xFF, 0xFF), XRGB(0x00, 0x00, 0x00));
    g_gc_text = XCreateGC(d, XRGB(0xFF, 0xFF, 0xFF), XRGB(0x22, 0x22, 0x22));
    g_gc_task = XCreateGC(d, XRGB(0x22, 0x22, 0x22), XRGB(0x22, 0x22, 0x22));
    XMapWindow(d, g_taskbar);
    XFlush(d);
    draw_taskbar();
    // Loop de eventos.
    XEvent ev;
    int ticks = 0;
    for (;;) {
        // Espera um evento (bloqueante) — mas atualiza o relógio.
        // XNextEvent bloqueia; o relógio só anda quando há evento.
        // (Aceitável p/ o mínimo: o relógio anda a cada evento.)
        if (!XCheckEvent(d, &ev)) {
            // Sem evento: espera um pouco (o XNextEvent interno dá
            // yield; aqui só evitamos busy-loop).
            // Usa o poll via XPending + yield implícito do XNextEvent.
            XNextEvent(d, &ev);
        }
        ticks++;
        if (ticks % 20 == 0) {
            g_clock++;
            draw_taskbar();
        }
        switch (ev.type) {
        case Expose:
            if (ev.event == g_taskbar)
                draw_taskbar();
            break;
        case MapNotify: {
            // Nova janela top-level (event = a janela mapeada).
            Window w = ev.event;
            if (w != g_taskbar && w != d->root)
                track_add(w);
            draw_taskbar();
            break;
        }
        case UnmapNotify:
        case DestroyNotify: {
            Window w = ev.event;
            track_remove(w);
            draw_taskbar();
            break;
        }
        case ButtonPress: {
            if (ev.event == g_taskbar) {
                // Qual botão? x=76 + i*144.
                int x = ev.event_x;
                if (x >= 4 && x < 68) {
                    // Botão ORRA: nada (menu futuro).
                } else if (x >= 76) {
                    int idx = (x - 76) / 144;
                    if (idx >= 0 && idx < g_nwins) {
                        XRaiseWindow(d, g_wins[idx]);
                        XSetInputFocus(d, g_wins[idx]);
                        XFlush(d);
                    }
                }
            }
            break;
        }
        default:
            break;
        }
        (void)streq_;
    }
}
