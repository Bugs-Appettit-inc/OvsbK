// term.c — Terminal X11 (Fase 6).
//
// Cliente X11: janela de texto (fonte 8x8, 80x25) com um shell
// embutido (help, echo, clear, uname, pwd, ls, exit) e `run <applet>`
// que executa o BusyBox via fork+execve e mostra a saída (pipe).
// Syscalls NATIVAS (via libx11 + wrappers locais).
#include "libx11.h"

#define SYS_EXIT 1
#define SYS_WRITE 2
#define SYS_READ 3
#define SYS_CLOSE 7
#define SYS_POLL 13
#define SYS_WAITPID 20
#define SYS_FORK 21
#define SYS_EXECVE 22
#define SYS_DUP2 28
#define SYS_PIPE 29

typedef unsigned long size_t;
static long syscall3(long n, long a1, long a2, long a3) {
    long r;
    __asm__ volatile("int $0x80"
                     : "=a"(r)
                     : "a"(n), "D"(a1), "S"(a2), "d"(a3)
                     : "rcx", "r11", "memory");
    return r;
}
static long sys_read_(int fd, void *b, size_t n) {
    return syscall3(SYS_READ, fd, (long)b, (long)n);
}
static long sys_close_(int fd) { return syscall3(SYS_CLOSE, fd, 0, 0); }
static long sys_poll_(void *fds, unsigned long nfds, long t) {
    return syscall3(SYS_POLL, (long)fds, (long)nfds, t);
}
static long sys_fork_(void) { return syscall3(SYS_FORK, 0, 0, 0); }
static long sys_dup2_(int oldfd, int newfd) {
    return syscall3(SYS_DUP2, oldfd, newfd, 0);
}
static long sys_pipe_(int *fds) { return syscall3(SYS_PIPE, (long)fds, 0, 0); }
static long sys_execve_(const char *p, char *const *argv) {
    return syscall3(SYS_EXECVE, (long)p, (long)argv, 0);
}
static long sys_waitpid_(long pid, int *st, long opts) {
    return syscall3(SYS_WAITPID, pid, (long)st, opts);
}
static void sys_exit_(int c) {
    syscall3(SYS_EXIT, c, 0, 0);
    __builtin_unreachable();
}

static size_t strlen_(const char *s) {
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}
static __attribute__((unused)) void strcpy_(char *d, const char *s) {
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
static int starts_(const char *s, const char *pre) {
    size_t i = 0;
    while (pre[i]) {
        if (s[i] != pre[i])
            return 0;
        i++;
    }
    return 1;
}

// --- terminal ---
#define COLS 80
#define ROWS 25
#define WIN_W (COLS * 8)
#define WIN_H (ROWS * 8)

static Display *g_d;
static Window g_win;
static GContext g_gc, g_gc_inv;
static char g_lines[ROWS][COLS + 1];
static int g_cx = 0, g_cy = 0; // cursor (col, linha)
static char g_input[256];
static int g_input_len = 0;
static int g_child_pipe = -1; // fd de leitura do filho (ou -1)
static long g_child_pid = 0;
static int g_shift = 0; // shift segurado (p/ maiúsculas)

static void term_clear(void) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++)
            g_lines[r][c] = ' ';
        g_lines[r][COLS] = 0;
    }
    g_cx = 0;
    g_cy = 0;
}
static void term_scroll(void) {
    for (int r = 0; r + 1 < ROWS; r++) {
        for (int c = 0; c <= COLS; c++)
            g_lines[r][c] = g_lines[r + 1][c];
    }
    for (int c = 0; c < COLS; c++)
        g_lines[ROWS - 1][c] = ' ';
    g_lines[ROWS - 1][COLS] = 0;
    g_cy = ROWS - 1;
}
static void term_putchar(char ch) {
    if (ch == '\n') {
        g_cx = 0;
        g_cy++;
        if (g_cy >= ROWS)
            term_scroll();
        return;
    }
    if (ch == '\r') {
        g_cx = 0;
        return;
    }
    if (ch == '\b' || ch == 0x7F) {
        if (g_cx > 0)
            g_cx--;
        g_lines[g_cy][g_cx] = ' ';
        return;
    }
    if ((unsigned char)ch < 32 || (unsigned char)ch > 126)
        return;
    g_lines[g_cy][g_cx] = ch;
    g_cx++;
    if (g_cx >= COLS) {
        g_cx = 0;
        g_cy++;
        if (g_cy >= ROWS)
            term_scroll();
    }
}
static void term_puts(const char *s) {
    while (*s)
        term_putchar(*s++);
}
static void term_redraw(void) {
    // Fundo preto.
    XSetForeground(g_d, g_gc, XRGB(0x00, 0x00, 0x00));
    XFillRectangle(g_d, g_win, g_gc, 0, 0, WIN_W, WIN_H);
    // Texto.
    XSetForeground(g_d, g_gc, XRGB(0xE0, 0xE0, 0xE0));
    for (int r = 0; r < ROWS; r++) {
        // Só desenha até o último não-espaço (otimização simples).
        int last = COLS - 1;
        while (last > 0 && g_lines[r][last] == ' ')
            last--;
        if (last == 0 && g_lines[r][0] == ' ')
            continue;
        char tmp[COLS + 1];
        for (int c = 0; c <= last; c++)
            tmp[c] = g_lines[r][c];
        tmp[last + 1] = 0;
        XDrawString(g_d, g_win, g_gc, 4, r * 8 + 7, tmp);
    }
    // Cursor (bloco invertido).
    XSetForeground(g_d, g_gc_inv, XRGB(0xE0, 0xE0, 0xE0));
    XFillRectangle(g_d, g_win, g_gc_inv, 4 + g_cx * 8, g_cy * 8, 8, 8);
    XFlush(g_d);
}
static void term_prompt(void) {
    term_puts("term# ");
    term_redraw();
}

