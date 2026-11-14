#include <stddef.h>
#include <stdint.h>

extern void serial_putchar(char c);
extern uint64_t virtio_gpu_scanout_addr(void);
extern uint32_t virtio_gpu_display_width(void);
extern uint32_t virtio_gpu_display_height(void);
extern int virtio_gpu_scanout_flush(void);

/* Driver de framebuffer do Redondo: usa o scanout do virtio-gpu
 * (g_scanout_pixels, 1280x800 em BSS). O compositor abre /dev/fb0
 * e faz mmap; o kernel dá flush quando o userland yielda. */

#define FB_WINDOW_SIZE 0x400000ULL

static uint64_t g_fb_va;
static uint32_t g_fb_width;
static uint32_t g_fb_height;
static uint32_t g_fb_pitch;
static uint32_t g_fb_size;
static int g_fb_ready;

static void vlog(const char *s) { while (*s) serial_putchar(*s++); }
static void vlog_u32(uint32_t v) {
    char out[12];
    int i = 11;
    out[i] = 0;
    if (!v) out[--i] = '0';
    while (v) { out[--i] = (char)('0' + v % 10); v /= 10; }
    while (out[i]) serial_putchar(out[i++]);
}

int vesa_init(uintptr_t mb_info) {
    (void)mb_info;
    g_fb_va = virtio_gpu_scanout_addr();
    g_fb_width = virtio_gpu_display_width();
    g_fb_height = virtio_gpu_display_height();
    if (!g_fb_va || !g_fb_width || !g_fb_height) {
        vlog("[VESA] no virtio-gpu scanout\n");
        return -1;
    }
    /* Userland assume 1280x800; o buffer do driver é 1280x800 mesmo
     * se o display real for menor (só a parte visível é scanout). */
    g_fb_pitch = 1280 * 4;
    g_fb_size = 1280 * 800 * 4;
    g_fb_ready = 1;
    vlog("[VESA] fb ");
    vlog_u32(g_fb_width);
    vlog("x");
    vlog_u32(g_fb_height);
    vlog(" buf=");
    vlog_u32((uint32_t)g_fb_size);
    vlog("\n");
    return 0;
}

uint64_t vesa_framebuffer(void) { return g_fb_va; }
uint32_t vesa_width(void) { return g_fb_width; }
uint32_t vesa_height(void) { return g_fb_height; }
uint32_t vesa_pitch(void) { return g_fb_pitch; }
uint32_t vesa_size(void) { return g_fb_size; }

int vesa_mmap(uint64_t va_hint, uint32_t size, uint32_t prot, uint32_t flags,
              int fd, uint64_t offset, uint64_t *out) {
    (void)fd;
    (void)va_hint;
    (void)prot;
    (void)flags;
    if (!g_fb_ready || !g_fb_va || size == 0 ||
        offset > FB_WINDOW_SIZE || size > FB_WINDOW_SIZE - offset)
        return -1;
    *out = g_fb_va + offset;
    return 0;
}

void vesa_flush(void) {
    if (g_fb_ready) virtio_gpu_scanout_flush();
}
