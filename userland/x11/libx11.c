// libx11.c — Cliente X11 mínimo (Fase 6).
// Fala o protocolo X11 (little-endian) com o servidor nativo via
// socket Unix. Syscalls NATIVAS (int 0x80), como o shell.
#include "libx11.h"

// --- syscalls nativas (int 0x80) ---
#define SYS_EXIT 1
#define SYS_WRITE 2
#define SYS_READ 3
#define SYS_OPEN 4
#define SYS_MMAP 5
#define SYS_IOCTL 6
#define SYS_CLOSE 7
#define SYS_SOCKET 8
#define SYS_BIND 9
#define SYS_LISTEN 10
#define SYS_ACCEPT 11
#define SYS_CONNECT 12
#define SYS_POLL 13
#define SYS_MEMFD_CREATE 14
#define SYS_MUNMAP 16
#define SYS_YIELD 17
#define SYS_BRK 19
#define SYS_WAITPID 20
#define SYS_FORK 21
#define SYS_EXECVE 22
#define SYS_GETPID 23
#define SYS_SOCKETPAIR 25
#define SYS_DUP2 28

typedef unsigned long size_t;

static long syscall3(long number, long a1, long a2, long a3) {
    long r;
    __asm__ volatile("int $0x80"
                     : "=a"(r)
                     : "a"(number), "D"(a1), "S"(a2), "d"(a3)
                     : "rcx", "r11", "memory");
    return r;
}
static long syscall6(long n, long a1, long a2, long a3, long a4, long a5,
                     long a6) {
    long r;
    register long r10 __asm__("r10") = a4;
    register long r8 __asm__("r8") = a5;
    register long r9 __asm__("r9") = a6;
    __asm__ volatile("int $0x80"
                     : "=a"(r)
                     : "a"(n), "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8),
                       "r"(r9)
                     : "rcx", "r11", "memory");
    return r;
}
static long sys_write(int fd, const void *b, size_t n) {
    return syscall3(SYS_WRITE, fd, (long)b, (long)n);
}
static long sys_read(int fd, void *b, size_t n) {
    return syscall3(SYS_READ, fd, (long)b, (long)n);
}
static long sys_close(int fd) { return syscall3(SYS_CLOSE, fd, 0, 0); }
static long sys_socket(void) { return syscall3(SYS_SOCKET, 0, 0, 0); }
static long sys_connect(int fd, const void *path, size_t len) {
    return syscall3(SYS_CONNECT, fd, (long)path, (long)len);
}
static long sys_poll(void *fds, unsigned long nfds, long timeout) {
    return syscall3(SYS_POLL, (long)fds, (long)nfds, timeout);
}
static void sys_exit(int c) {
    syscall3(SYS_EXIT, c, 0, 0);
    __builtin_unreachable();
}
static long sys_fork(void) { return syscall3(SYS_FORK, 0, 0, 0); }
static long sys_waitpid(long pid, int *st) {
    return syscall3(SYS_WAITPID, pid, (long)st, 0);
}
static long sys_execve(const char *p, char *const *argv) {
    return syscall3(SYS_EXECVE, (long)p, (long)argv, 0);
}
static long sys_brk(void *addr) { return syscall3(SYS_BRK, (long)addr, 0, 0); }
static long sys_mmap(void *a, size_t n, int pr, int fl, int fd, long off) {
    return syscall6(SYS_MMAP, (long)a, (long)n, pr, fl, fd, off);
}

// --- utilidades ---
static size_t strlen_(const char *s) {
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}
static void memcpy_(void *d, const void *s, size_t n) {
    unsigned char *dd = d;
    const unsigned char *ss = s;
    for (size_t i = 0; i < n; i++)
        dd[i] = ss[i];
}
static void memset_(void *d, int v, size_t n) {
    unsigned char *dd = d;
    for (size_t i = 0; i < n; i++)
        dd[i] = (unsigned char)v;
}

