#include <stddef.h>
#include <stdint.h>

#include "virtio_gpu.h"

extern void serial_putchar(char c);
extern uint64_t pd_table[];

#define VIRTIO_PCI_BAR0 0x10
#define VIRTIO_PCI_CAPABILITY_LIST 0x34
#define VIRTIO_PCI_CAP_VENDOR_SPECIFIC 0x09

#define STATUS_ACK 1
#define STATUS_DRIVER 2
#define STATUS_DRIVER_OK 4
#define STATUS_FEATURES_OK 8

#define COMMON_DEVICE_FEATURE_SELECT 0
#define COMMON_DEVICE_FEATURE 4
#define COMMON_DRIVER_FEATURE_SELECT 8
#define COMMON_DRIVER_FEATURE 12
#define COMMON_MSIX_CONFIG 16
#define COMMON_NUM_QUEUES 18
#define COMMON_DEVICE_STATUS 20
#define COMMON_CONFIG_GENERATION 21
#define COMMON_DEVICE_ID 22
#define COMMON_VENDOR_ID 24
#define COMMON_QUEUE_SELECT 22
#define COMMON_QUEUE_SIZE 24
#define COMMON_QUEUE_ENABLE 28
#define COMMON_QUEUE_NOTIFY_OFF 30
#define COMMON_QUEUE_DESC 32
#define COMMON_QUEUE_DRIVER 40
#define COMMON_QUEUE_DEVICE 48

#define MMIO_WINDOW_VA 0x3FC00000ULL

typedef struct __attribute__((packed)) {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} vq_desc_t;

typedef struct __attribute__((packed)) {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[VIRTIO_GPU_Q_SIZE];
} vq_avail_t;

typedef struct __attribute__((packed)) {
    uint32_t id;
    uint32_t len;
} vq_used_elem_t;

typedef struct __attribute__((packed)) {
    uint16_t flags;
    uint16_t idx;
    vq_used_elem_t ring[VIRTIO_GPU_Q_SIZE];
} vq_used_t;

typedef struct {
    vq_desc_t *desc;
    vq_avail_t *avail;
    vq_used_t *used;
    uint16_t size;
    uint16_t next_desc;
    uint16_t last_used;
    uint16_t notify_off;
    uint64_t addr;
    int free_stack[VIRTIO_GPU_Q_SIZE];
    int free_top;
} virtqueue_t;

static void log_str(const char *s) {
    while (*s) serial_putchar(*s++);
}

static void log_hex32(uint32_t v) {
    char out[11];
    int i = 10;
    out[i] = 0;
    if (v == 0) out[--i] = '0';
    while (v) {
        uint32_t n = v % 16;
        out[--i] = (char)(n < 10 ? '0' + n : 'a' + (n - 10));
        v /= 16;
    }
    while (out[i]) serial_putchar(out[i++]);
}