// Executa um comando do shell embutido.
static void run_busybox(const char *args); // definida abaixo
static void run_command(const char *line) {
    if (line[0] == 0) {
        term_prompt();
        return;
    }
    if (streq_(line, "help")) {
        term_puts("comandos: help, echo <txt>, clear, uname, pwd, ls, run <applet> [args], exit\n");
    } else if (starts_(line, "echo ")) {
        term_puts(line + 5);
        term_putchar('\n');
    } else if (starts_(line, "echo")) {
        term_putchar('\n');
    } else if (streq_(line, "clear")) {
        term_clear();
    } else if (streq_(line, "uname")) {
        term_puts("ORRA 0.1.0 x86_64 (X11, Fase 6)\n");
    } else if (streq_(line, "pwd")) {
        term_puts("/\n");
    } else if (streq_(line, "ls")) {
        term_puts("bin  dev  etc  hello.txt  proc\n");
    } else if (streq_(line, "exit")) {
        XDestroyWindow(g_d, g_win);
        XFlush(g_d);
        sys_exit_(0);
    } else if (starts_(line, "run ")) {
        // run <applet> [args...]: fork+execve /bin/busybox, saída via pipe.
        run_busybox(line + 4);
        return; // o prompt volta quando o filho terminar
    } else {
        term_puts("comando desconhecido (help)\n");
    }
    term_prompt();
}

// run_busybox: executa `/bin/busybox <args>` e captura a saída.
static void run_busybox(const char *args) {
    // Tokeniza por espaços (max 8 args).
    char argbuf[128];
    size_t n = strlen_(args);
    if (n >= sizeof(argbuf))
        n = sizeof(argbuf) - 1;
    for (size_t i = 0; i < n; i++)
        argbuf[i] = args[i];
    argbuf[n] = 0;
    char *argv[10];
    int argc = 0;
    argv[argc++] = "busybox";
    char *p = argbuf;
    while (*p && argc < 9) {
        while (*p == ' ')
            p++;
        if (!*p)
            break;
        argv[argc++] = p;
        while (*p && *p != ' ')
            p++;
        if (*p) {
            *p = 0;
            p++;
        }
    }
    argv[argc] = 0;
    int fds[2];
    if (sys_pipe_(fds) < 0) {
        term_puts("pipe falhou\n");
        term_prompt();
        return;
    }
    long pid = sys_fork_();
    if (pid < 0) {
        term_puts("fork falhou\n");
        sys_close_(fds[0]);
        sys_close_(fds[1]);
        term_prompt();
        return;
    }
    if (pid == 0) {
        // Filho: stdout/stderr -> pipe, execve busybox.
        sys_dup2_(fds[1], 1);
        sys_dup2_(fds[1], 2);
        sys_close_(fds[0]);
        sys_close_(fds[1]);
        sys_execve_("/bin/busybox", argv);
        sys_exit_(127);
    }
    // Pai: lê do pipe (não-bloqueante, no loop principal).
    sys_close_(fds[1]);
    g_child_pipe = fds[0];
    g_child_pid = pid;
    term_puts("[rodando...]\n");
    term_redraw();
}

