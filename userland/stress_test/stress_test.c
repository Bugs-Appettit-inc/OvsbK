// OvsbOS Stress Test - Quadrado movendo-se (Fase 5/6).
// Mede FPS / tempo de resposta desenhando em /dev/fb0 via mmap.
// Sistema: Ring 3, syscalls via int 0x80 (kernel = motor, userland = artista).

#include <stddef.h>
#include <stdint.h>

// syscall numbers nativas do kernel (int 0x80)
#define SYS_EXIT 1
#define SYS_WRITE 2
#define SYS_READ 3
#define SYS_OPEN 4
#define SYS_MMAP 5
#define SYS_CLOSE 7

#define FB_WIDTH 1280
#define FB_HEIGHT 800
#define FB_PITCH 1280
#define FB_SIZE ((uint32_t)FB_WIDTH * (uint32_t)FB_HEIGHT * 4)

static long syscall3(long n, long a, long b, long c) {
    long r;
    __asm__ volatile ("int $0x80" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return r;
}

static long syscall6(long n, long a, long b, long c, long d, long e, long f) {
    long r;
    register long r10 __asm__("r10") = d;
    register long r8  __asm__("r8")  = e;
    register long r9  __asm__("r9")  = f;
    __asm__ volatile ("int $0x80" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8), "r"(r9) : "rcx", "r11", "memory");
    return r;
}

static long sys_write(int fd, const void *buf, size_t cnt) { return syscall3(SYS_WRITE, fd, (long)buf, (long)cnt); }
static long sys_read(int fd, void *buf, size_t cnt) { return syscall3(SYS_READ, fd, (long)buf, (long)cnt); }
static long sys_open(const char *p) { return syscall3(SYS_OPEN, (long)p, 0, 0); }
static long sys_close(int fd) { return syscall3(SYS_CLOSE, fd, 0, 0); }
static long sys_mmap(void *addr, size_t len, int prot, int flags, int fd, long off) {
    return syscall6(SYS_MMAP, (long)addr, (long)len, prot, flags, fd, off);
}

static uint32_t *fb;          // framebuffer mapeado via mmap
static uint32_t fb_w=0, fb_h=0;

// rdtsc para alto desempenho
static inline uint64_t rdtsc(void) {
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

static void px(int x, int y, uint32_t c) {
    if (x < 0 || y < 0) return;
    if ((uint32_t)x >= fb_w || (uint32_t)y >= fb_h) return;
    fb[(size_t)y * (fb_w) + (size_t)x] = c;
}

static void rect(int x, int y, int w, int h, uint32_t c) {
    for (int yy = y; yy < y+h; yy++) for (int xx = x; xx < x+w; xx++) px(xx, yy, c);
}

static void clear(uint32_t c) {
    for (size_t i = 0; i < (size_t)fb_w * (size_t)fb_h; i++) fb[i] = c;
}

int main(void) {
    long fd = sys_open("/dev/fb0");
    if (fd < 0) { sys_write(1, "fb0 open fail\n", 15); return 1; }
    fb = (uint32_t *)sys_mmap(NULL, FB_SIZE, 1 /*PROT_READ|WRITE*/, 1 /*MAP_SHARED*/, (int)fd, 0);
    sys_close(fd);
    if (!fb) { sys_write(1, "mmap fail\n", 10); return 1; }

    // ler resolucao do framebuffer (via mmap: o kernel expoe o tamanho)
    fb_w = FB_WIDTH; fb_h = FB_HEIGHT;

    uint32_t color = 0xFFFFFFFF;   // branco
    int sx = 0, sy = 0, sdx = 4, sdy = 3;
    int w = 24, h = 18;

    // warmup
    for (int i = 0; i < 200; i++) {
        clear(0xFF202028);
        rect(sx, sy, w, h, color);
        sx += sdx; sy += sdy;
        if (sx <= 0 || sx + w > fb_w) sdx = -sdx;
        if (sy <= 0 || sy + h > fb_h) sdy = -sdy;
    }

    // medicao
    const int ITERS = 3000;
    uint64_t t0 = rdtsc();
    for (int i = 0; i < ITERS; i++) {
        clear(0xFF202028);
        rect(sx, sy, w, h, color);
        sx += sdx; sy += sdy;
        if (sx <= 0 || sx + w > fb_w) sdx = -sdx;
        if (sy <= 0 || sy + h > fb_h) sdy = -sdy;
    }
    uint64_t t1 = rdtsc();

    double cycles = (double)(t1 - t0);
    double fps = (double)ITERS * 1e9 / (double)(t1 - t0);

    sys_write(1, "STRESS: quadrado movendo-se 1280x800 (32bpp)\n", 47);
    sys_write(1, "iters=", 7);
    char tmp[32];
    // converte inteiro para string (pequena rotina)
    unsigned long long v = (unsigned long long)ITERS;
    int idx = 0;
    do { tmp[idx++] = (char)('0' + (v % 10)); v /= 10; } while (v);
    tmp[idx] = 0;
    // inverte
    for (int a = 0, b = idx-1; a < b; a++, b--) { char t = tmp[a]; tmp[a] = tmp[b]; tmp[b] = t; }
    sys_write(1, tmp, idx);
    sys_write(1, "  fps=", 6);
    // converte fps (pelo menos 1 casa)
    double f = fps;
    int fi = (int)f;
    int fi2 = 0;
    do { tmp[fi2++] = (char)('0' + (fi % 10)); fi /= 10; } while (fi);
    tmp[fi2] = 0;
    for (int a = 0, b = fi2-1; a < b; a++, b--) { char t = tmp[a]; tmp[a] = tmp[b]; tmp[b] = t; }
    sys_write(1, tmp, fi2);
    sys_write(1, "\ncycles/frame=", 16);
    double cp = cycles / (double)ITERS;
    int ci = 0;
    do { tmp[ci++] = (char)('0' + (int)(cp % 10)); cp /= 10; } while (cp);
    tmp[ci] = 0;
    for (int a = 0, b = ci-1; a < b; a++, b--) { char t = tmp[a]; tmp[a] = tmp[b]; tmp[b] = t; }
    sys_write(1, tmp, ci);
    sys_write(1, "\n", 1);
    return 0;
}