static void log_u32(uint32_t v) {
    char out[12];
    int i = 11;
    out[i] = 0;
    if (v == 0) out[--i] = '0';
    while (v) {
        out[--i] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (out[i]) serial_putchar(out[i++]);
}

static void log_i32(int v) {
    if (v < 0) {
        serial_putchar('-');
        if (v == -2147483647 - 1) {
            log_str("2147483648");
            return;
        }
        v = -v;
    }
    log_u32((uint32_t)v);
}

/* --- PCI configuration space ------------------------------------------------ */

static inline void cfg_outl(uint32_t value, uint16_t port) {
    __asm__ volatile("outl %0, %w1" : : "a"(value), "d"(port));
}

static inline uint32_t cfg_inl(uint16_t port) {
    uint32_t result;
    __asm__ volatile("inl %w1, %0" : "=a"(result) : "d"(port));
    return result;
}

static inline uint32_t pci_read32(uint8_t bus, uint8_t dev, uint8_t func, uint8_t reg) {
    uint32_t addr = 0x80000000U | ((uint32_t)bus << 16) | ((uint32_t)dev << 11) |
                    ((uint32_t)func << 8) | (reg & 0xFC);
    cfg_outl(addr, 0xCF8);
    return cfg_inl(0xCFC);
}

static inline uint8_t pci_read8(uint8_t bus, uint8_t dev, uint8_t func, uint8_t reg) {
    uint32_t v = pci_read32(bus, dev, func, (uint8_t)(reg & 0xFC));
    return (uint8_t)(v >> ((reg & 3) * 8));
}

static inline uint16_t pci_read16(uint8_t bus, uint8_t dev, uint8_t func, uint8_t reg) {
    uint32_t v = pci_read32(bus, dev, func, (uint8_t)(reg & 0xFC));
    return (uint16_t)(v >> ((reg & 2) * 8));
}

static inline void pci_write32(uint8_t bus, uint8_t dev, uint8_t func, uint8_t reg, uint32_t value) {
    uint32_t addr = 0x80000000U | ((uint32_t)bus << 16) | ((uint32_t)dev << 11) |
                    ((uint32_t)func << 8) | (reg & 0xFC);
    cfg_outl(addr, 0xCF8);
    cfg_outl(value, 0xCFC);
}

static int pci_find(uint16_t vendor, uint16_t device, uint8_t *bus_out,
                    uint8_t *dev_out, uint8_t *func_out) {
    for (int bus = 0; bus < 256; bus++) {
        for (int dev = 0; dev < 32; dev++) {
            for (int func = 0; func < 8; func++) {
                uint32_t id = pci_read32((uint8_t)bus, (uint8_t)dev, (uint8_t)func, 0);
                if ((id & 0xFFFF) == 0xFFFF) continue;
                if ((id & 0xFFFF) == vendor && (id >> 16) == device) {
                    *bus_out = (uint8_t)bus;
                    *dev_out = (uint8_t)dev;
                    *func_out = (uint8_t)func;
                    return 0;
                }
            }
        }
    }
    return -1;
}

static uint64_t pci_bar_address(uint8_t bus, uint8_t dev, uint8_t func, uint8_t idx) {
    uint8_t reg = (uint8_t)(VIRTIO_PCI_BAR0 + idx * 4);
    uint32_t low = pci_read32(bus, dev, func, reg);
    uint64_t bar = low & 0xFFFFFFF0ULL;
    if ((low & 4) && idx < 5) {
        uint32_t high = pci_read32(bus, dev, func, (uint8_t)(reg + 4));
        bar |= (uint64_t)high << 32;
    }
    return bar;
}

/* --- VirtIO-PCI modern transport ------------------------------------------ */

static volatile uint8_t *g_common;
static volatile uint8_t *g_notify;
static uint32_t g_notify_mult;

static inline uint8_t vc_r8(uint32_t off) { return g_common[off]; }
static inline void vc_w8(uint32_t off, uint8_t v) { g_common[off] = v; }
static inline uint16_t vc_r16(uint32_t off) {
    return *(volatile uint16_t *)(g_common + off);
}
static inline void vc_w16(uint32_t off, uint16_t v) {
    *(volatile uint16_t *)(g_common + off) = v;
}
static inline uint32_t vc_r32(uint32_t off) {
    return *(volatile uint32_t *)(g_common + off);
}
static inline void vc_w32(uint32_t off, uint32_t v) {
    *(volatile uint32_t *)(g_common + off) = v;
}
static inline void vc_w64(uint32_t off, uint64_t v) {
    *(volatile uint64_t *)(g_common + off) = v;
}

static void tlb_invalidate(uintptr_t va) {
    __asm__ volatile("invlpg (%0)" : : "r"(va) : "memory");
}

static uint64_t mmio_va_for(uint64_t phys) {
    if (phys < 0x40000000ULL) return phys;
    return MMIO_WINDOW_VA + (phys & 0x1FFFFF);
}

static int map_mmio(uint64_t phys) {
    uint64_t base;
    if (phys == 0) return -1;
    if (phys < 0x40000000ULL) return 0;

    base = phys & ~0x1FFFFFULL;
    pd_table[510] = base | 0x83ULL;
    pd_table[511] = (base + 0x200000ULL) | 0x83ULL;
    tlb_invalidate((uintptr_t)(MMIO_WINDOW_VA + (phys - base)));
    return 0;
}

static void zero_memory(void *p, size_t n) {
    uint8_t *b = (uint8_t *)p;
    for (size_t i = 0; i < n; i++) b[i] = 0;
}

/* --- Virtqueues -------------------------------------------------------------- */

/* Static BSS arenas. Freeing the display framebuffer into the kernel heap is
 * not required because the kernel image, page tables and attach-backing
 * entries all use VA == GPA (identity mapping). */
static uint8_t g_control_vq_memory[16384] __attribute__((aligned(4096)));
static uint8_t g_cursor_vq_memory[16384] __attribute__((aligned(4096)));
static uint32_t g_scanout_pixels[1280 * 800] __attribute__((aligned(4096)));
static uint32_t g_cursor_pixels[VIRTIO_GPU_CURSOR_SIZE * VIRTIO_GPU_CURSOR_SIZE]
    __attribute__((aligned(4096)));

static virtqueue_t g_ctrlq;
static virtqueue_t g_cursorq;

static int vq_init(virtqueue_t *vq, uint8_t *memory, uint32_t sel, uint16_t qsize) {
    size_t desc_size = (size_t)qsize * sizeof(vq_desc_t);
    size_t avail_size = 2 + 2 + (size_t)qsize * 2;

    zero_memory(memory, 16384);
    vq->desc = (vq_desc_t *)memory;
    vq->avail = (vq_avail_t *)(memory + desc_size);
    vq->used = (vq_used_t *)((uintptr_t)(memory + desc_size + avail_size + 3) & ~(uintptr_t)3);
    vq->size = qsize;
    vq->next_desc = 0;
    vq->last_used = 0;
    vq->free_top = 0;
    vq->addr = (uint64_t)(uintptr_t)memory;

    vc_w16(COMMON_QUEUE_SELECT, (uint16_t)sel);
    vc_w16(COMMON_QUEUE_SIZE, qsize);
    vc_w64(COMMON_QUEUE_DESC, vq->addr);
    vc_w64(COMMON_QUEUE_DRIVER, vq->addr + desc_size);
    vc_w64(COMMON_QUEUE_DEVICE, vq->addr + (uint8_t *)vq->used - memory);
    vc_w16(COMMON_QUEUE_ENABLE, 1);
    vq->notify_off = vc_r16(COMMON_QUEUE_NOTIFY_OFF);

    log_str("[VG] vq ");
    log_u32(sel);
    log_str(" sz=");
    log_u32(qsize);
    log_str(" notified_off=");
    log_u32(vq->notify_off);
    log_str("\n");
    return 0;
}

static void vq_free_desc(virtqueue_t *vq, int id) {
    if (id < 0 || id >= vq->size) return;
    if (vq->free_top >= vq->size) return;
    vq->free_stack[vq->free_top++] = id;
}

static int vq_alloc_desc(virtqueue_t *vq) {
    if (vq->free_top > 0) return vq->free_stack[--vq->free_top];
    if (vq->next_desc >= vq->size) return -1;
    return vq->next_desc++;
}

static void vq_post(virtqueue_t *vq, int head) {
    uint16_t i = (uint16_t)(vq->avail->idx % vq->size);
    vq->avail->ring[i] = (uint16_t)head;
    __asm__ volatile("" : : : "memory");
    vq->avail->idx++;
    __asm__ volatile("" : : : "memory");
    uint32_t doorbell = g_notify_mult * vq->notify_off;
    *(volatile uint16_t *)(g_notify + doorbell) = 0;
}

static int vq_wait(virtqueue_t *vq) {
    for (uint32_t i = 0; i < 50000000; i++) {
        __asm__ volatile("pause");
        if (vq->last_used != vq->used->idx) {
            uint16_t i = (uint16_t)(vq->last_used % vq->size);
            int id = (int)vq->used->ring[i].id;
            vq->last_used++;
            return id;
        }
    }
    log_str("[VG] vq_wait timeout\n");
    return -1;
}

static uint64_t g_next_fence = 1;
static uint32_t g_display_w;
static uint32_t g_display_h;
static int g_cursor_ready;
static int g_cursor_last_x = -1;
static int g_cursor_last_y = -1;

static int vg_cmd(void *cmd, uint32_t cmd_len, void *resp, uint32_t resp_len) {
    int d = vq_alloc_desc(&g_ctrlq);
    if (d < 0) return -1;
    g_ctrlq.desc[d].addr = (uint64_t)(uintptr_t)cmd;
    g_ctrlq.desc[d].len = cmd_len;
    g_ctrlq.desc[d].flags = 0;
    g_ctrlq.desc[d].next = 0;

    int rd = -1;
    if (resp) {
        rd = vq_alloc_desc(&g_ctrlq);
        if (rd < 0) return -1;
        g_ctrlq.desc[rd].addr = (uint64_t)(uintptr_t)resp;
        g_ctrlq.desc[rd].len = resp_len;
        g_ctrlq.desc[rd].flags = 2;
        g_ctrlq.desc[rd].next = 0;
        g_ctrlq.desc[d].flags = 1;
        g_ctrlq.desc[d].next = (uint16_t)rd;
    }

#ifdef VG_DEBUG
    log_str("[VG] cmd type=");
    log_hex32(((virtio_gpu_ctrl_hdr_t *)cmd)->type);
    log_str(" len=");
    log_u32(cmd_len);
    log_str("\n");
#endif
    vq_post(&g_ctrlq, d);
    int wid = vq_wait(&g_ctrlq);
    if (wid < 0) return -1;
    vq_free_desc(&g_ctrlq, d);
    if (rd >= 0) vq_free_desc(&g_ctrlq, rd);
    return 0;
}

static int vg_cmd_checked(void *cmd, uint32_t cmd_len, void *resp,
                          uint32_t resp_len, uint32_t expected) {
    virtio_gpu_ctrl_hdr_t *request = (virtio_gpu_ctrl_hdr_t *)cmd;
    virtio_gpu_ctrl_hdr_t *response = (virtio_gpu_ctrl_hdr_t *)resp;
    uint32_t got;

    if (!resp || resp_len < sizeof(virtio_gpu_ctrl_hdr_t)) return -1;
    response->type = 0xDEADBEEFU;
    if (vg_cmd(cmd, cmd_len, resp, resp_len) < 0) return -1;
    got = response->type;
    if (got != expected && got != VIRTIO_GPU_RESP_OK_NODATA) {
        log_str("[VG] response error got=0x");
        log_hex32(got);
        log_str(" expected=0x");
        log_hex32(expected);
        log_str("\n");
        return -1;
    }
    if ((request->flags & VIRTIO_GPU_FLAG_FENCE) != 0) {
        if ((response->flags & VIRTIO_GPU_FLAG_FENCE) == 0 ||
            response->fence_id != request->fence_id) {
            log_str("[VG] fence response mismatch\n");
            return -1;
        }
    }
    return 0;
}

static int vq_fire(virtqueue_t *vq, void *cmd, uint32_t cmd_len) {
    while (vq->last_used != vq->used->idx) {
        uint16_t i = (uint16_t)(vq->last_used % vq->size);
        int id = (int)vq->used->ring[i].id;
        vq->last_used++;
        vq_free_desc(vq, id);
    }
    int d = vq_alloc_desc(vq);
    if (d < 0) return -1;
    vq->desc[d].addr = (uint64_t)(uintptr_t)cmd;
    vq->desc[d].len = cmd_len;
    vq->desc[d].flags = 0;
    vq->desc[d].next = 0;
    vq_post(vq, d);
    return 0;
}

/* --- Hardware cursor --------------------------------------------------------- */

static virtio_gpu_resource_create_2d_t g_cursor_create;
static virtio_gpu_ctrl_hdr_t g_cursor_create_resp;
static virtio_gpu_attach_backing_t g_cursor_attach;
static virtio_gpu_mem_entry_t g_cursor_attach_entry;
static virtio_gpu_ctrl_hdr_t g_cursor_attach_resp;
static virtio_gpu_transfer_to_host_2d_t g_cursor_transfer;
static virtio_gpu_ctrl_hdr_t g_cursor_transfer_resp;
static virtio_gpu_update_cursor_t g_cursor_update;
static virtio_gpu_move_cursor_t g_cursor_move_cmd;

static void build_cursor_arrow(void) {
    static const char *const bits[15] = {
        "X..........", "XX.........", "XXX........", "XXXX.......",
        "XXXXX......", "XXXXXX.....", "XXXXXXX....", "XXXXXXXX...",
        "XXXXXXXXX..", "XXXXXXXXXX.", "XXXXXX.....", "XXXX.XX....",
        "XXX...XX...", "XX.....XX..", "X.......XX.",
    };

    for (uint32_t i = 0; i < VIRTIO_GPU_CURSOR_SIZE * VIRTIO_GPU_CURSOR_SIZE; i++) {
        g_cursor_pixels[i] = 0x00000000;
    }
    for (uint32_t r = 0; r < 15; r++) {
        for (uint32_t c = 0; c < 11; c++) {
            int sx = (int)c + 1;
            int sy = (int)r + 1;
            if (bits[r][c] == 'X' && sx < 64 && sy < 64) {
                g_cursor_pixels[sy * 64 + sx] = 0xFF000000;
            }
            if (bits[r][c] == 'X') {
                g_cursor_pixels[r * 64 + c] = 0xFFFFFFFF;
            }
        }
    }
}

static int cursor_setup(int initial_x, int initial_y) {
    zero_memory(&g_cursor_create, sizeof(g_cursor_create));
    zero_memory(&g_cursor_create_resp, sizeof(g_cursor_create_resp));
    zero_memory(&g_cursor_attach, sizeof(g_cursor_attach));
    zero_memory(&g_cursor_attach_entry, sizeof(g_cursor_attach_entry));
    zero_memory(&g_cursor_attach_resp, sizeof(g_cursor_attach_resp));
    zero_memory(&g_cursor_transfer, sizeof(g_cursor_transfer));
    zero_memory(&g_cursor_transfer_resp, sizeof(g_cursor_transfer_resp));
    zero_memory(&g_cursor_update, sizeof(g_cursor_update));
    zero_memory(&g_cursor_move_cmd, sizeof(g_cursor_move_cmd));
    build_cursor_arrow();

    /* Resource 2: 64x64 cursor image. */
    g_cursor_create.hdr.type = VIRTIO_GPU_CMD_RESOURCE_CREATE_2D;
    g_cursor_create.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    g_cursor_create.hdr.fence_id = g_next_fence++;
    g_cursor_create.resource_id = 2;
    g_cursor_create.format = VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM;
    g_cursor_create.width = VIRTIO_GPU_CURSOR_SIZE;
    g_cursor_create.height = VIRTIO_GPU_CURSOR_SIZE;
    if (vg_cmd_checked(&g_cursor_create, sizeof(g_cursor_create),
                       &g_cursor_create_resp, sizeof(g_cursor_create_resp),
                       VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        log_str("[VG] CURSOR_CREATE_2D failed\n");
        return -1;
    }
    log_str("[VG] CURSOR_CREATE_2D ok rid=2 fence=");
    log_u32((uint32_t)g_cursor_create.hdr.fence_id);
    log_str("\n");

    /* Attach the guest-backed 64x64 frame. */
    g_cursor_attach_entry.addr = (uint64_t)(uintptr_t)&g_cursor_pixels[0];
    g_cursor_attach_entry.length = sizeof(g_cursor_pixels);
    g_cursor_attach.hdr.type = VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING;
    g_cursor_attach.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    g_cursor_attach.hdr.fence_id = g_next_fence++;
    g_cursor_attach.resource_id = 2;
    g_cursor_attach.nr_entries = 1;
    g_cursor_attach.entries[0] = g_cursor_attach_entry;
    if (vg_cmd_checked(&g_cursor_attach, sizeof(g_cursor_attach),
                       &g_cursor_attach_resp, sizeof(g_cursor_attach_resp),
                       VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        log_str("[VG] CURSOR_ATTACH failed\n");
        return -1;
    }
    log_str("[VG] CURSOR_ATTACH ok fence=");
    log_u32((uint32_t)g_cursor_attach.hdr.fence_id);
    log_str("\n");

    /* Copy its contents into the GPU resource. */
    g_cursor_transfer.hdr.type = VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D;
    g_cursor_transfer.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    g_cursor_transfer.hdr.fence_id = g_next_fence++;
    g_cursor_transfer.r.x = 0;
    g_cursor_transfer.r.y = 0;
    g_cursor_transfer.r.w = VIRTIO_GPU_CURSOR_SIZE;
    g_cursor_transfer.r.h = VIRTIO_GPU_CURSOR_SIZE;
    g_cursor_transfer.offset = 0;
    g_cursor_transfer.resource_id = 2;
    if (vg_cmd_checked(&g_cursor_transfer, sizeof(g_cursor_transfer),
                       &g_cursor_transfer_resp, sizeof(g_cursor_transfer_resp),
                       VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        log_str("[VG] CURSOR_TRANSFER failed\n");
        return -1;
    }
    log_str("[VG] CURSOR_TRANSFER ok fence=");
    log_u32((uint32_t)g_cursor_transfer.hdr.fence_id);
    log_str("\n");

    if (initial_x < 0) initial_x = 0;
    if (initial_y < 0) initial_y = 0;
    g_cursor_update.hdr.type = VIRTIO_GPU_CMD_UPDATE_CURSOR;
    g_cursor_update.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    g_cursor_update.hdr.fence_id = g_next_fence++;
    g_cursor_update.pos.scanout_id = 0;
    g_cursor_update.pos.x = (uint32_t)initial_x;
    g_cursor_update.pos.y = (uint32_t)initial_y;
    g_cursor_update.resource_id = 2;
    g_cursor_update.hot_x = 0;
    g_cursor_update.hot_y = 0;
    if (vq_fire(&g_cursorq, &g_cursor_update, sizeof(g_cursor_update)) < 0) {
        log_str("[VG] CURSOR_UPDATE_CURSOR failed\n");
        return -1;
    }
    log_str("[VG] UPDATE_CURSOR sent x=");
    log_i32(initial_x);
    log_str(" y=");
    log_i32(initial_y);
    log_str(" fence=");
    log_u32((uint32_t)g_cursor_update.hdr.fence_id);
    log_str("\n");

    g_cursor_last_x = initial_x;
    g_cursor_last_y = initial_y;
    g_cursor_ready = 1;
    log_str("[VG] cursor HW ok\n");
    return 0;
}

int virtio_gpu_cursor_move(int x, int y) {
    if (!g_cursor_ready) return -1;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= (int)g_display_w) x = (int)g_display_w - 1;
    if (y >= (int)g_display_h) y = (int)g_display_h - 1;
    if (x == g_cursor_last_x && y == g_cursor_last_y) return 0;

    zero_memory(&g_cursor_move_cmd, sizeof(g_cursor_move_cmd));
    g_cursor_move_cmd.hdr.type = VIRTIO_GPU_CMD_MOVE_CURSOR;
    g_cursor_move_cmd.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    g_cursor_move_cmd.hdr.fence_id = g_next_fence++;
    g_cursor_move_cmd.pos.scanout_id = 0;
    g_cursor_move_cmd.pos.x = (uint32_t)x;
    g_cursor_move_cmd.pos.y = (uint32_t)y;
    if (vq_fire(&g_cursorq, &g_cursor_move_cmd, sizeof(g_cursor_move_cmd)) < 0) {
        return -1;
    }
    g_cursor_last_x = x;
    g_cursor_last_y = y;
    log_str("[VG] MOVE_CURSOR x=");
    log_i32(x);
    log_str(" y=");
    log_i32(y);
    log_str("\n");
    return 0;
}

int virtio_gpu_cursor_ready(void) {
    return g_cursor_ready;
}

uint64_t virtio_gpu_scanout_addr(void) {
    return (uint64_t)(uintptr_t)&g_scanout_pixels[0];
}

uint32_t virtio_gpu_display_width(void) {
    return g_display_w;
}

uint32_t virtio_gpu_display_height(void) {
    return g_display_h;
}

int virtio_gpu_scanout_flush(void) {
    static virtio_gpu_transfer_to_host_2d_t transfer;
    static virtio_gpu_ctrl_hdr_t transfer_resp;
    static virtio_gpu_resource_flush_t flush_msg;
    static virtio_gpu_ctrl_hdr_t flush_resp;

    if (g_display_w == 0 || g_display_h == 0) return -1;

    zero_memory(&transfer, sizeof(transfer));
    zero_memory(&transfer_resp, sizeof(transfer_resp));
    transfer.hdr.type = VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D;
    transfer.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    transfer.hdr.fence_id = g_next_fence++;
    transfer.r.x = 0;
    transfer.r.y = 0;
    transfer.r.w = g_display_w;
    transfer.r.h = g_display_h;
    transfer.offset = 0;
    transfer.resource_id = 1;
    if (vg_cmd_checked(&transfer, sizeof(transfer), &transfer_resp,
                       sizeof(transfer_resp), VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        return -1;
    }

    zero_memory(&flush_msg, sizeof(flush_msg));
    zero_memory(&flush_resp, sizeof(flush_resp));
    flush_msg.hdr.type = VIRTIO_GPU_CMD_RESOURCE_FLUSH;
    flush_msg.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    flush_msg.hdr.fence_id = g_next_fence++;
    flush_msg.r.w = g_display_w;
    flush_msg.r.h = g_display_h;
    flush_msg.resource_id = 1;
    if (vg_cmd_checked(&flush_msg, sizeof(flush_msg), &flush_resp,
                       sizeof(flush_resp), VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        return -1;
    }
    return 0;
}

/* --- Display scanout --------------------------------------------------------- */

int virtio_gpu_init(int initial_x, int initial_y) {
    uint8_t bus, dev, func;
    uint8_t cap;
    uint64_t bar = 0;
    uint32_t common_off = 0, notify_off = 0;
    int found_common = 0, found_notify = 0;
    uint16_t num_queues;
    static virtio_gpu_ctrl_hdr_t display_req;
    static virtio_gpu_resp_display_info_t display_resp;
    static virtio_gpu_resource_create_2d_t create;
    static virtio_gpu_ctrl_hdr_t create_resp;
    static virtio_gpu_attach_backing_t attach;
    static virtio_gpu_mem_entry_t attach_entry;
    static virtio_gpu_ctrl_hdr_t attach_resp;
    static virtio_gpu_set_scanout_t scanout;
    static virtio_gpu_ctrl_hdr_t scanout_resp;
    static virtio_gpu_transfer_to_host_2d_t transfer;
    static virtio_gpu_ctrl_hdr_t transfer_resp;

    log_str("[VG] modern virtio-gpu\n");
    if (pci_find(VIRTIO_GPU_PCI_VENDOR, VIRTIO_GPU_PCI_DEVICE, &bus, &dev, &func) < 0) {
        log_str("[VG] no device\n");
        return -1;
    }
    log_str("[VG] PCI bus=");
    log_u32(bus);
    log_str(" dev=");
    log_u32(dev);
    log_str(" func=");
    log_u32(func);
    log_str("\n");

    {
        uint32_t command = pci_read32(bus, dev, func, 4);
        command |= 7;
        pci_write32(bus, dev, func, 4, command);
    }

    cap = pci_read8(bus, dev, func, VIRTIO_PCI_CAPABILITY_LIST);
    while (cap) {
        uint8_t type = pci_read8(bus, dev, func, (uint8_t)(cap + 3));
        uint8_t bar_idx = pci_read8(bus, dev, func, (uint8_t)(cap + 4));
        uint32_t reg_off = pci_read32(bus, dev, func, (uint8_t)(cap + 8));
        if (type == 1 || type == 2) {
            uint64_t this_bar = pci_bar_address(bus, dev, func, bar_idx);
            if (bar == 0) bar = this_bar;
            if (type == 1) {
                common_off = reg_off;
                found_common = 1;
            } else {
                notify_off = reg_off;
                found_notify = 1;
                g_notify_mult = pci_read32(bus, dev, func, (uint8_t)(cap + 16));
            }
            log_str("[VG] cap type=");
            log_u32(type);
            log_str(" bar_idx=");
            log_u32(bar_idx);
            log_str(" off=0x");
            log_hex32(reg_off);
            log_str("\n");
        }
        cap = pci_read8(bus, dev, func, (uint8_t)(cap + 1));
    }
    if (!found_common || !found_notify || bar == 0) {
        log_str("[VG] missing virtio capabilities\n");
        return -1;
    }
    log_str("[VG] BAR=0x");
    log_hex32((uint32_t)bar);
    log_str(" notify_mult=");
    log_u32(g_notify_mult);
    log_str("\n");
    if (map_mmio(bar) < 0) {
        log_str("[VG] MMIO map failed\n");
        return -1;
    }
    g_common = (volatile uint8_t *)(uintptr_t)mmio_va_for(bar + common_off);
    g_notify = (volatile uint8_t *)(uintptr_t)mmio_va_for(bar + notify_off);
    log_str("[VG] MMIO mapped\n");

    /* Reset and feature negotiation. */
    vc_w8(COMMON_DEVICE_STATUS, 0);
    volatile uint32_t spin;
    for (spin = 0; spin < 100; spin++) vc_w8(COMMON_DEVICE_STATUS, 0);
    vc_w8(COMMON_DEVICE_STATUS, STATUS_ACK);
    vc_w8(COMMON_DEVICE_STATUS, STATUS_ACK | STATUS_DRIVER);
    vc_w32(COMMON_DEVICE_FEATURE_SELECT, 0);
    {
        uint32_t features = vc_r32(COMMON_DEVICE_FEATURE);
        log_str("[VG] features=");
        log_hex32(features);
        log_str("\n");
        vc_w32(COMMON_DRIVER_FEATURE_SELECT, 0);
        vc_w32(COMMON_DRIVER_FEATURE, features);
    }
    vc_w8(COMMON_DEVICE_STATUS, STATUS_ACK | STATUS_DRIVER | STATUS_FEATURES_OK);
    if ((vc_r8(COMMON_DEVICE_STATUS) & STATUS_FEATURES_OK) == 0) {
        log_str("[VG] FEATURES_OK failed\n");
        return -1;
    }
    log_str("[VG] features ok\n");

    num_queues = vc_r16(COMMON_NUM_QUEUES);
    log_str("[VG] queues=");
    log_u32(num_queues);
    log_str("\n");
    if (num_queues < 1) {
        log_str("[VG] no queues\n");
        return -1;
    }
    if (vq_init(&g_ctrlq, g_control_vq_memory, VIRTIO_GPU_Q_CONTROL, VIRTIO_GPU_Q_SIZE) < 0) {
        log_str("[VG] controlq failed\n");
        return -1;
    }
    log_str("[VG] controlq ok\n");
    if (num_queues >= 2) {
        if (vq_init(&g_cursorq, g_cursor_vq_memory, VIRTIO_GPU_Q_CURSOR, VIRTIO_GPU_Q_SIZE) < 0) {
            log_str("[VG] cursorq failed\n");
            return -1;
        }
        log_str("[VG] cursorq ok\n");
    } else {
        log_str("[VG] cursorq missing\n");
    }

    vc_w8(COMMON_DEVICE_STATUS, STATUS_ACK | STATUS_DRIVER | STATUS_FEATURES_OK | STATUS_DRIVER_OK);
    log_str("[VG] DRIVER_OK\n");

    /* Query the display mode so the scanout matches the host instead of
     * assuming the compositor size. */
    zero_memory(&display_req, sizeof(display_req));
    zero_memory(&display_resp, sizeof(display_resp));
    display_req.type = VIRTIO_GPU_CMD_GET_DISPLAY_INFO;
    if (vg_cmd_checked(&display_req, sizeof(display_req), &display_resp,
                       sizeof(display_resp), VIRTIO_GPU_RESP_OK_DISPLAY_INFO) < 0) {
        log_str("[VG] GET_DISPLAY_INFO failed\n");
        return -1;
    }
    g_display_w = display_resp.pmodes[0].r.w;
    g_display_h = display_resp.pmodes[0].r.h;
    log_str("[VG] display ");
    log_u32(g_display_w);
    log_str("x");
    log_u32(g_display_h);
    log_str("\n");
    if (g_display_w == 0 || g_display_h == 0 ||
        g_display_w > 1280 || g_display_h > 800) {
        log_str("[VG] display size unsupported for this test driver\n");
        return -1;
    }

    /* Crear o scanout 2D. O kernel é identity-mapped, então g_scanout_pixels
     * é tanto o endereço VA quanto o GPA do attach. */
    {
        uint32_t pixels = g_display_w * g_display_h;
        for (uint32_t i = 0; i < pixels; i++) g_scanout_pixels[i] = 0xFF202020;
    }
    zero_memory(&create, sizeof(create));
    zero_memory(&create_resp, sizeof(create_resp));
    create.hdr.type = VIRTIO_GPU_CMD_RESOURCE_CREATE_2D;
    create.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    create.hdr.fence_id = g_next_fence++;
    create.resource_id = 1;
    create.format = VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM;
    create.width = g_display_w;
    create.height = g_display_h;
    if (vg_cmd_checked(&create, sizeof(create), &create_resp,
                       sizeof(create_resp), VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        log_str("[VG] display CREATE_2D failed\n");
        return -1;
    }
    log_str("[VG] CREATE_2D rid=1 ok fence=");
    log_u32((uint32_t)create.hdr.fence_id);
    log_str("\n");

    zero_memory(&attach_entry, sizeof(attach_entry));
    attach_entry.addr = (uint64_t)(uintptr_t)&g_scanout_pixels[0];
    attach_entry.length = (g_display_w * g_display_h * 4 + 4095) & ~0xFFFU;
    zero_memory(&attach, sizeof(attach));
    zero_memory(&attach_resp, sizeof(attach_resp));
    attach.hdr.type = VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING;
    attach.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    attach.hdr.fence_id = g_next_fence++;
    attach.resource_id = 1;
    attach.nr_entries = 1;
    attach.entries[0] = attach_entry;
    if (vg_cmd_checked(&attach, sizeof(attach), &attach_resp,
                       sizeof(attach_resp), VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        log_str("[VG] display ATTACH_BACKING failed\n");
        return -1;
    }
    log_str("[VG] ATTACH_BACKING rid=1 ok fence=");
    log_u32((uint32_t)attach.hdr.fence_id);
    log_str("\n");

    zero_memory(&scanout, sizeof(scanout));
    zero_memory(&scanout_resp, sizeof(scanout_resp));
    scanout.hdr.type = VIRTIO_GPU_CMD_SET_SCANOUT;
    scanout.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    scanout.hdr.fence_id = g_next_fence++;
    scanout.r.w = g_display_w;
    scanout.r.h = g_display_h;
    scanout.scanout_id = 0;
    scanout.resource_id = 1;
    if (vg_cmd_checked(&scanout, sizeof(scanout), &scanout_resp,
                       sizeof(scanout_resp), VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        log_str("[VG] SET_SCANOUT failed\n");
        return -1;
    }
    log_str("[VG] SET_SCANOUT rid=1 ok fence=");
    log_u32((uint32_t)scanout.hdr.fence_id);
    log_str("\n");

    zero_memory(&transfer, sizeof(transfer));
    zero_memory(&transfer_resp, sizeof(transfer_resp));
    transfer.hdr.type = VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D;
    transfer.hdr.flags = VIRTIO_GPU_FLAG_FENCE;
    transfer.hdr.fence_id = g_next_fence++;
    transfer.r.w = g_display_w;
    transfer.r.h = g_display_h;
    transfer.offset = 0;
    transfer.resource_id = 1;
    if (vg_cmd_checked(&transfer, sizeof(transfer), &transfer_resp,
                       sizeof(transfer_resp), VIRTIO_GPU_RESP_OK_NODATA) < 0) {
        log_str("[VG] display TRANSFER_TO_HOST failed\n");
        return -1;
    }
    log_str("[VG] TRANSFER_TO_HOST rid=1 ok fence=");
    log_u32((uint32_t)transfer.hdr.fence_id);
    log_str("\n");

    if (num_queues < 2) return -1;
    if (cursor_setup(initial_x, initial_y) < 0) return -1;

    log_str("[VG] init OK!\n");
    return 0;
}