// Leitura/escrita exata no socket (lida com leituras parciais).
// Lê exatamente n bytes do Display, drenando primeiro o buffer interno
// (d->buf, alimentado por read_event_raw) e só depois o socket. Sem isso,
// o XGetWMName travava: o read_event_raw já tinha lido o reply + valor
// p/ o buffer, e o read_exact (que lia direto do fd) ficava esperando
// um dado que já tinha chegado. Bug real, encontrado 2026-12-04 00:12
// ao depurar o botão da taskbar.
static int read_exact(Display *d, void *buf, size_t n) {
    unsigned char *p = buf;
    size_t got = 0;
    while (got < n) {
        // Primeiro o buffer interno.
        if (d->buf_len - d->buf_pos > 0) {
            size_t take = (size_t)(d->buf_len - d->buf_pos);
            if (take > n - got)
                take = n - got;
            memcpy_(p + got, d->buf + d->buf_pos, take);
            d->buf_pos += (int)take;
            got += take;
            continue;
        }
        long r = sys_read(d->fd, p + got, n - got);
        if (r <= 0)
            return -1;
        got += (size_t)r;
    }
    return 0;
}
static int write_all(int fd, const void *buf, size_t n) {
    const unsigned char *p = buf;
    size_t sent = 0;
    while (sent < n) {
        long r = sys_write(fd, p + sent, n - sent);
        if (r <= 0)
            return -1;
        sent += (size_t)r;
    }
    return 0;
}

