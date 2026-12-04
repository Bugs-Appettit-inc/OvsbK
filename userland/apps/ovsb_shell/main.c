// OvsbOS Shell - Fase 5 userland.
//
// Usa syscalls nativas via int 0x80 (kernel = motor):
//   exit=1, write=2, read=3, open=4, mmap=5, ioctl=6, close=7
// Framebuffer acesso via mmap em /dev/fb0 (kernel expoe acesso bruto).
// O kernel nao e o "painel": o userland (shell + compositor) calcula e
// desenham os pixels. Flush via ioctl(FB_FLUSH) só quando a tela mudou.

#include <stddef.h>
#include <stdint.h>

#include "../../compositor/font8x8.h"

/* --- syscall numbers nativas do kernel Redondo (int 0x80) --- */
#define SYS_EXIT 1
#define SYS_WRITE 2
#define SYS_READ 3
#define SYS_OPEN 4
#define SYS_MMAP 5
#define SYS_IOCTL 6
#define SYS_CLOSE 7
#define SYS_FCNTL 18
#define SYS_YIELD 17
#define FB_FLUSH 0x4601
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1

/* Resolucao do desktop: o kernel expoe /dev/fb0 via mmap, userland so
 * precisa saber o tamanho. (No producao, um ioctl ou proprio do kernel
 * poderia informar, mas segue o contrato de "motor verboso -> userland
 * ledger"). */
#define FB_WIDTH 1280
#define FB_HEIGHT 800
#define FB_PITCH 1280
#define FB_SIZE (uint32_t)FB_WIDTH * (uint32_t)FB_HEIGHT * 4

typedef struct {
    uint64_t addr;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t size;
    uint32_t reserved;
} fb_info_t;

static long syscall3(long number, long arg1, long arg2, long arg3) {
    long result;
    __asm__ volatile (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(arg1), "S"(arg2), "d"(arg3)
        : "rcx", "r11", "memory"
    );
    return result;
}

static long syscall6(long number, long arg1, long arg2, long arg3,
                     long arg4, long arg5, long arg6) {
    long result;
    register long r10 __asm__("r10") = arg4;
    register long r8 __asm__("r8") = arg5;
    register long r9 __asm__("r9") = arg6;
    __asm__ volatile (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(arg1), "S"(arg2), "d"(arg3),
          "r"(r10), "r"(r8), "r"(r9)
        : "rcx", "r11", "memory"
    );
    return result;
}

static long sys_write(int fd, const void *buf, size_t count) {
    return syscall3(SYS_WRITE, fd, (long)buf, (long)count);
}

static long sys_read(int fd, void *buf, size_t count) {
    return syscall3(SYS_READ, fd, (long)buf, (long)count);
}

static long sys_open(const char *path) { return syscall3(SYS_OPEN, (long)path, 0, 0); }

static long sys_close(int fd) { return syscall3(SYS_CLOSE, fd, 0, 0); }

static long sys_ioctl(int fd, long cmd, void *arg) {
    return syscall3(SYS_IOCTL, fd, cmd, (long)arg);
}

static long sys_mmap(void *addr, size_t len, int prot, int flags,
                     int fd, long off) {
    return syscall6(SYS_MMAP, (long)addr, (long)len, prot, flags, fd, off);
}

static _Noreturn void sys_exit(int code) {
    syscall3(SYS_EXIT, code, 0, 0);
    __builtin_unreachable();
}

static size_t strlen_(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

static void print(const char *s) {
    sys_write(1, s, strlen_(s));
}

static int streq(const char *a, const char *b) {
    size_t i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) return 0;
        i++;
    }
    return a[i] == b[i];
}

static void strip_newline(char *line, long n) {
    if (n <= 0) return;
    if (line[n - 1] == '\n') line[n - 1] = 0;
    if (n >= 2 && line[n - 2] == '\r') line[n - 2] = 0;
}

/* Framebuffer mapeada via mmap. O kernel (motor) fornecer acesso bruto ao
 * framebuffer /dev/fb0; o shell/ compositor desenham sobre g_pixels. */
static fb_info_t g_fb;
static int g_fb_ready;
static int g_fb_fd = -1;
static int is_dirty = 0;
static int g_cursor_x = 12;
static int g_cursor_y = 44;