// Lê o que houver no pipe do filho e mostra.
static void drain_child(void) {
    if (g_child_pipe < 0)
        return;
    struct {
        int fd;
        short events;
        short revents;
    } pfd;
    pfd.fd = g_child_pipe;
    pfd.events = 1;
    pfd.revents = 0;
    if (sys_poll_(&pfd, 1, 0) <= 0 || pfd.revents == 0)
        return;
    char buf[512];
    long r = sys_read_(g_child_pipe, buf, sizeof(buf));
    if (r > 0) {
        for (long i = 0; i < r; i++)
            term_putchar(buf[i]);
        term_redraw();
    } else {
        // EOF: filho terminou.
        sys_close_(g_child_pipe);
        g_child_pipe = -1;
        int st = 0;
        sys_waitpid_(g_child_pid, &st, 1);
        g_child_pid = 0;
        term_prompt();
    }
}

__attribute__((used)) void _start(void) {
    Display *d = XOpenDisplay(0);
    if (!d)
        sys_exit_(1);
    g_d = d;
    g_win = XCreateSimpleWindow(d, d->root, 100, 60, WIN_W, WIN_H, 1,
                                XRGB(0x00, 0x00, 0x00),
                                XRGB(0x00, 0x00, 0x00));
    XStoreName(d, g_win, "Terminal");
    g_gc = XCreateGC(d, XRGB(0xE0, 0xE0, 0xE0), XRGB(0x00, 0x00, 0x00));
    g_gc_inv = XCreateGC(d, XRGB(0xE0, 0xE0, 0xE0), XRGB(0x00, 0x00, 0x00));
    XSelectInput(d, g_win,
                 ExposureMask | KeyPressMask | KeyReleaseMask |
                     ButtonPressMask | StructureNotifyMask | FocusChangeMask);
    XMapWindow(d, g_win);
    XFlush(d);
    term_clear();
    term_puts("Terminal ORRA - X11 Fase 6\n");
    term_puts("Digite help para os comandos.\n");
    term_prompt();
    XEvent ev;
    for (;;) {
        // 1. Drena o filho (se estiver rodando).
        drain_child();
        // 2. Eventos X (não-bloqueante; se não há, cede a CPU).
        if (!XCheckEvent(d, &ev)) {
            // Sem evento: espera um pouco. O XNextEvent bloqueia;
            // usar poll no fd do display via XPending já feito.
            // Cede a CPU para não girar em busy-loop.
            __asm__ volatile("int $0x80" : : "a"((long)17), "D"(0L), "S"(0L), "d"(0L) : "rcx", "r11", "memory");
            continue;
        }
        switch (ev.type) {
        case Expose:
            term_redraw();
            break;
        case KeyPress: {
            // Shift (scancode 0x2A/0x36 -> keycode 50/62).
            if (ev.detail == 50 || ev.detail == 62) {
                g_shift = 1;
                break;
            }
            char ch = 0;
            KeySym ks = XKeycodeToKeysym(d, ev.detail);
            if (ks == XK_Return) {
                term_putchar('\n');
                g_input[g_input_len] = 0;
                term_redraw();
                run_command(g_input);
                g_input_len = 0;
            } else if (ks == XK_BackSpace) {
                if (g_input_len > 0) {
                    g_input_len--;
                    g_input[g_input_len] = 0;
                    term_putchar('\b');
                    term_redraw();
                }
            } else if (XKeycodeToChar(ev.detail, g_shift, &ch)) {
                if (g_input_len < 250) {
                    g_input[g_input_len++] = ch;
                    g_input[g_input_len] = 0;
                    term_putchar(ch);
                    term_redraw();
                }
            }
            break;
        }
        case KeyRelease: {
            if (ev.detail == 50 || ev.detail == 62)
                g_shift = 0;
            break;
        }
        case ButtonPress:
            // Clique no terminal: foca (o servidor já foca no clique).
            XSetInputFocus(d, g_win);
            XFlush(d);
            break;
        case DestroyNotify:
            sys_exit_(0);
            break;
        default:
            break;
        }
    }
}