// Escrita LE.
static void put16(unsigned char *p, unsigned short v) {
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
}
static void put32(unsigned char *p, unsigned int v) {
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
    p[2] = (unsigned char)((v >> 16) & 0xFF);
    p[3] = (unsigned char)((v >> 24) & 0xFF);
}
static unsigned short get16(const unsigned char *p) {
    return (unsigned short)(p[0] | (p[1] << 8));
}
static unsigned int get32(const unsigned char *p) {
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

#define X11_PATH "/tmp/.X11-unix/X0"
#define X11_PATH_LEN 16

static Display g_display;
static int g_have_display = 0;

Display *XOpenDisplay(const char *name) {
    (void)name;
    if (g_have_display)
        return &g_display;
    memset_(&g_display, 0, sizeof(g_display));
    int fd = (int)sys_socket();
    if (fd < 0)
        return 0;
    if (sys_connect(fd, X11_PATH, X11_PATH_LEN) < 0) {
        sys_close(fd);
        return 0;
    }
    g_display.fd = fd;
    // Setup request: 'l', pad, major=11, minor=0, auth len 0,0, pad.
    unsigned char req[12];
    memset_(req, 0, sizeof(req));
    req[0] = 'l';
    put16(req + 2, 11);
    put16(req + 4, 0);
    if (write_all(fd, req, 12) < 0) {
        sys_close(fd);
        return 0;
    }
    // Setup reply: 8 bytes de cabeçalho.
    unsigned char hdr[8];
    if (read_exact(&g_display, hdr, 8) < 0) {
        sys_close(fd);
        return 0;
    }
    if (hdr[0] != 1) { // não é sucesso
        sys_close(fd);
        return 0;
    }
    unsigned int rest_len = get16(hdr + 6) * 4;
    if (rest_len > 4096) {
        sys_close(fd);
        return 0;
    }
    unsigned char rest[4096];
    if (read_exact(&g_display, rest, rest_len) < 0) {
        sys_close(fd);
        return 0;
    }
    // rest[0..4] = release, [4..8] = rid_base, [8..12] = rid_mask,
    // [12..16] = motion-buffer, [16..18] = vendor len, [18..20] = max req,
    // [20] = num screens, [21] = num formats, [22..] = ...
    unsigned int rid_base = get32(rest + 4);
    unsigned int vendor_len = get16(rest + 16);
    unsigned int nformats = rest[21];
    unsigned int off = 32; // fim do fixo (8 hdr + 24 = 32 no total)
    off += (vendor_len + 3) & ~3u; // vendor (padded)
    off += nformats * 8; // pixmap formats
    if (off + 40 > rest_len) {
        sys_close(fd);
        return 0;
    }
    // Screen (40 bytes fixos):
    // root@0, colormap@4, white@8, black@12, input-masks@16,
    // width@20(u16), height@22(u16), width-mm@24, height-mm@26,
    // min-maps@28, max-maps@30, root-visual@32, backing@36,
    // save-unders@37, root-depth@38, num-depths@39.
    const unsigned char *sc = rest + off;
    g_display.root = get32(sc + 0);
    g_display.white_pixel = get32(sc + 8);
    g_display.black_pixel = get32(sc + 12);
    g_display.width = get16(sc + 20);
    g_display.height = get16(sc + 22);
    g_display.rid_base = rid_base;
    g_display.rid_next = rid_base + 1;
    g_display.buf_len = 0;
    g_display.buf_pos = 0;
    g_have_display = 1;
    return &g_display;
}

void XCloseDisplay(Display *d) {
    if (!d)
        return;
    sys_close(d->fd);
    g_have_display = 0;
}

unsigned int XAllocID(Display *d) {
    unsigned int id = d->rid_next;
    d->rid_next += 1;
    return id;
}

unsigned long XRGB(unsigned char r, unsigned char g, unsigned char b) {
    return ((unsigned long)r << 16) | ((unsigned long)g << 8) | b;
}

// --- envio de requests ---
// Envia um request já montado (len em bytes, múltiplo de 4).
static void send_req(Display *d, const unsigned char *buf, size_t len) {
    write_all(d->fd, buf, len);
}

Window XCreateWindow(Display *d, Window parent, int x, int y,
                     unsigned int w, unsigned int h, unsigned int border,
                     unsigned int klass, unsigned long event_mask,
                     unsigned long background_pixel, int override_redirect) {
    unsigned int wid = XAllocID(d);
    // value-mask: BackPixel | EventMask | OverrideRedirect (SEMPRE —
    // o cliente sempre envia os 3 valores; se o override não estivesse
    // na máscara, o servidor leria o valor do override como se fosse
    // o event-mask e a janela ficava com event_mask=0. Bug real,
    // encontrado 2026-12-04 00:05 ao depurar o teclado do X11).
    unsigned int mask = CWBackPixel | CWEventMask | CWOverrideRedirect;
    // request: 32 bytes (8 fixos + 24) + values (3x4=12) = 44? Não:
    // CreateWindow: opcode, depth, length, wid, parent, x, y, width,
    // height, border-width, class, visual, value-mask, value-list.
    // Tamanho fixo = 32 bytes; value-list = 3 valores (bg, event-mask,
    // override) = 12 bytes. Total 44 bytes -> length = 11 (44/4).
    unsigned char req[44];
    memset_(req, 0, sizeof(req));
    req[0] = X_CreateWindow;
    req[1] = 24; // depth 24
    put16(req + 2, 11); // length em unidades de 4 bytes
    put32(req + 4, wid);
    put32(req + 8, parent);
    put16(req + 12, (unsigned short)x);
    put16(req + 14, (unsigned short)y);
    put16(req + 16, (unsigned short)w);
    put16(req + 18, (unsigned short)h);
    put16(req + 20, (unsigned short)border);
    put16(req + 22, (unsigned short)klass); // 1=InputOutput
    put32(req + 24, 0); // visual = CopyFromParent
    put32(req + 28, mask);
    put32(req + 32, (unsigned int)background_pixel);
    // Ordem crescente dos bits da máscara: bg (bit 1), override (bit 9),
    // event-mask (bit 11). Antes estava event-mask em +36 e override
    // em +40 (trocados) — o servidor lia event-mask como override e
    // vice-versa (bug da Fase 6, 2026-12-03 23:55).
    put32(req + 36, override_redirect ? 1u : 0u);
    put32(req + 40, (unsigned int)event_mask);
    send_req(d, req, sizeof(req));
    return wid;
}

Window XCreateSimpleWindow(Display *d, Window parent, int x, int y,
                           unsigned int w, unsigned int h,
                           unsigned int border, unsigned long border_pixel,
                           unsigned long background_pixel) {
    (void)border_pixel;
    return XCreateWindow(d, parent, x, y, w, h, border, 1,
                         ExposureMask | KeyPressMask | KeyReleaseMask |
                             ButtonPressMask | ButtonReleaseMask |
                             PointerMotionMask | StructureNotifyMask |
                             FocusChangeMask,
                         background_pixel, 0);
}

static void simple_req(Display *d, unsigned char op, unsigned int a) {
    unsigned char req[8];
    memset_(req, 0, sizeof(req));
    req[0] = op;
    put16(req + 2, 2); // length = 2 (8 bytes)
    put32(req + 4, a);
    send_req(d, req, sizeof(req));
}

void XMapWindow(Display *d, Window w) { simple_req(d, X_MapWindow, w); }
void XUnmapWindow(Display *d, Window w) { simple_req(d, X_UnmapWindow, w); }
void XDestroyWindow(Display *d, Window w) {
    simple_req(d, X_DestroyWindow, w);
}
void XRaiseWindow(Display *d, Window w) {
    // ConfigureWindow com stack-mode=Above (0).
    // Formato: opcode, pad, len, window, value-mask(u16), pad(u16),
    // value-list (a partir de 12). Total 16 bytes (len=4).
    unsigned char req[16];
    memset_(req, 0, sizeof(req));
    req[0] = X_ConfigureWindow;
    put16(req + 2, 4);
    put32(req + 4, w);
    put16(req + 8, CWStackMode);
    put32(req + 12, 0); // Above
    send_req(d, req, sizeof(req));
}
void XMoveWindow(Display *d, Window w, int x, int y) {
    unsigned char req[16];
    memset_(req, 0, sizeof(req));
    req[0] = X_ConfigureWindow;
    put16(req + 2, 4);
    put32(req + 4, w);
    put16(req + 8, CWX | CWY);
    put16(req + 12, (unsigned short)x);
    put16(req + 14, (unsigned short)y);
    send_req(d, req, sizeof(req));
}
void XResizeWindow(Display *d, Window w, unsigned int width,
                   unsigned int height) {
    unsigned char req[16];
    memset_(req, 0, sizeof(req));
    req[0] = X_ConfigureWindow;
    put16(req + 2, 4);
    put32(req + 4, w);
    put16(req + 8, CWWidth | CWHeight);
    put16(req + 12, (unsigned short)width);
    put16(req + 14, (unsigned short)height);
    send_req(d, req, sizeof(req));
}
void XMoveResizeWindow(Display *d, Window w, int x, int y,
                       unsigned int width, unsigned int height) {
    unsigned char req[20];
    memset_(req, 0, sizeof(req));
    req[0] = X_ConfigureWindow;
    put16(req + 2, 5);
    put32(req + 4, w);
    put16(req + 8, CWX | CWY | CWWidth | CWHeight);
    put16(req + 12, (unsigned short)x);
    put16(req + 14, (unsigned short)y);
    put16(req + 16, (unsigned short)width);
    put16(req + 18, (unsigned short)height);
    send_req(d, req, sizeof(req));
}
void XSetWindowBackground(Display *d, Window w, unsigned long pixel) {
    // ChangeWindowAttributes: mask=BackPixel, value=pixel.
    unsigned char req[16];
    memset_(req, 0, sizeof(req));
    req[0] = X_ChangeWindowAttributes;
    put16(req + 2, 4);
    put32(req + 4, w);
    put32(req + 8, CWBackPixel);
    put32(req + 12, (unsigned int)pixel);
    send_req(d, req, sizeof(req));
}
void XSelectInput(Display *d, Window w, long event_mask) {
    unsigned char req[16];
    memset_(req, 0, sizeof(req));
    req[0] = X_ChangeWindowAttributes;
    put16(req + 2, 4);
    put32(req + 4, w);
    put32(req + 8, CWEventMask);
    put32(req + 12, (unsigned int)event_mask);
    send_req(d, req, sizeof(req));
}
void XSetInputFocus(Display *d, Window focus) {
    unsigned char req[12];
    memset_(req, 0, sizeof(req));
    req[0] = X_SetInputFocus;
    put16(req + 2, 3);
    put32(req + 4, focus);
    put16(req + 8, XRevertToParent);
    send_req(d, req, sizeof(req));
}
void XSetWMName(Display *d, Window w, const char *name) {
    XStoreName(d, w, name);
}
void XStoreName(Display *d, Window w, const char *name) {
    // ChangeProperty: mode=Replace(0), type=STRING(31), format=8.
    size_t n = strlen_(name);
    size_t total = 24 + ((n + 3) & ~3u);
    unsigned char req[24 + 256];
    if (total > sizeof(req))
        return;
    memset_(req, 0, total);
    req[0] = X_ChangeProperty;
    put16(req + 2, (unsigned short)(total / 4));
    put32(req + 4, w);
    put32(req + 8, XA_WM_NAME);
    put32(req + 12, 31); // STRING
    req[16] = 8; // format
    put32(req + 20, (unsigned int)n);
    memcpy_(req + 24, name, n);
    send_req(d, req, total);
}

// --- GC ---
GContext XCreateGC(Display *d, unsigned long fg, unsigned long bg) {
    unsigned int gc = XAllocID(d);
    // CreateGC: opcode, pad, len, cid, drawable, value-mask,
    // value-list (fg, bg). Total 24 bytes (len=6).
    unsigned char req[24];
    memset_(req, 0, sizeof(req));
    req[0] = X_CreateGC;
    put16(req + 2, 6);
    put32(req + 4, gc);
    put32(req + 8, d->root); // drawable (qualquer um serve p/ criar)
    put32(req + 12, GCForeground | GCBackground);
    put32(req + 16, (unsigned int)fg);
    put32(req + 20, (unsigned int)bg);
    send_req(d, req, sizeof(req));
    return gc;
}
void XSetForeground(Display *d, GContext gc, unsigned long fg) {
    unsigned char req[16];
    memset_(req, 0, sizeof(req));
    req[0] = X_ChangeGC;
    put16(req + 2, 4);
    put32(req + 4, gc);
    put32(req + 8, GCForeground);
    put32(req + 12, (unsigned int)fg);
    send_req(d, req, sizeof(req));
}
void XSetBackground(Display *d, GContext gc, unsigned long bg) {
    unsigned char req[16];
    memset_(req, 0, sizeof(req));
    req[0] = X_ChangeGC;
    put16(req + 2, 4);
    put32(req + 4, gc);
    put32(req + 8, GCBackground);
    put32(req + 12, (unsigned int)bg);
    send_req(d, req, sizeof(req));
}
void XFreeGC(Display *d, GContext gc) { simple_req(d, X_FreeGC, gc); }

void XFillRectangle(Display *d, Window w, GContext gc, int x, int y,
                    unsigned int width, unsigned int height) {
    unsigned char req[24];
    memset_(req, 0, sizeof(req));
    req[0] = X_PolyFillRectangle;
    put16(req + 2, 6);
    put32(req + 4, w);
    put32(req + 8, gc);
    put16(req + 12, (unsigned short)x);
    put16(req + 14, (unsigned short)y);
    put16(req + 16, (unsigned short)width);
    put16(req + 18, (unsigned short)height);
    send_req(d, req, sizeof(req));
}
void XDrawLine(Display *d, Window w, GContext gc, int x1, int y1, int x2,
               int y2) {
    unsigned char req[20];
    memset_(req, 0, sizeof(req));
    req[0] = X_PolySegment;
    put16(req + 2, 5);
    put32(req + 4, w);
    put32(req + 8, gc);
    put16(req + 12, (unsigned short)x1);
    put16(req + 14, (unsigned short)y1);
    put16(req + 16, (unsigned short)x2);
    put16(req + 18, (unsigned short)y2);
    send_req(d, req, sizeof(req));
}
void XDrawRectangle(Display *d, Window w, GContext gc, int x, int y,
                    unsigned int width, unsigned int height) {
    // 4 segmentos (PolySegment com 1 segmento por request é ineficiente;
    // usar PolyLine fechado: 5 pontos).
    unsigned char req[32];
    memset_(req, 0, sizeof(req));
    req[0] = X_PolyLine;
    req[1] = 0; // CoordModeOrigin
    put16(req + 2, 8); // 32 bytes
    put32(req + 4, w);
    put32(req + 8, gc);
    short xs[5], ys[5];
    xs[0] = (short)x;
    ys[0] = (short)y;
    xs[1] = (short)(x + (int)width);
    ys[1] = (short)y;
    xs[2] = (short)(x + (int)width);
    ys[2] = (short)(y + (int)height);
    xs[3] = (short)x;
    ys[3] = (short)(y + (int)height);
    xs[4] = (short)x;
    ys[4] = (short)y;
    for (int i = 0; i < 5; i++) {
        put16(req + 12 + i * 4, (unsigned short)xs[i]);
        put16(req + 14 + i * 4, (unsigned short)ys[i]);
    }
    send_req(d, req, sizeof(req));
}
void XDrawString(Display *d, Window w, GContext gc, int x, int y,
                 const char *str) {
    size_t n = strlen_(str);
    if (n == 0)
        return;
    if (n > 200)
        n = 200;
    size_t total = 16 + ((n + 3) & ~3u);
    unsigned char req[16 + 200];
    if (total > sizeof(req))
        return;
    memset_(req, 0, total);
    req[0] = X_ImageText8;
    put16(req + 2, (unsigned short)(total / 4));
    put32(req + 4, w);
    put32(req + 8, gc);
    put16(req + 12, (unsigned short)x);
    put16(req + 14, (unsigned short)y);
    memcpy_(req + 16, str, n);
    send_req(d, req, total);
}
void XClearWindow(Display *d, Window w) {
    XClearArea(d, w, 0, 0, 0, 0, 1);
}
void XClearArea(Display *d, Window w, int x, int y, unsigned int width,
                unsigned int height, int exposures) {
    unsigned char req[20];
    memset_(req, 0, sizeof(req));
    req[0] = X_ClearArea;
    req[1] = exposures ? 1 : 0;
    put16(req + 2, 5);
    put32(req + 4, w);
    put16(req + 8, (unsigned short)x);
    put16(req + 10, (unsigned short)y);
    put16(req + 12, (unsigned short)width);
    put16(req + 14, (unsigned short)height);
    send_req(d, req, sizeof(req));
}

void XFlush(Display *d) {
    (void)d;
    // Os writes são síncronos (write_all) — nada a descarregar.
}

// --- eventos ---
// Lê um evento/reply de 32 bytes do socket (com buffer interno).
// Retorna 1 se leu um evento (type 2..34), 0 se não há dado, -1 se erro.
static int read_event_raw(Display *d, unsigned char *out32) {
    // Primeiro o buffer interno.
    if (d->buf_len - d->buf_pos >= 32) {
        memcpy_(out32, d->buf + d->buf_pos, 32);
        d->buf_pos += 32;
        return 1;
    }
    // Compacta o resto e lê mais.
    int remain = d->buf_len - d->buf_pos;
    if (remain > 0)
        memcpy_(d->buf, d->buf + d->buf_pos, (size_t)remain);
    d->buf_len = remain;
    d->buf_pos = 0;
    long r = sys_read(d->fd, d->buf + d->buf_len,
                      sizeof(d->buf) - (size_t)d->buf_len);
    if (r <= 0)
        return (int)r; // 0 = EOF, <0 = erro
    d->buf_len += (int)r;
    if (d->buf_len - d->buf_pos >= 32) {
        memcpy_(out32, d->buf + d->buf_pos, 32);
        d->buf_pos += 32;
        return 1;
    }
    return 0;
}

static void parse_event(const unsigned char *b, XEvent *ev) {
    memset_(ev, 0, sizeof(*ev));
    ev->type = b[0];
    ev->detail = b[1];
    ev->sequence = get16(b + 2);
    // Layouts por tipo (o formato X11 varia por evento):
    // - KeyPress/KeyRelease/ButtonPress/ButtonRelease/MotionNotify/
    //   EnterNotify/LeaveNotify/FocusIn/FocusOut/Expose: time@4,
    //   root@8, event@12, child@16, root_x@20, root_y@22,
    //   event_x@24, event_y@26, state@28, same_screen@30.
    // - MapNotify/UnmapNotify/DestroyNotify/ConfigureNotify/
    //   MapRequest/ReparentNotify: event@4, window@8 (sem time/root).
    //   O parser genérico antigo lia event@12 (que no MapNotify é o
    //   byte override_redirect + pad = 1 = id do root) e o WM ignorava
    //   o MapNotify, nunca rastreando a janela. Bug real, encontrado
    //   2026-12-04 00:08 ao depurar o botão da taskbar.
    if (ev->type == MapNotify || ev->type == UnmapNotify ||
        ev->type == DestroyNotify || ev->type == ConfigureNotify) {
        ev->event = get32(b + 4);
        ev->root = get32(b + 8); // window (reaproveita o campo root)
        ev->extra[0] = get32(b + 8);
        return;
    }
    ev->time = get32(b + 4);
    ev->root = get32(b + 8);
    ev->event = get32(b + 12);
    ev->child = get32(b + 16);
    ev->root_x = (short)get16(b + 20);
    ev->root_y = (short)get16(b + 22);
    ev->event_x = (short)get16(b + 24);
    ev->event_y = (short)get16(b + 26);
    ev->state = get16(b + 28);
    ev->same_screen = b[30];
    ev->extra[0] = get32(b + 24); // p/ Expose: x,y,w,h em extra
    ev->extra[1] = get32(b + 28);
}

int XPending(Display *d) {
    if (d->buf_len - d->buf_pos >= 32)
        return 1;
    // poll com timeout 0 no socket.
    struct {
        int fd;
        short events;
        short revents;
    } pfd;
    pfd.fd = d->fd;
    pfd.events = 1; // POLLIN
    pfd.revents = 0;
    long r = sys_poll(&pfd, 1, 0);
    if (r > 0 && pfd.revents != 0)
        return 1;
    return 0;
}

void XNextEvent(Display *d, XEvent *ev) {
    // Primeiro a fila de pendentes (eventos lidos durante um reply).
    if (d->npending > 0) {
        *ev = d->pending[0];
        for (int i = 0; i + 1 < d->npending; i++)
            d->pending[i] = d->pending[i + 1];
        d->npending--;
        return;
    }
    unsigned char b[32];
    for (;;) {
        int r = read_event_raw(d, b);
        if (r == 1) {
            if (b[0] == 0) {
                continue; // erro X — ignorar
            }
            if (b[0] == 1) {
                continue; // reply — não esperado aqui
            }
            parse_event(b, ev);
            return;
        }
        if (r == 0) {
            // Sem dado: cede a CPU e tenta de novo (bloqueante).
            syscall3(SYS_YIELD, 0, 0, 0);
            continue;
        }
        // Erro/EOF: retorna um evento vazio (o cliente deve sair).
        memset_(ev, 0, sizeof(*ev));
        ev->type = 0;
        return;
    }
}

int XCheckEvent(Display *d, XEvent *ev) {
    if (d->npending > 0) {
        XNextEvent(d, ev);
        return 1;
    }
    if (!XPending(d))
        return 0;
    XNextEvent(d, ev);
    return 1;
}

// GetProperty síncrono (WM_NAME): envia o request e lê até o reply,
// enfileirando os eventos que chegarem no meio.
int XGetWMName(Display *d, Window w, char *buf, int buflen) {
    unsigned char req[24];
    memset_(req, 0, sizeof(req));
    req[0] = X_GetProperty;
    req[1] = 0; // delete=0
    put16(req + 2, 6); // 24 bytes
    put32(req + 4, w);
    put32(req + 8, XA_WM_NAME);
    put32(req + 12, 31); // type STRING
    put32(req + 16, 0); // long-offset
    put32(req + 20, 64); // long-length
    send_req(d, req, sizeof(req));
    unsigned char b[32];
    for (;;) {
        int r = read_event_raw(d, b);
        if (r != 1) {
            if (r == 0) {
                syscall3(SYS_YIELD, 0, 0, 0);
                continue;
            }
            return -1;
        }
        if (b[0] == 0)
            continue; // erro
        if (b[0] != 1) {
            // Evento no meio do reply: enfileira.
            if (d->npending < 16) {
                parse_event(b, &d->pending[d->npending]);
                d->npending++;
            }
            continue;
        }
        // Reply: format@1, type@8, bytes-after@12, value-len@16 (bytes),
        // length (palavras) @4.
        unsigned int vlen = get32(b + 16);
        unsigned int words = get16(b + 4);
        if (get32(b + 8) == 0 || vlen == 0) {
            if (buflen > 0)
                buf[0] = 0;
            return 0;
        }
        if (vlen >= (unsigned int)buflen)
            vlen = (unsigned int)buflen - 1;
        // Lê o valor (words*4 bytes).
        unsigned char vbuf[256];
        unsigned int toread = words * 4;
        if (toread > sizeof(vbuf))
            toread = sizeof(vbuf);
        if (read_exact(d, vbuf, toread) < 0)
            return -1;
        for (unsigned int i = 0; i < vlen; i++)
            buf[i] = (char)vbuf[i];
        buf[vlen] = 0;
        return (int)vlen;
    }
}

// --- teclado: scancode (PS/2) -> keysym/char ---
// O servidor envia keycode = scancode PS/2 (set 1) + 8 (convenção X11).
// Tabela mínima US (sem shift / com shift).
static const char keymap_norm[128] = {
    [0x02] = '1', [0x03] = '2', [0x04] = '3', [0x05] = '4', [0x06] = '5',
    [0x07] = '6', [0x08] = '7', [0x09] = '8', [0x0A] = '9', [0x0B] = '0',
    [0x0C] = '-', [0x0D] = '=',
    [0x10] = 'q', [0x11] = 'w', [0x12] = 'e', [0x13] = 'r', [0x14] = 't',
    [0x15] = 'y', [0x16] = 'u', [0x17] = 'i', [0x18] = 'o', [0x19] = 'p',
    [0x1A] = '[', [0x1B] = ']',
    [0x1E] = 'a', [0x1F] = 's', [0x20] = 'd', [0x21] = 'f', [0x22] = 'g',
    [0x23] = 'h', [0x24] = 'j', [0x25] = 'k', [0x26] = 'l', [0x27] = ';',
    [0x28] = '\'', [0x29] = '`',
    [0x2B] = '\\',
    [0x2C] = 'z', [0x2D] = 'x', [0x2E] = 'c', [0x2F] = 'v', [0x30] = 'b',
    [0x31] = 'n', [0x32] = 'm', [0x33] = ',', [0x34] = '.', [0x35] = '/',
    [0x37] = '*',
    [0x39] = ' ',
};
static const char keymap_shift[128] = {
    [0x02] = '!', [0x03] = '@', [0x04] = '#', [0x05] = '$', [0x06] = '%',
    [0x07] = '^', [0x08] = '&', [0x09] = '*', [0x0A] = '(', [0x0B] = ')',
    [0x0C] = '_', [0x0D] = '+',
    [0x10] = 'Q', [0x11] = 'W', [0x12] = 'E', [0x13] = 'R', [0x14] = 'T',
    [0x15] = 'Y', [0x16] = 'U', [0x17] = 'I', [0x18] = 'O', [0x19] = 'P',
    [0x1A] = '{', [0x1B] = '}',
    [0x1E] = 'A', [0x1F] = 'S', [0x20] = 'D', [0x21] = 'F', [0x22] = 'G',
    [0x23] = 'H', [0x24] = 'J', [0x25] = 'K', [0x26] = 'L', [0x27] = ':',
    [0x28] = '"', [0x29] = '~',
    [0x2B] = '|',
    [0x2C] = 'Z', [0x2D] = 'X', [0x2E] = 'C', [0x2F] = 'V', [0x30] = 'B',
    [0x31] = 'N', [0x32] = 'M', [0x33] = '<', [0x34] = '>', [0x35] = '?',
    [0x37] = '*',
    [0x39] = ' ',
};

KeySym XKeycodeToKeysym(Display *d, KeyCode kc) {
    (void)d;
    unsigned int sc = kc >= 8 ? kc - 8 : 0;
    switch (sc) {
    case 0x1C:
        return XK_Return;
    case 0x01:
        return XK_Escape;
    case 0x0E:
        return XK_BackSpace;
    case 0x0F:
        return XK_Tab;
    case 0x53:
        return XK_Delete;
    case 0x48:
        return XK_Up;
    case 0x50:
        return XK_Down;
    case 0x4B:
        return XK_Left;
    case 0x4D:
        return XK_Right;
    case 0x47:
        return XK_Home;
    case 0x4F:
        return XK_End;
    case 0x3B:
        return XK_F1;
    case 0x3E:
        return XK_F4;
    default:
        break;
    }
    if (sc < 128 && keymap_norm[sc])
        return (KeySym)(unsigned char)keymap_norm[sc];
    return 0;
}

int XKeycodeToChar(KeyCode kc, int shift, char *out) {
    unsigned int sc = kc >= 8 ? kc - 8 : 0;
    if (sc == 0x1C) {
        *out = '\n';
        return 1;
    }
    if (sc < 128) {
        char c = shift ? keymap_shift[sc] : keymap_norm[sc];
        if (c) {
            *out = c;
            return 1;
        }
    }
    return 0;
}

// Re-exportar syscalls úteis p/ wm/term (evita duplicar o asm).
long orra_fork(void) { return sys_fork(); }
long orra_waitpid(long pid, int *st) { return sys_waitpid(pid, st); }
long orra_execve(const char *p, char *const *argv) {
    return sys_execve(p, argv);
}
void orra_exit(int c) { sys_exit(c); }
long orra_brk(void *a) { return sys_brk(a); }
long orra_write(int fd, const void *buf, size_t n) {
    return sys_write(fd, buf, n);
}
long orra_mmap(void *a, size_t n, int pr, int fl, int fd, long off) {
    return sys_mmap(a, n, pr, fl, fd, off);
}