static uint32_t *pixels(void) {
    return (uint32_t *)(uintptr_t)g_fb.addr;
}

static void put_pixel(int x, int y, uint32_t c) {
    if (x < 0 || y < 0) return;
    if ((uint32_t)x >= g_fb.width || (uint32_t)y >= g_fb.height) return;
    pixels()[(size_t)y * (g_fb.pitch / 4) + (size_t)x] = c;
    is_dirty = 1;
}

// Publica no host só se a tela mudou (mesmo dirty-flag do compositor).
static void fb_flush_if_dirty(void) {
    if (!is_dirty || g_fb_fd < 0) return;
    sys_ioctl(g_fb_fd, FB_FLUSH, NULL);
    is_dirty = 0;
}

static void draw_char(int x, int y, char ch, uint32_t fg, uint32_t bg) {
    unsigned char u = (unsigned char)ch;
    if (u < 32 || u > 126) u = '?';
    const unsigned char *g = app_font8x8[u - 32];
    for (int r = 0; r < 8; r++) {
        for (int bit = 0; bit < 8; bit++) {
            // Fonte LSB-first: bit 0 = coluna da esquerda (0x80>>bit espelhava).
            put_pixel(x + bit, y + r, (g[r] & (1u << bit)) ? fg : bg);
        }
    }
}

static void fb_print(const char *s) {
    if (!g_fb_ready) return;
    while (*s) {
        if (*s == '\n') {
            g_cursor_x = 12;
            g_cursor_y += 12;
            s++;
            continue;
        }
        if (*s == '\r') {
            s++;
            continue;
        }
        if (g_cursor_y < (int)g_fb.height - 12) {
            draw_char(g_cursor_x, g_cursor_y, *s, 0xFFFFFFFF, 0xFF202028);
            g_cursor_x += 8;
        }
        s++;
    }
}

static void fb_prompt(void) {
    fb_print("ovsb# ");
}

static void run_command(char *line) {
    if (streq(line, "help")) {
        print("commands: help, version, exit\n");
        fb_print("commands: help, version, exit\n");
    } else if (streq(line, "version")) {
        print("ovsb-shell 0.1.0-fase5\n");
        fb_print("ovsb-shell 0.1.0-fase5\n");
    } else if (streq(line, "exit")) {
        print("bye\n");
        fb_print("bye\n");
        sys_exit(0);
    } else if (line[0] == 0) {
    } else {
        print("unknown command (try help)\n");
        fb_print("unknown command (try help)\n");
    }
}

__attribute__((used)) void ovsb_shell_entry(void) {
    char line[128];
    long fb_fd = sys_open("/dev/fb0");
    if (fb_fd < 0) {
        print("framebuffer unavailable\n");
        while (1) { }
    }
    g_fb.addr = sys_mmap(NULL, FB_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED,
                         (int)fb_fd, 0);
    if (g_fb.addr == 0) {
        print("mmap fb failed\n");
        while (1) { }
    }
    g_fb_fd = (int)fb_fd; // mantém aberto para ioctl(FB_FLUSH)
    g_fb.width = FB_WIDTH;
    g_fb.height = FB_HEIGHT;
    g_fb.pitch = FB_PITCH;
    g_fb.size = FB_SIZE;
    g_fb_ready = 1;

    print("Ovsb Shell - Redondo\n");
    fb_print("Ovsb Shell - Redondo\n");
    fb_flush_if_dirty();
    while (1) {
        print("ovsb# ");
        fb_prompt();
        fb_flush_if_dirty();
        long n = sys_read(0, line, sizeof(line));
        if (n < 0) {
            print("read error\n");
            fb_print("read error\n");
            fb_flush_if_dirty();
            sys_exit(1);
        }
        strip_newline(line, n);
        if (line[0] != 0) {
            print(line);
            print("\n");
            fb_print(line);
            fb_print("\n");
        }
        run_command(line);
        fb_flush_if_dirty();
    }
}

#ifdef OVS_BARE_SHELL_STANDALONE
__attribute__((used)) void _start(void) {
    ovsb_shell_entry();
}
#endif
