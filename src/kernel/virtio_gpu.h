#ifndef VIRTIO_GPU_H
#define VIRTIO_GPU_H

#include <stdint.h>

#define VIRTIO_GPU_PCI_VENDOR  0x1AF4
#define VIRTIO_GPU_PCI_DEVICE  0x1050

#define VIRTIO_GPU_Q_CONTROL   0
#define VIRTIO_GPU_Q_CURSOR    1
#define VIRTIO_GPU_Q_SIZE      256
#define VIRTIO_GPU_CURSOR_SIZE 64

#define VIRTIO_GPU_CMD_GET_DISPLAY_INFO         0x0100
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_2D       0x0101
#define VIRTIO_GPU_CMD_RESOURCE_UNREF           0x0102
#define VIRTIO_GPU_CMD_SET_SCANOUT              0x0103
#define VIRTIO_GPU_CMD_RESOURCE_FLUSH           0x0104
#define VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D      0x0105
#define VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING  0x0106
#define VIRTIO_GPU_CMD_UPDATE_CURSOR            0x0107
#define VIRTIO_GPU_CMD_MOVE_CURSOR              0x0108

#define VIRTIO_GPU_RESP_OK_NODATA        0x1100
#define VIRTIO_GPU_RESP_OK_DISPLAY_INFO  0x1101
#define VIRTIO_GPU_RESP_ERR_UNSPEC       0x1200
#define VIRTIO_GPU_RESP_OK_FENCE         0x1300

#define VIRTIO_GPU_FLAG_FENCE (1u << 0)
#define VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM 1

typedef struct __attribute__((packed)) {
    uint32_t type;
    uint32_t flags;
    uint64_t fence_id;
    uint32_t context_id;
    uint32_t padding;
} virtio_gpu_ctrl_hdr_t;

typedef struct __attribute__((packed)) {
    uint32_t x, y, w, h;
} virtio_gpu_rect_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_rect_t r;
    uint32_t enabled;
    uint32_t flags;
} virtio_gpu_display_one_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    virtio_gpu_display_one_t pmodes[16];
} virtio_gpu_resp_display_info_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    uint32_t resource_id;
    uint32_t format;
    uint32_t width;
    uint32_t height;
} virtio_gpu_resource_create_2d_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    virtio_gpu_rect_t r;
    uint32_t scanout_id;
    uint32_t resource_id;
} virtio_gpu_set_scanout_t;

typedef struct __attribute__((packed)) {
    uint64_t addr;
    uint32_t length;
    uint32_t padding;
} virtio_gpu_mem_entry_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    uint32_t resource_id;
    uint32_t nr_entries;
    virtio_gpu_mem_entry_t entries[1];
} virtio_gpu_attach_backing_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    virtio_gpu_rect_t r;
    uint64_t offset;
    uint32_t resource_id;
    uint32_t padding;
} virtio_gpu_transfer_to_host_2d_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    virtio_gpu_rect_t r;
    uint32_t resource_id;
    uint32_t padding;
} virtio_gpu_resource_flush_t;

typedef struct __attribute__((packed)) {
    uint32_t scanout_id;
    uint32_t x, y;
    uint32_t padding;
} virtio_gpu_cursor_pos_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    virtio_gpu_cursor_pos_t pos;
    uint32_t resource_id;
    uint32_t hot_x;
    uint32_t hot_y;
    uint32_t padding;
} virtio_gpu_update_cursor_t;

typedef struct __attribute__((packed)) {
    virtio_gpu_ctrl_hdr_t hdr;
    virtio_gpu_cursor_pos_t pos;
} virtio_gpu_move_cursor_t;

#ifdef __cplusplus
extern "C" {
#endif

int virtio_gpu_init(int initial_x, int initial_y);
uint64_t virtio_gpu_scanout_addr(void);
uint32_t virtio_gpu_display_width(void);
uint32_t virtio_gpu_display_height(void);
int virtio_gpu_scanout_flush(void);
int virtio_gpu_cursor_move(int x, int y);
int virtio_gpu_cursor_ready(void);

#ifdef __cplusplus
}
#endif

#endif
